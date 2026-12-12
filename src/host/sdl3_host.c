/* host/sdl3_host.c - the SDL3 host for the native port.
 *
 *   vf3sdl [--assets DIR] [--state FILE] [--pair N] [--frames N] [--gbr ADDR]
 *           [--entry ADDR] [--gdi DISC] [--gd-state FILE] [--dump-frame FILE.ppm]
 *           [--headless] [--fps N] [--slice STEPS] [--ta-out FILE]
 *
 * With no arguments it loads the native asset bundle (boot.state + disc.vf3,
 * built by tools/make_native_assets.py) found next to the executable or in
 * build/vf3_assets.  The bundle is the port's own format: no .gdi, track
 * files, BIOS ROM or emulator savestate are needed at runtime.
 *
 * Loads a machine state the port can run from, runs the game's frame loop,
 * hands the Tile Accelerator command stream to the PVR2 model and presents the
 * frame the model produced.
 *
 * Phase P2 of docs/re/plan_sdl3_port.md.  The frame loop needs three things
 * the port did not have before: a clock (the TMU's channel 0 counts the CPU
 * clock divided by 256, and drops 13,033 ticks per frame), the events that end
 * a frame (the vblank-in and the TA list ends) and the interrupt handlers that
 * serve them.  The model is src/sys/frame_events.c; the handlers are the
 * game's own code, run from the register file the guest had when the event
 * came.
 *
 * The host owns no game logic: the game code keeps talking to the Dreamcast's
 * addresses and the models intercept the regions it writes to.
 */
#include <SDL3/SDL.h>

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fight/matrix_family.h"
#include "fight/native_tick.h"
#include "host/sdl3_input.h"
#include "render/pvr2.h"
#include "render/ta.h"
#include "render/ta_stream.h"
#include "sys/aica_model.h"
#include "sys/frame_events.h"
#include "sys/gdrom_hle.h"
#include "sys/native_assets.h"
#ifdef VF3_EXECUTOR
#include "host/irq_host.h"
#endif

#define DEFAULT_GBR 0x0C16B880u        /* the fight tasks' global-state block */
#define DEFAULT_FPS 60                 /* the NTSC field rate the DC ran at */
#define DEFAULT_SLICE 200000u          /* guest steps between two event slices */
#define TCNT0_SAMPLE 0x0C1981C8u       /* where the game keeps the TMU sample */
#define STARTRENDER 0x0014u            /* PVR2 register offset */
#define TA_ITP_CURRENT 0x0138u
#define TA_LIST_INIT 0x0144u           /* PVR2 register offset */

/* A PPM (P6) of the last frame: the diff tool and any image viewer read it.
 * The framebuffer holds RGB565, the way the hardware's framebuffer does. */
static int write_ppm(const char *path, const uint32_t *scanout, size_t stride,
                     unsigned w, unsigned h)
{
    FILE *f = fopen(path, "wb");
    if (!f) { fprintf(stderr, "vf3sdl: cannot write %s\n", path); return 1; }
    fprintf(f, "P6\n%u %u\n255\n", w, h);
    unsigned char *row = malloc((size_t)w * 3);
    if (!row) { fclose(f); return 1; }
    for (unsigned y = 0; y < h; ++y) {
        for (unsigned x = 0; x < w; ++x) {
            const uint32_t px = scanout[y * stride + x];
            row[x * 3 + 0] = (unsigned char)(px >> 16);
            row[x * 3 + 1] = (unsigned char)(px >> 8);
            row[x * 3 + 2] = (unsigned char)(px);
        }
        if (fwrite(row, 3, w, f) != w) { free(row); fclose(f); return 1; }
    }
    free(row);
    fclose(f);
    return 0;
}

/* ---- audio: the AICA's stereo frame, to the speakers and/or to a WAV ---- */

#define AUDIO_RATE   44100u
#define AUDIO_FRAMES_PER_FIELD (AUDIO_RATE / DEFAULT_FPS)   /* 735 */
#define AICA_SAMPLE_CYCLES 4535u /* Flycast aica.cpp AICA_TICK on the SH-4 clock */

static SDL_AudioStream *g_audio;
static FILE *g_wav;
static uint64_t g_wav_frames;
static int g_clocked_audio;
static int g_aica_bus_accessed;
static uint64_t g_aica_samples;
static unsigned g_aica_pending;
static int16_t g_aica_pcm[AUDIO_FRAMES_PER_FIELD * 2];

/* A 44-byte RIFF header, written before the samples and patched when the run
 * ends (the length is only known then). */
static void put_le32(unsigned char *p, uint32_t v)
{
    p[0] = (unsigned char)(v & 0xFF); p[1] = (unsigned char)((v >> 8) & 0xFF);
    p[2] = (unsigned char)((v >> 16) & 0xFF); p[3] = (unsigned char)((v >> 24) & 0xFF);
}

static int wav_open(const char *path)
{
    unsigned char h[44];
    g_wav = fopen(path, "wb");
    if (!g_wav) { fprintf(stderr, "vf3sdl: cannot write %s\n", path); return 1; }
    memset(h, 0, sizeof h);
    memcpy(h + 0, "RIFF", 4);
    put_le32(h + 4, 36u);             /* patched at close */
    memcpy(h + 8, "WAVEfmt ", 8);
    put_le32(h + 16, 16u);            /* fmt chunk size */
    h[20] = 1;                        /* PCM */
    h[21] = 0;
    h[22] = 2;                        /* stereo */
    h[23] = 0;
    put_le32(h + 24, AUDIO_RATE);
    put_le32(h + 28, AUDIO_RATE * 4u); /* byte rate */
    h[32] = 4;                        /* block align */
    h[33] = 0;
    h[34] = 16;                       /* bits per sample */
    h[35] = 0;
    memcpy(h + 36, "data", 4);
    put_le32(h + 40, 0u);             /* patched at close */
    fwrite(h, 1, sizeof h, g_wav);
    return 0;
}

static void wav_close(void)
{
    unsigned char h[4];
    long size;
    if (!g_wav) return;
    size = ftell(g_wav);
    if (size >= 44) {
        const uint32_t data = (uint32_t)(size - 44);
        const uint32_t riff = data + 36;
        fseek(g_wav, 4, SEEK_SET);
        h[0] = (unsigned char)(riff); h[1] = (unsigned char)(riff >> 8);
        h[2] = (unsigned char)(riff >> 16); h[3] = (unsigned char)(riff >> 24);
        fwrite(h, 1, 4, g_wav);
        fseek(g_wav, 40, SEEK_SET);
        h[0] = (unsigned char)(data); h[1] = (unsigned char)(data >> 8);
        h[2] = (unsigned char)(data >> 16); h[3] = (unsigned char)(data >> 24);
        fwrite(h, 1, 4, g_wav);
    }
    fclose(g_wav);
    g_wav = NULL;
}

/* One field's worth of the chip, out to the stream and the tape. */
static void write_audio(const int16_t *pcm, unsigned frames)
{
    if (!frames) return;
    if (g_audio) SDL_PutAudioStreamData(g_audio, pcm, (int)(2u * frames * sizeof pcm[0]));
    if (g_wav && fwrite(pcm, sizeof pcm[0], 2u * frames, g_wav) == 2u * frames)
        g_wav_frames += frames;
}

static void audio_field(void)
{
    if (!g_clocked_audio) {
        vf3_native_aica_mix(g_aica_pcm, AUDIO_FRAMES_PER_FIELD);
        g_aica_pending = AUDIO_FRAMES_PER_FIELD;
    }
    write_audio(g_aica_pcm, g_aica_pending);
    g_aica_pending = 0;
}

static void usage(void)
{
    fprintf(stderr,
            "usage: vf3sdl [--assets DIR] [--state FILE] [--pair N] [--frames N]\n"
            "              [--gbr ADDR] [--entry ADDR] [--gdi DISC] [--gd-state FILE]\n"
            "              [--dump-frame FILE.ppm] [--wav-out FILE.wav] [--dump-aram FILE] [--headless] [--fps N]\n"
            "              [--dump-pvr FILE]\n"
            "              [--slice STEPS] [--ta-out FILE]\n"
            "              [--show-on-logo]\n"
            "       vf3sdl --preview-pvr FILE [--frames N] [--dump-frame FILE.ppm]\n"
            "\n"
            "With no --state, the native bundle in --assets, $VF3_ASSETS, next to\n"
            "the executable or in build/vf3_assets is loaded (boot.state + disc.vf3).\n"
            "Windowed runs continue until closed unless --frames sets a limit.\n");
}

/* ---------------------------------------------------------------- the frame loop */

static uint8_t *g_ram;                 /* the machine's RAM */
static uint32_t g_gbr;                  /* the global-state block */
static vf3_pvr2 *g_pvr2;                /* the PVR2 model */
static SDL_Renderer *g_renderer;
static SDL_Texture *g_frame_texture;
static SDL_Window *g_window_waiting_for_logo;
static Uint64 g_field_ns, g_next_present;
static bool g_quit, g_present_failed;
static vf3_frame_events g_events;       /* the clock and the frame events */
#ifdef VF3_EXECUTOR
static vf3_irq_host_state g_irq_host;   /* the executor-backed IRQ delivery route */
#endif
static uint64_t g_spg_epoch;
static int g_spg_bus_accessed;
static bool g_ta_log;
static bool g_no_render;
static unsigned g_render_starts;
static uint32_t g_scanout[VF3_PVR2_PIXELS];
static uint64_t guest_cycle(uint32_t budget_left);
static void drain_ta(void);
static void render_ta(void);

/* The guest's own writes into the PVR2: the textures and the registers. */

/* VF3_VRAMLOG: where the guest's texture writes go.  Two sources reach the
 * VRAM - a plain store (the store queue's area 1 bursts and the guest's own
 * stores) and the store queue's own flush - and both are counted by the
 * *region* of the address they used (the Dreamcast's area 1 and area 4
 * windows repeat every 0x20000000, so the region is the address' bits 24-28,
 * not its megabyte).  The first and the last address of each region are kept
 * too: the guest's uploads are long runs, and the range says which window
 * they went through. */
static uint64_t g_vram_plain[32], g_vram_plain_nz[32];
static uint64_t g_vram_sq[32], g_vram_sq_nz[32];
static uint32_t g_vram_plain_lo[32], g_vram_plain_hi[32];
static uint32_t g_vram_sq_lo[32], g_vram_sq_hi[32];
static int g_vramlog;

static void host_vram_write(uint32_t dest, uint32_t value)
{
    if (g_vramlog) {
        const unsigned r = (dest >> 24) & 0x1Fu;
        ++g_vram_sq[r];
        if (value) ++g_vram_sq_nz[r];
        if (g_vram_sq[r] == 1u) g_vram_sq_lo[r] = dest;
        if (dest > g_vram_sq_hi[r]) g_vram_sq_hi[r] = dest;
    }
    if (g_pvr2) vf3_pvr2_vram_store(g_pvr2, dest, value);
}

/* A plain guest store into the texture memory, narrowed to the access size. */
static void host_vram_store(uint32_t dest, uint32_t value, unsigned size)
{
    if (g_vramlog) {
        const unsigned r = (dest >> 24) & 0x1Fu;
        ++g_vram_plain[r];
        if (value) ++g_vram_plain_nz[r];
        if (g_vram_plain[r] == 1u) g_vram_plain_lo[r] = dest;
        if (dest > g_vram_plain_hi[r]) g_vram_plain_hi[r] = dest;
    }
    if (g_pvr2) vf3_pvr2_vram_store_n(g_pvr2, dest, value, size);
}

static void host_reg_write(uint32_t off, uint32_t value)
{
    if (g_pvr2 && g_pvr2->regs) {
        const uint32_t previous = g_pvr2->regs[off / 4u];
        if (((off == 0xD0u || off == 0xD8u) && previous != value) ||
            (off == 0x44u && ((previous ^ value) & 0x00800000u)))
            g_spg_epoch = g_events.now;
    }
    if (g_pvr2) vf3_pvr2_reg_store(g_pvr2, off, value);
    if (off == STARTRENDER) {
        ++g_render_starts;
        drain_ta();
        const uint64_t start = guest_cycle(vf3_native_current_budget());
        vf3_frame_events_start_render(&g_events, start, g_pvr2->ta_words);
        if (g_ta_log)
            fprintf(stderr, "vf3sdl: render begins at cycle %llu, completes at cycle %llu\n",
                    (unsigned long long)start, (unsigned long long)g_events.render_due);
        render_ta();
    }
    if (off == TA_LIST_INIT && (value & 0x80000000u)) {
        drain_ta();
        g_pvr2->ta_words = 0;
        if (!g_ta_log) return;
        static unsigned index;
        uint32_t title[2];
        /* The retail dispatcher at 0x0c0968d0 uses scene 0x0c29b864. */
        memcpy(title, g_ram + 0x29b864u + 8u, sizeof title);
        fprintf(stderr, "vf3sdl: TA init %u field %u model cycle %llu state %u next %u sub %u countdown %d\n",
                index++, vf3_frame_events_frames(&g_events),
                (unsigned long long)vf3_frame_events_cycles(&g_events), title[0] & 255u,
                (title[0] >> 16) & 255u, title[0] >> 24, (int32_t)title[1]);
    }
}

static uint32_t host_ta_itp_current(void)
{
    return g_pvr2->regs[TA_ITP_CURRENT / 4u];
}

/* The system bus' long mode bits: they pick the 32 bit or the 64 bit path of
 * the PVR2's texture memory window at 0x11000000. */
static void host_lmmode(uint32_t mode0, uint32_t mode1)
{
    if (g_pvr2) vf3_pvr2_set_lmmode(g_pvr2, mode0, mode1);
}
static FILE *g_ta_file;                 /* the display commands, as they arrive */
static unsigned g_slice = DEFAULT_SLICE; /* guest steps per event slice */
static unsigned g_budget_out = DEFAULT_SLICE; /* the budget the hook handed out */
static uint64_t g_skipped;   /* the guest steps the idle skip did not execute */
static unsigned g_vblanks;             /* the fields the host has closed */
static uint64_t g_frame_insns;
static unsigned g_hook_insns;              /* the steps the hooks have charged */
static uint64_t g_insns;                   /* the guest instructions the clock has carried */

/* The watchdog: the guest can stop making progress (a wait that never ends,
 * an interrupt handler that spins), and then nothing in the main loop runs
 * again.  A second thread looks at the frame counter and, when it stands
 * still, says where the guest is. */
static volatile int g_watch_run;
static SDL_Thread *g_watch_thread;

static int SDLCALL watch_thread(void *ctx)
{
    (void)ctx;
    long last = -1;
    int still = 0;
    while (g_watch_run) {
        SDL_Delay(1000);
        const long frames = (long)vf3_frame_events_frames(&g_events);
        if (frames != last) { last = frames; still = 0; continue; }
        if (++still >= 5) {
            still = 0;
            const uint32_t pc = vf3_native_current_pc();
            fprintf(stderr, "vf3sdl: no progress: frame %ld, the guest is at %08x\n",
                    frames, pc);
            /* the literal pool of the function the guest is in: it names the
             * callees, so it says what the guest is waiting for */
            if (g_ram && pc >= 0x0C010000u && pc < 0x0C100000u) {
                const uint32_t off = (pc - 0x0C000000u) & ~3u;
                fprintf(stderr, "vf3sdl:   literals:");
                for (unsigned i = 0x100u; i < 0x200u; i += 4u)
                    fprintf(stderr, " %08x=%08x", pc + i, ((const uint32_t *)(g_ram + off + i))[0]);
                fprintf(stderr, "\n");
            }
        }
    }
    return 0;
}

/* A diagnostic switch: on when the variable is set to something that is not
 * empty and not "0".  An empty value is how a shell spells "unset", and the
 * host has to read it as "off" - a run that asked for the picture and got a
 * black frame is a confusing way to learn that. */
static int vf3_flag_on(const char *name)
{
    const char *v = getenv(name);
    if (!v || !*v) return 0;
    if (v[0] == '0' && !v[1]) return 0;
    return 1;
}

/* The TA's input: the blocks the hardware receives, in the order it receives
 * them.
 *
 * The TA is a FIFO, not a memory: a burst that is written twice hands the TA
 * both copies, and the destination address only says which path the burst
 * takes (the polygon stream, the YUV converter or the VRAM).  So the port
 * keeps the blocks in the order they arrive and decodes them in that order. */
static int g_in_guest_run;

static void push_ta(const uint32_t *words, unsigned n)
{
    if (!n) return;
    for (unsigned i = 0; i < n; ++i) {
        vf3_pvr2_ta_push(g_pvr2, words[i]);
        if (g_ta_file) fwrite(&words[i], 4, 1, g_ta_file);
    }
}

static void drain_ta(void)
{
    const uint32_t *words;
    const unsigned count = vf3_native_take_ta(&words);
    push_ta(words, count);
}

static void render_ta(void)
{
    const unsigned count = g_pvr2->ta_words;
    g_pvr2->ta_words = 0;
    if (g_no_render || !count) return;
    vf3_ta_list list;
    if (vf3_ta_decode(g_pvr2->ta, count, &list) == 0) {
        vf3_pvr2_render_to_vram(g_pvr2, &list);
        if (g_ta_log)
            fprintf(stderr, "vf3sdl: STARTRENDER field %u: %u blocks, %u lists, %u primitives, %u skipped\n",
                    g_vblanks, list.blocks, list.lists, list.count, list.invalid);
    } else {
        fprintf(stderr, "vf3sdl: incomplete TA list at STARTRENDER in field %u (%u/%u words decoded)\n",
                g_vblanks, list.words, count);
    }
    vf3_ta_free(&list);
}

/* An interrupt handler: the game's own code, run with the register file the
 * guest had when the event came (the interrupt itself changes no register;
 * the handler pushes what it needs).  The return address is the sentinel, so
 * the handler's rts ends the nested run. */
static int run_handler(uint32_t entry, const uint32_t regs[37], void *ctx)
{
    (void)ctx;
    uint32_t r[37];
    memcpy(r, regs, sizeof r);
    r[16] = 0xDEAD0000u;               /* the handler returns to the sentinel */
    vf3_native_tick_result hr;
    if (getenv("VF3_HANDLERLOG")) fprintf(stderr, "vf3sdl: handler %08x\n", entry);
    if (!vf3_native_tick_run(g_ram, r, entry, g_gbr, &hr)) {
        fprintf(stderr, "vf3sdl: the handler %08x failed at %08x (%u unowned, first %08x)\n",
                entry, hr.failed_pc, hr.unowned_calls, hr.first_unowned);
        return 0;
    }
    if (hr.unowned_calls) {
        fprintf(stderr, "vf3sdl: the handler %08x called unowned code (%u, first %08x)\n",
                entry, hr.unowned_calls, hr.first_unowned);
        return 0;
    }
    /* A nested run appends to its caller's TA buffer. The slice hook drains
     * that shared buffer after dispatching the handlers. */
    if (!g_in_guest_run) push_ta(hr.ta, hr.ta_words);
    return 1;
}

/* The host's pad: the gamepad or the keyboard, read into the wire's format
 * the Maple model answers with.  The script (VF3_PRESS) wins when it is set,
 * so a run can be reproduced without a human at the pad.
 *
 * VF3_PRESS=<hex mask>,<from>,<hold>,<period>: hold the pad's buttons down
 * for <hold> frames out of every <period>, from frame <from>. */
static void publish_pad(unsigned frame)
{
    const vf3_maple_pad *pad = vf3_sdl3_input_pad();
    static int script_init;
    static unsigned mask, from, hold, period;
    if (!script_init) {
        script_init = 1;
        const char *s = getenv("VF3_PRESS");
        if (s) sscanf(s, "%x,%u,%u,%u", &mask, &from, &hold, &period);
    }
    if (mask && period && frame >= from) {
        vf3_maple_pad scripted = *pad;
        scripted.buttons = (uint16_t)(((frame - from) % period) < hold ? ~mask : 0xFFFFu);
        vf3_frame_events_set_pad(&scripted);
        return;
    }
    vf3_frame_events_set_pad(pad);
}

static void poll_window(void)
{
    if (!g_renderer)
        return;
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_EVENT_QUIT ||
            (ev.type == SDL_EVENT_KEY_DOWN && ev.key.key == SDLK_ESCAPE))
            g_quit = true;
        else
            vf3_sdl3_input_event(&ev);
    }
    vf3_sdl3_input_poll();
}

static SDL_Texture *create_scanout_texture(SDL_Renderer *renderer)
{
    SDL_Texture *texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
        SDL_TEXTUREACCESS_STREAMING, VF3_PVR2_WIDTH, VF3_PVR2_HEIGHT);
    if (texture && (!SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE) ||
                    !SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST))) {
        SDL_DestroyTexture(texture);
        return NULL;
    }
    return texture;
}

static bool render_scanout(void)
{
    unsigned w, h;
    int output_w, output_h;
    if (!SDL_GetRenderOutputSize(g_renderer, &output_w, &output_h))
        return false;
    vf3_pvr2_scanout_size(g_pvr2, &w, &h);
    const SDL_FRect source = {0.0f, 0.0f, (float)w, (float)h};
    /* The scanout may, for example, expose 476 lines in a 480-line window.
     * Center it on whole output pixels and clear the border on every field. */
    const SDL_FRect dest = {(float)((output_w - (int)w) / 2),
                            (float)((output_h - (int)h) / 2),
                            (float)w, (float)h};
    vf3_pvr2_scanout_argb(g_pvr2, g_vblanks, g_scanout);
    return SDL_UpdateTexture(g_frame_texture, NULL, g_scanout,
                             VF3_PVR2_WIDTH * (int)sizeof *g_scanout) &&
           SDL_SetRenderDrawColor(g_renderer, 0, 0, 0, SDL_ALPHA_OPAQUE) &&
           SDL_RenderClear(g_renderer) &&
           SDL_RenderTexture(g_renderer, g_frame_texture, &source, &dest);
}

static void present_field(void)
{
    if (!g_frame_texture || g_quit)
        return;
    if (g_window_waiting_for_logo &&
        (g_ram[0x29b86cu] != 3 || g_ram[0x29b86du] != 3))
        return;
    if (!render_scanout() || !SDL_RenderPresent(g_renderer)) {
        fprintf(stderr, "vf3sdl: cannot present frame %u: %s\n", g_vblanks, SDL_GetError());
        g_present_failed = true;
        return;
    }
    if (g_window_waiting_for_logo) {
        if (!SDL_ShowWindow(g_window_waiting_for_logo)) {
            fprintf(stderr, "vf3sdl: cannot show logo window: %s\n", SDL_GetError());
            g_present_failed = true;
            return;
        }
        SDL_RaiseWindow(g_window_waiting_for_logo);
        g_window_waiting_for_logo = NULL;
        fprintf(stderr, "vf3sdl: window shown at logo field %u\n", g_vblanks);
    }
    if (g_field_ns) {
        g_next_present += g_field_ns;
        const Uint64 now = SDL_GetTicksNS();
        if (g_next_present > now)
            SDL_DelayPrecise(g_next_present - now);
        else
            g_next_present = now;
    }
}

static int preview_pvr(const char *path, unsigned frames, const char *dump)
{
    vf3_pvr2 pvr;
    vf3_pvr2_init(&pvr);
    if (vf3_pvr2_load_state(&pvr, path) != 0) {
        fprintf(stderr, "vf3sdl: cannot load PVR2 preview %s\n", path);
        vf3_pvr2_free(&pvr);
        return 2;
    }
    SDL_Window *window = NULL;
    if (SDL_Init(SDL_INIT_VIDEO) &&
        SDL_CreateWindowAndRenderer("VF3tb - Preview do PVR2", VF3_PVR2_WIDTH,
                                    VF3_PVR2_HEIGHT, 0, &window, &g_renderer)) {
        g_frame_texture = create_scanout_texture(g_renderer);
    }
    if (!g_frame_texture) {
        fprintf(stderr, "vf3sdl: cannot create preview window: %s\n", SDL_GetError());
        g_present_failed = true;
    }
    g_pvr2 = &pvr;
    if (dump && !g_present_failed) {
        SDL_Surface *pixels = render_scanout() ? SDL_RenderReadPixels(g_renderer, NULL) : NULL;
        SDL_Surface *argb = pixels ? SDL_ConvertSurface(pixels, SDL_PIXELFORMAT_ARGB8888) : NULL;
        g_present_failed = !argb || write_ppm(dump, argb->pixels,
            (size_t)argb->pitch / sizeof(uint32_t), (unsigned)argb->w, (unsigned)argb->h) != 0;
        SDL_DestroySurface(argb);
        SDL_DestroySurface(pixels);
        if (g_present_failed)
            fprintf(stderr, "vf3sdl: cannot capture SDL preview %s: %s\n", dump, SDL_GetError());
    }
    for (unsigned frame = 0; !g_quit && !g_present_failed && (!frames || frame < frames); ++frame) {
        present_field();
        poll_window();
        SDL_Delay(16);
    }
    if (g_renderer) SDL_DestroyRenderer(g_renderer);
    if (window) SDL_DestroyWindow(window);
    SDL_Quit();
    vf3_pvr2_free(&pvr);
    return g_present_failed ? 2 : 0;
}

/* VF3_FRAME_FP=<file>: at every frame boundary, append the CRC32 of each
 * 4 KiB block of the 16 MiB RAM (4096 words per frame, little endian).  The
 * lockstep tool (tools/lockstep_diff.py) compares this stream with the same
 * fingerprint taken from the reference emulator and names the first frame and
 * the blocks where the two RAMs part. */
#define FP_BLOCK 4096u
#define FP_BLOCKS (VF3_NATIVE_RAM_LEN / FP_BLOCK)

static uint32_t fp_crc_table[256];
static FILE *g_fp_file;

static void fp_init(const char *path)
{
    for (uint32_t n = 0; n < 256; ++n) {
        uint32_t c = n;
        for (int k = 0; k < 8; ++k) c = (c & 1u) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        fp_crc_table[n] = c;
    }
    g_fp_file = fopen(path, "wb");
    if (!g_fp_file) fprintf(stderr, "vf3sdl: cannot write %s\n", path);
}

static void fp_frame(unsigned frame)
{
    if (!g_fp_file || !g_ram) return;
    uint32_t crcs[FP_BLOCKS];
    for (uint32_t b = 0; b < FP_BLOCKS; ++b) {
        uint32_t c = 0xFFFFFFFFu;
        const uint8_t *p = g_ram + (size_t)b * FP_BLOCK;
        for (uint32_t i = 0; i < FP_BLOCK; ++i) c = fp_crc_table[(c ^ p[i]) & 0xFFu] ^ (c >> 8);
        crcs[b] = ~c;
    }
    (void)frame;
    fwrite(crcs, sizeof crcs[0], FP_BLOCKS, g_fp_file);
    fflush(g_fp_file);
}

static void frame_boundary(void)
{
    const unsigned vblanks = g_vblanks;
    /* the sound chip's own frame: one field of 44.1 kHz stereo */
    audio_field();
    fp_frame(vblanks);
    const vf3_pvr2_stats *stats = &g_pvr2->stats;
    fprintf(stderr, "vf3sdl: frame %u: %u TA words", vblanks, stats->words);
    for (unsigned c = 0; c < 8; ++c)
        fprintf(stderr, " %c%u", (char)('0' + c), stats->classes[c]);
    fprintf(stderr, ", %u pixels, %u render starts, %llu guest instructions\n",
            stats->pixels, g_render_starts, (unsigned long long)(g_insns - g_frame_insns));
    g_render_starts = 0;
    g_frame_insns = g_insns;
    /* An in-flight TA list can span multiple video fields. */
    memset(&g_pvr2->stats, 0, sizeof g_pvr2->stats);
    present_field();
    poll_window();
    publish_pad(vblanks);
}

static void advance_audio(uint64_t cycles)
{
    const uint64_t cap = (uint64_t)g_events.cap * VF3_CYCLES_PER_FRAME;
    const uint64_t until = (cap && cycles > cap ? cap : cycles) / AICA_SAMPLE_CYCLES;
    while (g_aica_samples < until) {
        if (g_aica_pending == AUDIO_FRAMES_PER_FIELD) audio_field();
        const unsigned room = AUDIO_FRAMES_PER_FIELD - g_aica_pending;
        const uint64_t remaining = until - g_aica_samples;
        const unsigned count = remaining < room ? (unsigned)remaining : room;
        vf3_native_aica_mix(g_aica_pcm + 2u * g_aica_pending, count);
        g_aica_pending += count;
        g_aica_samples += count;
    }
}

static uint64_t guest_cycle(uint32_t budget_left)
{
    const uint32_t steps = budget_left <= g_budget_out ? g_budget_out - budget_left : 0;
    return g_events.now + ((uint64_t)steps * g_events.cyc_per_insn >> 16);
}

static uint32_t sample_spg_status(uint32_t budget_left)
{
    g_spg_bus_accessed = 1;
    const uint32_t *regs = g_pvr2->regs;
    const uint32_t load = regs[0xD8u / 4u];
    const uint32_t scanlines = ((load >> 16) & 0x3ffu) + 1u;
    const unsigned interlace = (regs[0xD0u / 4u] >> 4) & 1u;
    /* SPG_LOAD counts pixels and lines. FB_R_CTRL divides the 27 MHz PVR
     * pixel clock by two, and interlace halves the line duration. */
    const unsigned pixel_hz = (regs[0x44u / 4u] & 0x00800000u) ? 27000000u : 13500000u;
    const uint32_t line_cycles = (uint32_t)(200000000ull * ((load & 0x3ffu) + 1u) / pixel_hz) >> interlace;
    const uint64_t elapsed_lines = (guest_cycle(budget_left) - g_spg_epoch) / line_cycles;
    const uint32_t line = (uint32_t)(elapsed_lines % scanlines);
    const uint32_t blank = regs[0xDCu / 4u];
    const uint32_t start = blank & 0x3ffu, end = (blank >> 16) & 0x3ffu;
    const int vsync = start <= end ? line >= start && line < end : line >= start || line < end;
    const uint32_t field = interlace & (uint32_t)(elapsed_lines / scanlines);
    return line | (field << 10) | (vsync ? 0x2000u : 0u);
}

static void sync_sound_bus(uint32_t budget_left)
{
    g_aica_bus_accessed = 1;
    if (budget_left <= g_budget_out) advance_audio(guest_cycle(budget_left));
}

static void advance_device_clocks(void *ctx, uint32_t cycles)
{
    if (ctx) vf3_gd_advance_cycles(ctx, cycles);
    if (g_clocked_audio) advance_audio(g_events.now);
}

static uint32_t slice_hook(vf3_matrix_state *s)
{
    poll_window();
    if (g_quit || g_present_failed)
        return 0;
    uint32_t regs[37];
    memcpy(regs, s->v, sizeof regs);
    g_hook_insns += g_budget_out;
    g_insns += g_budget_out;
    if (getenv("VF3_HOST_TRACE"))
        fprintf(stderr, "slice: %llu insns, %u frames, pc %08x pr %08x r8-15 %08x %08x %08x %08x %08x %08x %08x %08x\n", (unsigned long long)g_insns, vf3_frame_events_frames(&g_events), s->pc, s->v[16], s->v[8], s->v[9], s->v[10], s->v[11], s->v[12], s->v[13], s->v[14], s->v[15]);
    /* A slice that ends with the register file it started from is a spin wait (a frame counter, a flag): nothing the
     * guest does can change before the next event, so the clock runs on to the next vblank without executing the
     * instructions.  VF3_NO_IDLE_SKIP=1 turns it off. */
    static uint32_t idle_prev[37];
    static int idle_have;
    const int idle = idle_have && !memcmp(idle_prev, regs, sizeof regs) && !getenv("VF3_NO_IDLE_SKIP");
    const int aica_accessed = g_aica_bus_accessed;
    g_aica_bus_accessed = 0;
    const int spg_accessed = g_spg_bus_accessed;
    g_spg_bus_accessed = 0;
    memcpy(idle_prev, regs, sizeof regs);
    idle_have = 1;
    uint32_t next = vf3_frame_events_slice(&g_events, g_budget_out, regs);
    const vf3_gdrom *gd = g_events.clock_ctx;
    if (idle && !aica_accessed && !spg_accessed && next && g_events.next > g_events.now && !g_events.failed &&
        (!gd || gd->st.status != VF3_GDC_BUSY)) {
        const uint64_t render_due = g_events.render_due;
        const uint64_t wake = render_due && render_due < g_events.next ? render_due : g_events.next;
        const uint64_t cycles = wake - g_events.now;
        const uint64_t steps = (cycles << 16) / (g_events.cyc_per_insn ? g_events.cyc_per_insn : 1) + 1;
        if (!vf3_frame_events_slice(&g_events, (unsigned)(steps > 0x7FFFFFFFu ? 0x7FFFFFFFu : steps), regs))
            next = 0;
        g_skipped += steps;
    }
    {   /* the display commands so far, and the frame the vblank just ended */
        drain_ta();
        if (vf3_frame_events_frames(&g_events) != g_vblanks) {
            g_vblanks = vf3_frame_events_frames(&g_events);
            frame_boundary();
            if (getenv("VF3_GDPROGRESS") && gd && g_vblanks % 10u == 0u)
                fprintf(stderr, "vf3sdl: GD frame %u cycle %llu drive-cycle %llu status %u fad %06x left %u dma-cycles %u result-bytes %u\n",
                        g_vblanks, (unsigned long long)g_events.now,
                        (unsigned long long)gd->clock_cycles, gd->st.status,
                        gd->st.multi_read_sector, gd->st.multi_read_count,
                        gd->dma_cycles_left, gd->st.result[2]);
        }
    }
    {   /* the guest's own frame counter: the SDK's vblank handler (0x8C063D1E)
         * increments the word at 0x0C16CDF0 once per vblank.  It is the counter
         * the SDK scheduler's wait times out on, so it says whether the guest
         * ever saw the vblanks the host raised. */
        static uint32_t last_vc = 0xFFFFFFFFu;
        uint32_t vc;
        memcpy(&vc, g_ram + (0x0C16CDF0u - 0x0C000000u), 4);
        if (vc != last_vc) {
            last_vc = vc;
            fprintf(stderr, "vf3sdl:   guest vblank counter %u\n", vc);
        }
    }
    return g_quit || g_present_failed ? 0 : next;
}

static uint32_t rd32(const uint8_t *ram, uint32_t a)
{
    uint32_t v;
    const uint32_t off = (a & 0x0FFFFFFFu) - 0x0C000000u;
    if (off + 4u > 0x01000000u) return 0;
    memcpy(&v, ram + off, 4);
    return v;
}

int main(int argc, char **argv)
{
    const char *state = NULL, *vram_out = NULL, *bios_path = NULL, *gdi_path = NULL, *gd_state = NULL, *dump = NULL, *ta_out = NULL, *ram_out = NULL;
    const char *aram_out = NULL;
    const char *pvr_state = NULL;
    const char *preview = NULL;
    const char *pvr_out = NULL;
    const char *wav_out = NULL;
    const char *assets_dir = NULL;
    vf3_native_assets assets;
    int have_assets = 0;
    unsigned pair = 0, frames = 0, fps = DEFAULT_FPS;
    int frames_given = 0;
    uint32_t gbr = DEFAULT_GBR;
    uint32_t entry = VF3_NATIVE_SCHED_ENTRY;
    int entry_given = 0;
    int headless = 0;
    bool show_on_logo = false;

    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--state") && i + 1 < argc) state = argv[++i];
        else if (!strcmp(argv[i], "--assets") && i + 1 < argc) assets_dir = argv[++i];
        else if (!strcmp(argv[i], "--pair") && i + 1 < argc) pair = (unsigned)strtoul(argv[++i], NULL, 0);
        else if (!strcmp(argv[i], "--frames") && i + 1 < argc) {
            const char *arg = argv[++i];
            char *end;
            errno = 0;
            const unsigned long limit = strtoul(arg, &end, 0);
            if (arg[0] < '0' || arg[0] > '9' || *end || errno || limit > UINT_MAX) {
                fprintf(stderr, "vf3sdl: invalid frame count: %s\n", arg);
                return 2;
            }
            frames = (unsigned)limit;
            frames_given = 1;
        }
        else if (!strcmp(argv[i], "--gbr") && i + 1 < argc) gbr = (uint32_t)strtoul(argv[++i], NULL, 0);
        else if (!strcmp(argv[i], "--entry") && i + 1 < argc) { entry = (uint32_t)strtoul(argv[++i], NULL, 0); entry_given = 1; }
        else if (!strcmp(argv[i], "--dump-vram") && i + 1 < argc) vram_out = argv[++i];
        else if (!strcmp(argv[i], "--gdi") && i + 1 < argc) gdi_path = argv[++i];
        else if (!strcmp(argv[i], "--bios") && i + 1 < argc) bios_path = argv[++i];
        else if (!strcmp(argv[i], "--gd-state") && i + 1 < argc) gd_state = argv[++i];
        else if (!strcmp(argv[i], "--dump-frame") && i + 1 < argc) dump = argv[++i];
        else if (!strcmp(argv[i], "--pvr-state") && i + 1 < argc) pvr_state = argv[++i];
        else if (!strcmp(argv[i], "--preview-pvr") && i + 1 < argc) preview = argv[++i];
        else if (!strcmp(argv[i], "--dump-pvr") && i + 1 < argc) pvr_out = argv[++i];
        else if (!strcmp(argv[i], "--ta-out") && i + 1 < argc) ta_out = argv[++i];
        else if (!strcmp(argv[i], "--dump-ram") && i + 1 < argc) ram_out = argv[++i];
        else if (!strcmp(argv[i], "--dump-aram") && i + 1 < argc) aram_out = argv[++i];
        else if (!strcmp(argv[i], "--fps") && i + 1 < argc) fps = (unsigned)strtoul(argv[++i], NULL, 0);
        else if (!strcmp(argv[i], "--slice") && i + 1 < argc) g_slice = (unsigned)strtoul(argv[++i], NULL, 0);
        else if (!strcmp(argv[i], "--wav-out") && i + 1 < argc) wav_out = argv[++i];
        else if (!strcmp(argv[i], "--headless")) headless = 1;
        else if (!strcmp(argv[i], "--show-on-logo")) show_on_logo = true;
        else { usage(); return 2; }
    }
    if (preview)
        return preview_pvr(preview, frames, dump);
    if (headless && !frames_given)
        frames = 1;
    /* The native bundle: with no --state the host boots from its own assets.
     * The search order is an explicit --assets, $VF3_ASSETS, the directory
     * next to the executable, then build/vf3_assets under the working
     * directory (running from the repo root).  None of these files is a
     * Dreamcast artefact: boot.state and disc.vf3 are this port's own. */
    if (assets_dir) {
        if (vf3_native_assets_open(&assets, assets_dir) != 0) {
            fprintf(stderr, "vf3sdl: cannot open the native bundle %s\n", assets_dir);
            return 2;
        }
        have_assets = 1;
    }
    const int cold_boot = state == NULL;
    if (cold_boot) {
        if (!have_assets) {
            char exe_cand[600] = "", cwd_cand[600] = "", build_cand[600] = "";
            const char *cands[4];
            int ncand = 0;
            const char *env = getenv("VF3_ASSETS");
            const char *base = SDL_GetBasePath();
            if (env && *env) cands[ncand++] = env;
            if (base && *base) {
                snprintf(exe_cand, sizeof exe_cand, "%svf3_assets", base);
                cands[ncand++] = exe_cand;
            }
            snprintf(cwd_cand, sizeof cwd_cand, "vf3_assets");
            cands[ncand++] = cwd_cand;
            snprintf(build_cand, sizeof build_cand, "build/vf3_assets");
            cands[ncand++] = build_cand;
            for (int i = 0; i < ncand; ++i) {
                if (vf3_native_assets_open(&assets, cands[i]) == 0) {
                    have_assets = 1;
                    assets_dir = cands[i];
                    break;
                }
            }
        }
        if (!have_assets) {
            fprintf(stderr, "vf3sdl: no --state and no native asset bundle; build one with\n"
                            "  python tools/make_native_assets.py\n");
            usage();
            return 2;
        }
        state = vf3_native_assets_boot_state(&assets);
        if (!entry_given) entry = 0x8C004000u;   /* the bundle's boot entry */
        fprintf(stderr, "vf3sdl: native bundle %s (%u sectors from LBA %u)\n",
                assets.dir, assets.nsectors, assets.first_lba);
    }

    uint32_t regs[37];
    uint8_t *ram = NULL;
    if (!vf3_native_load_snapshot(state, pair, regs, &ram)) {
        fprintf(stderr, "vf3sdl: no entry state %u in %s\n", pair, state);
        return 2;
    }
    g_ram = ram;
    g_gbr = gbr;
    if (getenv("VF3_FRAME_FP")) fp_init(getenv("VF3_FRAME_FP"));

    /* The GD-ROM model: the loader polls it through the BIOS, so a tick that
     * touches the drive needs one attached.  The native bundle supplies the
     * sectors directly; --gdi remains for development against the disc. */
    vf3_gdi gdi;
    vf3_gdrom gd;
    memset(&gdi, 0, sizeof gdi);
    if (bios_path) {
        static uint8_t *bios; FILE *bf = fopen(bios_path, "rb");
        if (!bf) { fprintf(stderr, "vf3sdl: cannot open %s\n", bios_path); free(ram); return 2; }
        bios = malloc(0x200000u); size_t bl = bios ? fread(bios, 1, 0x200000u, bf) : 0; fclose(bf);
        vf3_native_set_bios(bios, bl);
    }
    if (have_assets && !gdi_path) {
        gdi.read = vf3_native_assets_read_sector;
        gdi.read_ctx = &assets;
        vf3_gd_init(&gd, &gdi, NULL, NULL);
        (void)gd_state;
        vf3_native_attach_gdrom(&gd);
    } else if (gdi_path) {
        if (vf3_gdi_open(&gdi, gdi_path) != 0) { fprintf(stderr, "vf3sdl: cannot open %s\n", gdi_path); free(ram); return 2; }
        vf3_gd_init(&gd, &gdi, NULL, NULL);
        (void)gd_state;
        vf3_native_attach_gdrom(&gd);
    }

    /* SDL3: a window and a renderer unless we run headless (the diff runs
     * headless; a frame dump does not need a display). */
    SDL_Window *window = NULL;
    SDL_Renderer *renderer = NULL;
    SDL_Texture *texture = NULL;
    if (!headless) {
        if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD | SDL_INIT_AUDIO)) {
            fprintf(stderr, "vf3sdl: SDL_Init failed: %s\n", SDL_GetError());
            free(ram);
            return 2;
        }
        window = SDL_CreateWindow("VF3tb", VF3_PVR2_WIDTH, VF3_PVR2_HEIGHT,
                                  show_on_logo ? SDL_WINDOW_HIDDEN : 0);
        if (!window) {
            fprintf(stderr, "vf3sdl: cannot create a window: %s\n", SDL_GetError());
            SDL_Quit();
            free(ram);
            return 2;
        }
        renderer = SDL_CreateRenderer(window, NULL);
        if (!renderer) {
            fprintf(stderr, "vf3sdl: cannot create a renderer: %s\n", SDL_GetError());
            SDL_DestroyWindow(window);
            SDL_Quit();
            free(ram);
            return 2;
        }
        texture = create_scanout_texture(renderer);
        if (!texture) {
            fprintf(stderr, "vf3sdl: cannot create the frame texture: %s\n", SDL_GetError());
            SDL_DestroyRenderer(renderer);
            SDL_DestroyWindow(window);
            SDL_Quit();
            free(ram);
            return 2;
        }
        g_renderer = renderer;
        g_frame_texture = texture;
        if (show_on_logo) g_window_waiting_for_logo = window;
    }

    if (ta_out) {
        g_ta_file = fopen(ta_out, "wb");
        if (!g_ta_file) fprintf(stderr, "vf3sdl: cannot write %s\n", ta_out);
    }

    /* The host's input: a gamepad or the keyboard.  A headless run has no
     * input at all (the script VF3_PRESS drives the pad instead). */
    if (!headless) vf3_sdl3_input_open();

    /* Audio: the AICA's stereo frame, 44.1 kHz.  The stream plays the mix the
     * channel model produces; `--wav-out` also writes it to a file, which is
     * how a headless run's audio is checked. */
    if (!headless) {
        const SDL_AudioSpec spec = { .format = SDL_AUDIO_S16, .channels = 2, .freq = AUDIO_RATE };
        g_audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
        if (!g_audio) fprintf(stderr, "vf3sdl: no audio device: %s\n", SDL_GetError());
        else SDL_ResumeAudioStreamDevice(g_audio);
    }
    if (wav_out && wav_open(wav_out)) wav_out = NULL;

    vf3_pvr2 pvr2;
    vf3_pvr2_init(&pvr2);
    g_pvr2 = &pvr2;
    g_vramlog = getenv("VF3_VRAMLOG") != NULL;
    g_ta_log = getenv("VF3_TALOG") != NULL;
    g_no_render = vf3_flag_on("VF3_NORENDER");
    vf3_vram_hook = host_vram_write;
    vf3_vram_store_hook = host_vram_store;
    vf3_pvr_lmmode_hook = host_lmmode;
    vf3_pvr_reg_hook = host_reg_write;
    /* The PVR2 is a stateful device: the game programmed its registers at
     * boot, before the port's entry point, so the state comes from the
     * reference (the register file and the VRAM). */
    if (pvr_state) {
        if (vf3_pvr2_load_state(&pvr2, pvr_state) != 0) {
            fprintf(stderr, "vf3sdl: cannot load the PVR2 state %s\n", pvr_state);
            free(ram);
            return 2;
        }
        fprintf(stderr, "vf3sdl: PVR2 state: %ux%u framebuffer, stride %u, pack %u, clip %u..%u %u..%u, %u VRAM bytes\n",
                pvr2.fb_width, pvr2.fb_height, pvr2.fb_stride, pvr2.pack_mode,
                pvr2.clip_x0, pvr2.clip_x1, pvr2.clip_y0, pvr2.clip_y1, pvr2.vram_bytes);
    }

    /* The clock and the frame events.  The TMU starts where the state left
     * it: the game keeps the counter's last sample at 0x0C1981C8. */
    vf3_native_enable_tmu();
    vf3_native_tmu_set(rd32(ram, TCNT0_SAMPLE));
    vf3_frame_events_init(&g_events, ram, gbr, run_handler, NULL);
    if (g_pvr2->regs) {
        vf3_native_set_ta_itp_current(host_ta_itp_current);
        if (cold_boot) vf3_native_set_spg_status(sample_spg_status);
    }
    /* A cold boot loads and starts its own sound driver. RAM snapshots do
     * not include the ARM7 and AICA state needed to resume that clock. */
    g_clocked_audio = getenv("VF3_AICA_CLOCK") ? vf3_flag_on("VF3_AICA_CLOCK") : cold_boot;
    if (g_clocked_audio) vf3_native_aica_set_sync(sync_sound_bus);
    if (have_assets || gdi_path) {
        gd.cycle_clock = 1;
        g_events.clock_ctx = &gd;
    }
    g_events.clock = advance_device_clocks;
    g_events.asic_first = 1;            /* the ASIC events before the vblank pair */
    g_events.vblank_through_asic = 1;   /* the vblank-in is ASIC normal-interrupt bit 0x8 */
    g_events.asic2_entry = 0x8C0460E8u; /* the SDK's handler for the bits the game routes through IML2 (the Maple end) */
    g_events.cap = frames;              /* a guest that never returns (the boot) still stops */
#ifdef VF3_EXECUTOR
    /* The vector route delivers the pending ASIC event through the real SH-4
     * vector (VBR+0x600) with the RAM executor, instead of running the ASIC
     * handler directly at the slice boundary.  The live boot registers the
     * handler (slot 0x8C00F624 = 0x0C06423A once the game is up), which is what
     * makes a vector delivery dispatch the real handler rather than the stub
     * (docs/re/dma2_irq_delivery.md).  It is opt-in (VF3_IRQ_VECTOR) so the
     * default host boot is unchanged. */
    if (getenv("VF3_IRQ_VECTOR")) {
        vf3_irq_host_arm(&g_irq_host, ram, VF3_SH4_BOOT_VBR,
                         VF3_IRQ_HOST_INSTRUCTION_LIMIT,
                         vf3_executor_irq_runner(), NULL);
        g_events.irq_through_vector = 1;
        fprintf(stderr, "vf3sdl: IRQ delivery through VBR+0x600 (executor), poll installed\n");
    }
#endif
    vf3_native_set_budget_hook(slice_hook);
    /* the watchdog: it says where the guest is when the boot stops making
     * progress (the main loop cannot report that itself - it is stuck) */
    g_watch_run = 1;
    g_watch_thread = SDL_CreateThread(watch_thread, "vf3-watch", NULL);

    vf3_native_tick_result r;
    int status = 0;
    g_field_ns = fps ? SDL_NS_PER_SECOND / fps : 0;
    g_next_present = SDL_GetTicksNS();
    uint32_t at = entry;
    uint32_t xf[16];
    vf3_native_get_xf(xf);
    vf3_pvr2_frame_begin(&pvr2);

    while (!g_quit && !g_present_failed &&
           (!frames || vf3_frame_events_frames(&g_events) < frames)) {
        /* the host's pad: the gamepad or the keyboard, in the wire's format.
         * The Maple model answers the guest's request with it, so it has to
         * be published before the guest's slice runs. */
        poll_window();
        if (g_quit)
            break;
        publish_pad(vf3_frame_events_frames(&g_events));
        vf3_native_set_budget(g_slice);
        g_budget_out = g_slice;
        g_hook_insns = 0;
        g_in_guest_run = 1;
        vf3_native_tick_run(ram, regs, at, gbr, &r);
        g_in_guest_run = 0;
        vf3_native_set_budget(0);
        if (g_quit || g_present_failed)
            break;
        {   /* A run that stops making progress: the frame counter stands still
             * while the guest keeps running.  That is a stall (a wait that
             * never ends, or an interrupt handler that fails), and the port
             * says so instead of spinning quietly. */
            static unsigned last_frames, stall_slices;
            const unsigned now = vf3_frame_events_frames(&g_events);
            if (now != last_frames) { last_frames = now; stall_slices = 0; }
            else if (++stall_slices == 64u) {
                fprintf(stderr, "vf3sdl: the boot stalled at frame %u: the last slice ran %u steps,"
                                " ok %d, pc %08x, failed %08x, %u unowned calls\n",
                        now, r.steps_budget_used, r.ok, r.pc, r.failed_pc, r.unowned_calls);
                stall_slices = 0;
            }
        }
        /* Consume the output before a standalone interrupt reuses the buffer. */
        push_ta(r.ta, r.ta_words);
        /* The steps of the slice that ended early (the guest returned to the
         * host before its budget ran out): the clock has to carry them too. */
        if (r.ok && r.budget_left <= g_budget_out) {
            const unsigned left = g_budget_out - r.budget_left;
            if (left) {
                g_insns += left;
                vf3_frame_events_slice(&g_events, left, r.regs);
            }
        }
        if (g_events.failed) {
            /* An event handler could not be run: the guest is stuck and the
             * port says so instead of running the next slice. */
            fprintf(stderr, "vf3sdl: an event handler could not be run (frame %u, pc %08x)\n",
                    vf3_frame_events_frames(&g_events), r.pc);
            status = 1;
            break;
        }
        if (r.unowned_calls) {
            fprintf(stderr, "vf3sdl: unowned call at %08x (%u unowned, first %08x)\n",
                    r.failed_pc, r.unowned_calls, r.first_unowned);
            status = 1;
            break;
        }
        if (!r.ok) {
            if (r.failed_pc) {
                /* the slice ran out: resume where it stopped */
                at = r.failed_pc;
            } else if (!r.unowned_calls && r.pc && r.pc != at) {
                /* A callee returned into a frame this run never entered (its pr
                 * came off the stack): that is a hand-back, so resume at the
                 * return address (the boot harness reads it the same way). */
                at = r.pc;
            } else {
                fprintf(stderr, "vf3sdl: the frame ended at %08x with no address\n", r.pc);
                status = 1;
                break;
            }
        } else {
            at = r.pc;
        }
        /* the next slice starts where this one ended */
        memcpy(regs, r.regs, 37 * sizeof regs[0]);
        memcpy(xf, r.regs + 37, 16 * sizeof xf[0]);
        vf3_native_set_xf(xf);
        /* the vblank ends the frame the PVR2 model is filling */
        if (vf3_frame_events_frames(&g_events) != g_vblanks) {
            g_vblanks = vf3_frame_events_frames(&g_events);
            frame_boundary();
        }
        if (getenv("VF3_VERBOSE")) {
            static const uint32_t watch[] = { 0x0C16CDF4u, 0x0C16CDF0u, 0x0C16CDE8u, 0x0C16CDECu, 0x0C16CDCCu,
                                             0x0C16CDDCu, 0x0C16CE00u, 0x0C1981C8u, 0x0C1981D0u };
            fprintf(stderr, "vf3sdl:   slice steps %u, pc %08x failed %08x ta %u, model %llu cycles %u frames:",
                    r.steps_budget_used, r.pc, r.failed_pc, r.ta_words,
                    (unsigned long long)vf3_frame_events_cycles(&g_events),
                    vf3_frame_events_frames(&g_events));
            for (unsigned i = 0; i < sizeof watch / sizeof *watch; ++i)
                fprintf(stderr, " %08x=%08x", watch[i], rd32(ram, watch[i]));
            fprintf(stderr, " idle-skipped %llu\n", (unsigned long long)g_skipped);
        }

    }
    if (g_present_failed)
        status = 1;
    g_watch_run = 0;
    if (g_watch_thread) { SDL_WaitThread(g_watch_thread, NULL); g_watch_thread = NULL; }
#ifdef VF3_EXECUTOR
    if (g_events.irq_through_vector)
        fprintf(stderr, "vf3sdl: IRQ deliveries through VBR+0x600: %u (last stop %d)\n",
                g_irq_host.host.deliveries, (int)g_irq_host.host.last.stop);
#endif
    if (g_vramlog) {
        fprintf(stderr, "vf3sdl: VRAM writes by region (address bits 24-28)\n");
        for (unsigned r = 0; r < 32u; ++r) {
            if (!g_vram_plain[r] && !g_vram_sq[r]) continue;
            fprintf(stderr, "  region %02x: plain %llu (%llu nonzero) %08x..%08x, sq %llu (%llu nonzero) %08x..%08x\n",
                    r, (unsigned long long)g_vram_plain[r], (unsigned long long)g_vram_plain_nz[r],
                    g_vram_plain_lo[r], g_vram_plain_hi[r],
                    (unsigned long long)g_vram_sq[r], (unsigned long long)g_vram_sq_nz[r],
                    g_vram_sq_lo[r], g_vram_sq_hi[r]);
        }
    }
    if (ram_out) {
        FILE *f = fopen(ram_out, "wb");
        if (f) {
            fwrite(ram, 1, 0x01000000u, f);
            fclose(f);
            fprintf(stderr, "vf3sdl: wrote %s\n", ram_out);
        }
    }
    if (ta_out) {
        if (g_ta_file) {
            fclose(g_ta_file);
            g_ta_file = NULL;
            fprintf(stderr, "vf3sdl: wrote %s\n", ta_out);
        }
    }
    if (vram_out && pvr2.vram) {
        FILE *vf = fopen(vram_out, "wb");
        if (vf) { fwrite(pvr2.vram, 1, pvr2.vram_bytes, vf); fclose(vf); fprintf(stderr, "vf3sdl: wrote %s\n", vram_out); }
    }
    if (pvr_out) {
        if (vf3_pvr2_save_state(&pvr2, pvr_out)) {
            fprintf(stderr, "vf3sdl: cannot write %s\n", pvr_out);
            status = 1;
        } else {
            fprintf(stderr, "vf3sdl: wrote %s\n", pvr_out);
        }
    }
    if (aram_out) {
        FILE *file = fopen(aram_out, "wb");
        const size_t written = file ? fwrite(vf3_native_aica_model()->ram, 1, VF3_AICA_RAM_SIZE, file) : 0;
        const int closed = file ? fclose(file) : -1;
        if (written != VF3_AICA_RAM_SIZE || closed != 0) {
            fprintf(stderr, "vf3sdl: cannot write %s\n", aram_out);
            status = 1;
        } else {
            fprintf(stderr, "vf3sdl: wrote %s\n", aram_out);
        }
    }
    if (dump) {
        unsigned w, h;
        vf3_pvr2_scanout_size(&pvr2, &w, &h);
        vf3_pvr2_scanout_argb(&pvr2, g_vblanks, g_scanout);
        if (write_ppm(dump, g_scanout, VF3_PVR2_WIDTH, w, h)) status = 1;
        else fprintf(stderr, "vf3sdl: wrote %s\n", dump);
    }
    if (g_wav) {
        if (g_clocked_audio) audio_field();
        wav_close();
        fprintf(stderr, "vf3sdl: wrote %s (%llu frames)\n", wav_out ? wav_out : "?",
                (unsigned long long)g_wav_frames);
    }
    if (g_audio) { SDL_DestroyAudioStream(g_audio); g_audio = NULL; }
    vf3_pvr2_free(&pvr2);
    vf3_sdl3_input_close();
    if (texture) SDL_DestroyTexture(texture);
    if (renderer) SDL_DestroyRenderer(renderer);
    if (window) SDL_DestroyWindow(window);
    if (!headless) SDL_Quit();
    free(ram);
    return status;
}
