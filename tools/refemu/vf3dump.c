/* vf3dump.c - the reference emulator's state dumper and hits probe.
 *
 * This file is ours; it is meant to be dropped into a Flycast checkout (see
 * docs/re/patches/reference_frame_dump.md for the two one-line hooks and the
 * build wiring).  It does two things:
 *
 * 1. It writes the SH-4 machine state in the *port's own recording format*,
 *    so a state captured from the emulator loads in the port unchanged.
 *    The port (src/fight/native_tick.c) reads a recording as a stream of
 *    64-bit records: a marker (low 16 bits 0xFA30 = entry registers,
 *    0xFA70 = the XF bank, 0xFA50 = RAM windows) followed by its payload.
 *
 *    The register file maps onto the port's state vector
 *    (src/fight/readable_fp.h):
 *      v[0..15]  r0..r15
 *      v[16]     pr
 *      v[17]     sr (T bit at bit 0)
 *      v[18]     fpscr
 *      v[19,20]  mac.l, mac.h
 *      v[21..36] fr0..fr15
 *      v[37..52] xf0..xf15   (the 0xFA70 record)
 *
 * 2. It counts how often each instruction of the game image is executed, so
 *    the game's own call structure can be measured instead of guessed.
 *
 * Environment:
 *   VF3_DUMP_STATE=<file>  where to write the recording
 *   VF3_DUMP_PC=<pc>       the guest PC(s) to dump at (default 0x8c09616a, the
 *                          fight scheduler); compared with the 29-bit mask, so
 *                          0x8c.... and 0x0c.... are the same code.  A comma
 *                          separated list dumps every listed PC in one run.
 *   VF3_DUMP_SKIP=<n>      skip the first n hits of each PC (default 0)
 *   VF3_DUMP_EVERY=<n>     dump every n hits of each PC (0: once)
 *   VF3_DUMP_NORAM=1        write the registers only, no RAM window (the
 *                          interrupt handlers' entry states: the RAM is the
 *                          game's, 16 MiB per dump is pure waste)
 *   VF3_DUMP_AICA_PC=<pc>   also serialize AICA registers, sound RAM, channels
 *                          and ARM7 state at this post-fetch PC
 *   VF3_DUMP_AICA_STATE=<file>  output file for that AICA serialization
 *   VF3_HITS=<file>        write the hits table (pc,hits) as csv
 *   VF3_PCM_DUMP=<file>    write 44.1 kHz signed 16-bit stereo (left/right)
 */
#include "vf3dump.h"

#include "hw/sh4/sh4_if.h"
#include "hw/sh4/sh4_mem.h"
#include "hw/sh4/sh4_sched.h"
#include "hw/aica/aica_if.h"
#include "hw/pvr/pvr_mem.h"
#include "hw/pvr/pvr_regs.h"
#include "serialize.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

/* Observe the game at its actual port-A Maple condition requests. A script
 * supplies inclusive start/exclusive end poll ranges and pressed KOS bits.
 * The trace records the actor state before this request delivers its input. */
u32 vf3ArcadePad(u32 buttons)
{
    struct Range { unsigned first, end, pressed; };
    static const auto ranges = [] {
        std::vector<Range> result;
        const char *path = getenv("VF3_ARCADE_PAD");
        if (path == nullptr)
            return result;
        FILE *file = fopen(path, "r");
        if (file == nullptr) {
            fprintf(stderr, "[vf3arcade] cannot open %s\n", path);
            return result;
        }
        Range range;
        while (fscanf(file, "%u %u %x", &range.first, &range.end, &range.pressed) == 3) {
            if (range.first >= range.end || range.pressed > 0xffff ||
                    (!result.empty() && result.back().end > range.first)) {
                fprintf(stderr, "[vf3arcade] invalid pad range in %s\n", path);
                result.clear();
                break;
            }
            result.push_back(range);
        }
        fclose(file);
        return result;
    }();
    static FILE *trace = []() -> FILE * {
        const char *path = getenv("VF3_ARCADE_TRACE");
        if (path == nullptr)
            return nullptr;
        FILE *file = fopen(path, "w");
        if (file != nullptr)
            fputs("poll,cycles,game_frame,scene,substate,next_scene,stage,dc_pressed,actor,identity,motion,x_bits,y_bits,z_bits,health,ring_out,"
                  "motion_frame,face_selector,face_default,eyelid4,eyelid5,eyelid6,eyelid7,"
                  "stream,stream_mode,stream_actor,stream_w0,stream_w2\n", file);
        else
            fprintf(stderr, "[vf3arcade] cannot write %s\n", path);
        return file;
    }();
    if (trace == nullptr && ranges.empty())
        return buttons;

    static unsigned poll;
    static size_t rangeIndex;
    ++poll;
    if (!ranges.empty()) {
        while (rangeIndex < ranges.size() && poll >= ranges[rangeIndex].end)
            ++rangeIndex;
        buttons = rangeIndex < ranges.size() && poll >= ranges[rangeIndex].first
            ? (~ranges[rangeIndex].pressed | 0xf901u) : ~0u;
    }
    if (trace != nullptr) {
        const unsigned gameFrame = ReadMem32(0x0c1fd7c8);
        const unsigned scene = ReadMem32(0x0c29b86c);
        const unsigned stage = ReadMem8(0x0c29b880) & 15;
        const unsigned ringOut = (ReadMem32(0x0c29bccc) >> 10) & 1;
        for (unsigned slot = 0; slot < 2; ++slot) {
            const u32 actor = ReadMem32(0x0c29bb94 + 4 * slot) & 0x1fffffff;
            const bool active = actor >= 0x0c000000 && actor < 0x0cfff000 &&
                (ReadMem32(actor) & 0x01000000);
            u32 position[3] = {};
            if (active) {
                for (unsigned axis = 0; axis < 3; ++axis) {
                    position[axis] = ReadMem32(actor + 0x10 + axis * 4);
                }
            }
            const u32 descriptor = active ? ReadMem32(actor + 0x54) & 0x1fffffff : 0u;
            const bool face = descriptor >= 0x0c000000 && descriptor < 0x0cffffce;
            const u32 stream = active ? ReadMem32(actor + 0x9a8) & 0x1fffffff : 0u;
            const bool streamOk = stream >= 0x0c000000 && stream < 0x0cffff00;
            fprintf(trace, "%u,%llu,%u,%u,%u,%u,%u,%u,%u,%d,%d,%08x,%08x,%08x,%u,%u,"
                           "%d,%d,%d,%d,%d,%d,%d,%08x,%d,%d,%d,%d\n",
                    poll, (unsigned long long)sh4_sched_now64(), gameFrame, scene & 255,
                    scene >> 24, (scene >> 16) & 255, stage, ~buttons & 0x06fe,
                    slot, active ? (int)ReadMem8(actor + 0x60) : -1,
                    active ? (int)ReadMem16(actor + 0x3c) : -1,
                    position[0], position[1], position[2],
                    active ? (unsigned)ReadMem16(actor + 0x46) : 0, ringOut,
                    active ? (int)ReadMem16(actor + 0x3e) : -1,
                    active ? (int)ReadMem16(actor + 0x2232) : -1,
                    face ? (int)ReadMem16(descriptor + 0x22) : -1,
                    face ? (int)ReadMem16(descriptor + 0x2a) : -1,
                    face ? (int)ReadMem16(descriptor + 0x2c) : -1,
                    face ? (int)ReadMem16(descriptor + 0x2e) : -1,
                    face ? (int)ReadMem16(descriptor + 0x30) : -1,
                    stream,
                    streamOk ? (int)ReadMem16(stream + 4) : -1,
                    streamOk ? (int)ReadMem8(stream + 3) : -1,
                    streamOk ? (int)ReadMem16(stream) : -1,
                    streamOk ? (int)ReadMem16(stream + 2) : -1);
        }
        fflush(trace);
    }
    return buttons;
}

namespace {

constexpr u32 RAM_BASE = 0x0C000000;
constexpr u32 RAM_LEN = 0x01000000;      /* the Dreamcast's 16 MiB of main RAM */
constexpr u32 MARK_REGS = 0xFA30;
constexpr u32 MARK_XF = 0xFA70;
constexpr u32 MARK_WINDOWS = 0xFA50;
constexpr u32 VF3_PVR_DUMP_MAX_FRAMES = 16;   /* the frames one run can dump */

const char *statePath = nullptr;
u32 skipHits = 0;
u32 everyHits = 0;          /* dump every n hits (0: once) */
bool noRam = false;         /* write the registers only */
bool initialized = false;

constexpr int MAX_TARGETS = 8;
struct Target {
    u32 pc;
    u32 every;         /* dump every n hits (0: once) */
    u32 skip;          /* skip the first n hits */
    bool noRam;        /* registers only */
    u32 hits;
    bool done;
};
Target targets[MAX_TARGETS];
int targetCount = 0;

/* The hits probe: the game image is the RAM copy of 1ST_READ at 0x0C010000,
 * 0x120000 bytes; the table is indexed by the offset of the instruction. */
constexpr u32 IMAGE_BASE = 0x0C010000;
constexpr u32 IMAGE_SIZE = 0x120000;
const char *hitsPath = nullptr;
std::vector<u32> hitsTable;
u64 instrCount = 0;
u64 nextHitsDump = 0;
std::atomic<u64> pcmFrames{0};

/* The Tile Accelerator's input and the PVR2's own state. */
const char *taPath = nullptr;
FILE *taFile = nullptr;
u64 taBlocks = 0;
u32 taFrames = 0;
const char *pvrPath = nullptr;
bool pvrDumped = false;
const char *pvrAtPath = nullptr;  /* the VRAM dumped at a chosen frame */
u32 pvrDumpFrame = 0;        /* the frame the VRAM dump is taken at */
u32 pvrDumpFrames[VF3_PVR_DUMP_MAX_FRAMES];  /* the frames to dump at */
u32 pvrDumpFrameCount = 0;   /* how many of them there are */
u32 taFrameCount = 0;        /* the frames seen since the capture started */

void put32(FILE *f, u32 v) {
    fwrite(&v, 4, 1, f);
}

void put64(FILE *f, u64 v) {
    fwrite(&v, 8, 1, f);
}

void putMarker(FILE *f, u32 pc, u32 tag) {
    put64(f, ((u64)pc << 16) | tag);
}

void writeState(const Sh4Context *ctx, const char *path, bool noRamWindow) {
    FILE *f = fopen(path, "wb");
    if (f == nullptr) {
        fprintf(stderr, "[vf3dump] cannot write %s\n", path);
        return;
    }
    putMarker(f, ctx->pc, MARK_REGS);
    for (int i = 0; i < 16; ++i)
        put64(f, ctx->r[i]);
    put64(f, ctx->pr);
    put64(f, ctx->sr.getFull());
    put64(f, ctx->fpscr.full);
    put64(f, ctx->mac.l);
    put64(f, ctx->mac.h);
    for (int i = 0; i < 16; ++i) {
        u32 bits;
        memcpy(&bits, &ctx->fr[i], sizeof bits);
        put64(f, bits);
    }
    putMarker(f, ctx->pc, MARK_XF);
    for (int i = 0; i < 16; ++i) {
        u32 bits;
        memcpy(&bits, &ctx->xf[i], sizeof bits);
        put64(f, (u64)bits << 16);
    }
    if (!noRamWindow) {
        putMarker(f, ctx->pc, MARK_WINDOWS);
        put64(f, 1);                       /* one window */
        put64(f, RAM_BASE);
        put64(f, RAM_LEN);
        const u8 *ram = GetMemPtr(RAM_BASE, RAM_LEN);
        if (ram == nullptr) {
            fprintf(stderr, "[vf3dump] no main RAM at %08x\n", RAM_BASE);
            fclose(f);
            return;
        }
        for (u32 i = 0; i < RAM_LEN / 4; ++i) {
            u32 word;
            memcpy(&word, ram + 4 * i, 4);
            put64(f, word);
        }
    }
    fclose(f);
    fprintf(stderr, "[vf3dump] wrote %s at pc %08x (r15 %08x pr %08x gbr %08x)\n",
            path, ctx->pc, ctx->r[15], ctx->pr, ctx->gbr);
}

/* The dump file name: "<path>.<hitcount>" for a single target (the original
 * naming) and "<path>.<pc>.<hitcount>" when several PCs share the run.  With
 * VF3_DUMP_EVERY=0 the single-target case keeps the original "<path>". */
void dumpName(char *out, size_t n, const char *path, u32 pc, u32 hits, bool once) {
    if (targetCount == 1) {
        if (once)
            snprintf(out, n, "%s", path);
        else
            snprintf(out, n, "%s.%06u", path, hits);
    } else if (once) {
        snprintf(out, n, "%s.%08x", path, pc);
    } else {
        snprintf(out, n, "%s.%08x.%06u", path, pc, hits);
    }
}

} // namespace

/* The Tile Accelerator's input, in the order the hardware receives it.  The
 * port's own FIFO has to match this stream word for word, so the blocks are
 * recorded exactly as they are handed to the TA. */
/* TA input of the frames in VF3_DRAW_TAS, with the code that emitted it, to
 * "<VF3_DRAW_LOG>.ta": "ta pc pr w0..w7 [return-address candidates]". */
static void dumpDrawBlock(const void *block32) {
    static const char *drawPath = getenv("VF3_DRAW_LOG");
    static const char *drawTas = getenv("VF3_DRAW_TAS");
    if (!drawPath || !drawTas || taFrameCount == 0)
        return;
    bool wanted = false;
    for (const char *p = drawTas; *p; ) {
        char *next;
        wanted |= strtoul(p, &next, 10) == taFrameCount - 1;
        p = *next == ',' ? next + 1 : "";
    }
    if (!wanted)
        return;
    static FILE *file = fopen((std::string(drawPath) + ".ta").c_str(), "w");
    if (!file)
        std::abort();
    u32 words[8];
    memcpy(words, block32, sizeof words);
    fprintf(file, "%u %08x %08x", taFrameCount - 1, Sh4cntx.pc, Sh4cntx.pr);
    for (u32 word : words)
        fprintf(file, " %08x", word);
    if ((words[0] >> 29) == 4 || (words[0] >> 29) == 5) {
        u32 sp = Sh4cntx.r[15];
        for (int found = 0, i = 0; i < 64 && found < 8; ++i, sp += 4) {
            if ((sp & 0x1fffffff) < RAM_BASE || (sp & 0x1fffffff) >= RAM_BASE + RAM_LEN - 4)
                break;
            const u32 value = ReadMem32(sp);
            if ((value & 1) == 0 && (value & 0x1fffffff) >= 0x0c030000 &&
                    (value & 0x1fffffff) < 0x0c100000) {
                fprintf(file, " %08x", value);
                ++found;
            }
        }
    }
    fputc('\n', file);
}

/* The opaque modifier-volume list (the fighters' shadows) from TA 150 on:
 * ta, kind (0 header: PCW, ISP; 1 triangle: screen x, y, 1/w three times),
 * nine words. A header is one 32-byte block; a triangle is two. */
static void dumpTitleShadow(const void *block32) {
    static const char *path = getenv("VF3_TITLE_SHADOW");
    static const char *limit = getenv("VF3_TITLE_POSES_END");
    static const unsigned end = limit ? strtoul(limit, nullptr, 10) : 0;
    static bool volumes = false, half = false;
    static u32 first[8];
    if (!path || taFrameCount <= 150 || (end && taFrameCount > end))
        return;
    u32 words[8];
    memcpy(words, block32, sizeof words);
    static FILE *file = fopen(path, "wb");
    if (!file)
        std::abort();
    u32 record[11] = {taFrameCount - 1};
    if (half) {
        half = false;
        record[1] = 1;
        memcpy(record + 2, first + 1, 7 * sizeof(u32));
        memcpy(record + 9, words, 2 * sizeof(u32));
    } else if ((words[0] >> 29) == 4) {
        volumes = ((words[0] >> 24) & 7) == 1;
        if (!volumes)
            return;
        record[2] = words[0];
        record[3] = words[1];
    } else {
        if ((words[0] >> 29) == 0)
            volumes = false;
        if (volumes && (words[0] >> 29) == 7) {
            memcpy(first, words, sizeof first);
            half = true;
        }
        return;
    }
    if (fwrite(record, sizeof record, 1, file) != 1 || fflush(file) != 0)
        std::abort();
}

void vf3DumpTaBlock(const void *block32) {
    dumpTitleShadow(block32);
    dumpDrawBlock(block32);
    if (taPath == nullptr)
        return;
    if (taFile == nullptr) {
        taFile = fopen(taPath, "wb");
        if (taFile == nullptr) {
            fprintf(stderr, "[vf3dump] cannot write %s\n", taPath);
            taPath = nullptr;
            return;
        }
    }
    static const bool yuvSpritesOnly = getenv("VF3_TA_YUV_SPRITES_ONLY") != nullptr;
    static unsigned pendingSpriteBlocks = 0;
    if (yuvSpritesOnly && pendingSpriteBlocks == 0) {
        u32 words[4];
        memcpy(words, block32, sizeof words);
        if ((words[0] >> 29) != 5 || !(words[0] & 8) || ((words[3] >> 27) & 7) != 3)
            return;
        pendingSpriteBlocks = 3;
    }
    if (yuvSpritesOnly)
        --pendingSpriteBlocks;
    fwrite(block32, 32, 1, taFile);
    ++taBlocks;
    static const bool traceSprites = getenv("VF3_TA_SPRITE_TRACE") != nullptr;
    static const char *traceWord = getenv("VF3_TA_TRACE_WORD");
    static const u32 watchedWord = traceWord ? (u32)strtoul(traceWord, nullptr, 0) : 0;
    if (traceSprites || traceWord) {
        u32 header;
        memcpy(&header, block32, sizeof header);
        if (traceSprites && (header >> 29) == 5)
            fprintf(stderr, "[vf3sprite] TA %u PC %08x PR %08x header %08x\n",
                    taFrameCount ? taFrameCount - 1 : 0, Sh4cntx.pc, Sh4cntx.pr, header);
        if (traceWord && header == watchedWord)
            fprintf(stderr, "[vf3taword] TA %u PC %08x PR %08x word %08x\n",
                    taFrameCount ? taFrameCount - 1 : 0, Sh4cntx.pc, Sh4cntx.pr, header);
    }
}

static const char *ramWriteRange() {
    static const char *range = getenv("VF3_DUMP_WRITE_RANGE");
    return range;
}

void vf3DumpRamWrite(u32 address, u64 value, unsigned bytes) {
    const char *range = ramWriteRange();
    if (range == nullptr)
        return;
    static const auto bounds = [] {
        unsigned start = 0, length = 0;
        if (sscanf(ramWriteRange(), "%x,%x", &start, &length) != 2)
            length = 0;
        start &= 0x1fffffffu;
        return std::make_pair(start, start + length);
    }();
    address &= 0x1fffffffu;
    if (bounds.first < bounds.second && address < bounds.second && address + bytes > bounds.first)
        fprintf(stderr, "[vf3write] TA %u PC %08x PR %08x %08x/%u = %016llx\n",
                taFrameCount ? taFrameCount - 1 : 0, Sh4cntx.pc, Sh4cntx.pr,
                address, bytes, static_cast<unsigned long long>(value));
}

void vf3DumpRamSq(u32 dest, const void *block32) {
    if (ramWriteRange() == nullptr)
        return;
    const u32 address = 0x0c000000u | (dest & 0x00ffffe0u);
    const auto *data = static_cast<const u8 *>(block32);
    for (unsigned offset = 0; offset < 32; offset += 4) {
        u32 word;
        memcpy(&word, data + offset, sizeof word);
        vf3DumpRamWrite(address + offset, word, sizeof word);
    }
}

static void dumpTitlePose(u64 cycles) {
    static const char *path = getenv("VF3_TITLE_POSES");
    if (path == nullptr || taFrameCount == 0)
        return;
    static const char *limit = getenv("VF3_TITLE_POSES_END");
    static const unsigned end = limit ? strtoul(limit, nullptr, 10) : 0;
    if (end && taFrameCount > end)
        return;
    static FILE *file = fopen(path, "wb");
    static const char *contextPath = getenv("VF3_TITLE_POSE_CONTEXT");
    static FILE *context = contextPath ? fopen(contextPath, "wb") : nullptr;
    if (!file || (contextPath && !context))
        std::abort();
    put32(file, taFrameCount - 1);
    put32(file, (u32)cycles);
    put32(file, (u32)(cycles >> 32));
    if (context) {
        put32(context, taFrameCount - 1);
        put32(context, (u32)cycles);
        put32(context, (u32)(cycles >> 32));
    }
    /* Keep the post-draw hand angles with the pose that reached the TA. */
    for (u32 base : {0x0c1fefe4u, 0x0c20138cu}) {
        const u8 *actor = GetMemPtr(base, 0x22ec);
        const unsigned fields[][2] = {
            {0x10, 12}, {0x1e, 2}, {0, 4}, {0x3c, 4}, {0x1d04, 252}, {0x208c, 60},
            {0x22e4, 2}, {0x22e8, 2}, {0x22ea, 2}, {0x2130, 50}, {0x21e4, 50},
        };
        if (!actor)
            std::abort();
        for (const auto &field : fields)
            if (fwrite(actor + field[0], field[1], 1, file) != 1)
                std::abort();
        if (context && (fwrite(actor + 0x48, 4, 1, context) != 1 ||
                        fwrite(actor + 0x22bc, 4, 1, context) != 1 ||
                        fwrite(actor + 0x1fd4, 8, 1, context) != 1))
            std::abort();
    }
    if (fflush(file) != 0 || (context && fflush(context) != 0))
        std::abort();
}

/* The frame boundary.  The marker is a block of its own: the first word is a
 * magic that no TA block carries, the second the frame's number and the
 * next two the SH-4 cycle count at TA_LIST_INIT. */
void vf3DumpTaFrame() {
    if (taPath == nullptr)
        return;
    if (taFile == nullptr) {
        taFile = fopen(taPath, "wb");
        if (taFile == nullptr) {
            fprintf(stderr, "[vf3dump] cannot write %s\n", taPath);
            taPath = nullptr;
            return;
        }
    }
    u32 marker[8];
    marker[0] = 0xDEADBE01u;
    marker[1] = taFrameCount;
    const u64 cycles = sh4_sched_now64();
    dumpTitlePose(cycles);
    marker[2] = (u32)cycles;
    marker[3] = (u32)(cycles >> 32);
    const u64 samples = pcmFrames.load(std::memory_order_relaxed);
    static const bool traceTitle = getenv("VF3_TITLE_TRACE") != nullptr;
    if (traceTitle) {
        const u32 scene = 0x0c29b864u;
        const u32 state = ReadMem32(scene + 8);
        fprintf(stderr, "[vf3title] TA %u cycle %llu state %u next %u sub %u countdown %d\n",
                taFrameCount, (unsigned long long)cycles, state & 255u,
                (state >> 16) & 255u, state >> 24, (s32)ReadMem32(scene + 12));
    }
    marker[4] = (u32)samples;
    marker[5] = (u32)(samples >> 32);
    marker[6] = marker[7] = 0;
    fwrite(marker, 32, 1, taFile);
    ++taFrames;
    ++taFrameCount;
    /* the VRAM can be dumped at a chosen frame: the attract screen's textures
     * change while it runs, so the state has to be taken where the frame is.
     * The frame list is comma separated, and each dump gets its own file. */
    if (pvrAtPath != nullptr && pvrDumpFrameCount > 0) {
        for (u32 i = 0; i < pvrDumpFrameCount; ++i) {
            if (taFrameCount != pvrDumpFrames[i])
                continue;
            char name[1200];
            snprintf(name, sizeof name, "%s.%u", pvrAtPath, taFrameCount);
            vf3DumpPvrState(name);
            /* the frame is done with: the slot is freed */
            pvrDumpFrames[i] = 0;
            break;
        }
        /* drop the frames that have passed */
        u32 keep = 0;
        for (u32 i = 0; i < pvrDumpFrameCount; ++i) {
            if (pvrDumpFrames[i] != 0)
                pvrDumpFrames[keep++] = pvrDumpFrames[i];
        }
        pvrDumpFrameCount = keep;
    }
}

bool vf3DumpPcmEnabled() {
    static const char *path = getenv("VF3_PCM_DUMP");
    return path && *path;
}

void vf3DumpPcm(s16 left, s16 right) {
    static FILE *file = []() -> FILE * {
        const char *path = getenv("VF3_PCM_DUMP");
        if (!path || !*path) return nullptr;
        FILE *output = fopen(path, "wb");
        if (!output) fprintf(stderr, "[vf3dump] cannot write %s\n", path);
        return output;
    }();
    if (!file) return;
    const s16 frame[2] = {left, right};
    if (fwrite(frame, sizeof frame, 1, file) == 1)
        pcmFrames.fetch_add(1, std::memory_order_relaxed);
}

void vf3DumpKeyOn(u32 channel, u32 address, u32 format, u32 loopEnd) {
    if (!vf3DumpPcmEnabled()) return;
    const u64 samples = pcmFrames.load(std::memory_order_relaxed);
    fprintf(stderr, "[vf3aica] key-on sample %llu channel %u address %06x format %u loop-end %u\n",
            (unsigned long long)samples, channel, address, format, loopEnd);
    static bool dumped = false;
    if (!dumped) {
        dumped = true;
        const char *path = getenv("VF3_KEYON_ARAM");
        if (path && *path) {
            FILE *file = fopen(path, "wb");
            if (!file) {
                fprintf(stderr, "[vf3aica] cannot open %s\n", path);
                return;
            }
            const size_t written = fwrite(&aica::aica_ram[0], 1, ARAM_SIZE, file);
            if (fclose(file) != 0 || written != ARAM_SIZE)
                fprintf(stderr, "[vf3aica] cannot finish %s\n", path);
        }
    }
}

void vf3DumpAicaQueueWrite(u32 offset, u32 value, unsigned bytes) {
    if (!vf3DumpPcmEnabled()) return;
    if (offset < 0x40u || (offset >= 0x50u && offset < 0x90u) ||
        (offset >= 0xB8u && offset < 0x400u) || offset >= 0x500u) return;
    fprintf(stderr, "[vf3aica] queue sample %llu sh4 %08x offset %04x value %08x bytes %u\n",
            (unsigned long long)pcmFrames.load(std::memory_order_relaxed), Sh4cntx.pc, offset, value, bytes);
    static const char *commandState = getenv("VF3_AICA_COMMAND_STATE");
    static const char *command = getenv("VF3_AICA_COMMAND_WORD");
    static bool dumped = false;
    if (dumped || !commandState || !command || offset < 0x400u || bytes != 4 ||
        value != std::strtoul(command, nullptr, 0))
        return;
    dumped = true;
    Serializer size;
    aica::serialize(size);
    std::vector<u8> data(size.size());
    Serializer state(data.data(), data.size());
    aica::serialize(state);
    FILE *file = fopen(commandState, "wb");
    if (!file)
        std::abort();
    const u64 sample = pcmFrames.load(std::memory_order_relaxed);
    const u32 header[] = { offset, value };
    const size_t headerWritten = fwrite(header, sizeof header, 1, file);
    const size_t sampleWritten = fwrite(&sample, sizeof sample, 1, file);
    const size_t stateWritten = fwrite(data.data(), 1, data.size(), file);
    if (fclose(file) != 0 || headerWritten != 1 || sampleWritten != 1 || stateWritten != data.size())
        std::abort();
}

void vf3DumpGdRead(u32 fad, u32 count, u32 destination) {
    static const bool enabled = getenv("VF3_GDREAD_TRACE") != nullptr;
    if (!enabled) return;
    fprintf(stderr, "[vf3gd] DMA cycle %llu fad %06x count %u dest %08x\n",
            (unsigned long long)sh4_sched_now64(), fad, count, destination);
}

/* The PVR2's register file and its VRAM, next to the state dump. */
void vf3DumpPvrState(const char *path) {
    FILE *f = fopen(path, "wb");
    if (f == nullptr) {
        fprintf(stderr, "[vf3dump] cannot write %s\n", path);
        return;
    }
    const u32 vramSize = (u32)VRAM_SIZE;
    put32(f, (u32)pvr_RegSize);
    put32(f, vramSize);
    fwrite(pvr_regs, 1, pvr_RegSize, f);
    /* the VRAM region's memory is private, so it is read through its index */
    std::vector<u8> mem(vramSize);
    for (u32 i = 0; i < vramSize; ++i)
        mem[i] = vram[i];
    fwrite(mem.data(), 1, vramSize, f);
    fclose(f);
    fprintf(stderr, "[vf3dump] pvr state: %u register bytes, %u VRAM bytes -> %s\n",
            (u32)pvr_RegSize, vramSize, path);
}

/* The PVR2's state belongs to the state it was taken with, so it is written
 * once, next to the first state the emulator loads. */
void vf3DumpPvrStateOnce() {
    if (!initialized)
        vf3DumpInit();
    if (pvrPath == nullptr || pvrDumped)
        return;
    pvrDumped = true;
    vf3DumpPvrState(pvrPath);
}

void vf3DumpInit() {
    if (initialized)
        return;
    initialized = true;
    const char *hp = getenv("VF3_HITS");
    if (hp != nullptr && *hp != '\0') {
        hitsPath = hp;
        hitsTable.assign(IMAGE_SIZE / 4, 0);
    }
    const char *tap = getenv("VF3_TA_DUMP");
    if (tap != nullptr && *tap != '\0')
        taPath = tap;
    const char *pvp = getenv("VF3_PVR_DUMP");
    if (pvp != nullptr && *pvp != '\0')
        pvrPath = pvp;
    const char *pvpf = getenv("VF3_PVR_DUMP_FRAME");
    if (pvpf != nullptr && *pvpf != '\0') {
        /* a comma separated list of frames: the first one that comes is
         * dumped, and the rest are left for the following runs */
        char list[256];
        snprintf(list, sizeof list, "%s", pvpf);
        char *p = list;
        u32 next = 0;
        while (*p != '\0') {
            char *end = nullptr;
            const u32 f = (u32)strtoul(p, &end, 0);
            if (end == p)
                break;
            if (next == 0)
                next = f;
            p = end;
            while (*p == ',' || *p == ' ')
                ++p;
        }
        pvrDumpFrame = next;
    }
    const char *pvpa = getenv("VF3_PVR_DUMP_AT");
    if (pvpa != nullptr && *pvpa != '\0')
        pvrAtPath = pvpa;
    const char *pvpal = getenv("VF3_PVR_DUMP_AT_FRAMES");
    if (pvpal != nullptr && *pvpal != '\0') {
        /* The frames the VRAM is dumped at, comma separated.  Several of them
         * can be taken in one run, which is what a pixel comparison needs: the
         * framebuffer of a frame is only there after the frame was rendered,
         * so the render of frame N is in the dump of frame N+1 while the
         * textures of frame N are in the dump of frame N. */
        char list[256];
        snprintf(list, sizeof list, "%s", pvpal);
        char *p = list;
        while (*p != '\0' && pvrDumpFrameCount < VF3_PVR_DUMP_MAX_FRAMES) {
            char *end = nullptr;
            const u32 f = (u32)strtoul(p, &end, 0);
            if (end == p)
                break;
            pvrDumpFrames[pvrDumpFrameCount++] = f;
            p = end;
            while (*p == ',' || *p == ' ')
                ++p;
        }
    }
    const char *path = getenv("VF3_DUMP_STATE");
    if (path == nullptr || *path == '\0')
        return;
    statePath = path;
    const char *noRamEnv = getenv("VF3_DUMP_NORAM");
    noRam = noRamEnv != nullptr && *noRamEnv != '\0' && noRamEnv[0] != '0';
    const char *skip = getenv("VF3_DUMP_SKIP");
    if (skip != nullptr && *skip != '\0')
        skipHits = (u32)strtoul(skip, nullptr, 0);
    const char *every = getenv("VF3_DUMP_EVERY");
    if (every != nullptr && *every != '\0')
        everyHits = (u32)strtoul(every, nullptr, 0);
    const char *pc = getenv("VF3_DUMP_PC");
    const char *list = (pc != nullptr && *pc != '\0') ? pc : "0x8c09616a";
    /* A comma separated list: every listed PC gets its own dump series.  Each
     * entry may carry its own options, "pc[:every[:skip[:noram]]]", so one run
     * can capture a series of frame states and the single entry state of an
     * interrupt handler (the handler's RAM is the game's: 16 MiB per dump is
     * pure waste, the registers are what the port needs). */
    const char *p = list;
    while (*p != '\0' && targetCount < MAX_TARGETS) {
        char *end = nullptr;
        const u32 v = (u32)strtoul(p, &end, 0);
        if (end == p)
            break;
        Target &t = targets[targetCount];
        t.pc = v;
        t.every = everyHits;
        t.skip = skipHits;
        t.noRam = noRam;
        t.hits = 0;
        t.done = false;
        /* the per-target options */
        int field = 0;
        while (*end == ':') {
            ++end;
            char *optEnd = nullptr;
            const u32 o = (u32)strtoul(end, &optEnd, 0);
            if (optEnd == end)
                break;
            if (field == 0) t.every = o;
            else if (field == 1) t.skip = o;
            else t.noRam = (o != 0);
            ++field;
            end = optEnd;
        }
        ++targetCount;
        p = end;
        while (*p == ',' || *p == ' ')
            ++p;
    }
    fprintf(stderr, "[vf3dump] state=%s targets:", statePath);
    for (int i = 0; i < targetCount; ++i)
        fprintf(stderr, " %08x(every=%u skip=%u noram=%d)", targets[i].pc, targets[i].every,
                targets[i].skip, targets[i].noRam ? 1 : 0);
    fprintf(stderr, "\n");
}

void vf3DumpCheck(u32 pc) {
    if (!initialized)
        vf3DumpInit();
    /* Every model submission of the selected frames: VF3_DRAW_TAS=277,2420 */
    if ((pc & 0x1fffffff) == 0x0c0a7664 && taFrameCount != 0) {
        static const char *drawPath = getenv("VF3_DRAW_LOG");
        static const char *drawTas = getenv("VF3_DRAW_TAS");
        bool wanted = false;
        for (const char *p = drawTas; drawPath && p && *p; ) {
            char *next;
            wanted |= strtoul(p, &next, 10) == taFrameCount - 1;
            p = *next == ',' ? next + 1 : "";
        }
        if (wanted && Sh4cntx.r[4] < 0x10a4) {
            static FILE *draws = fopen(drawPath, "w");
            if (!draws)
                std::abort();
            fprintf(draws, "%u %u %08x %08x %u %u", taFrameCount - 1, Sh4cntx.r[4],
                    ReadMem32(0x0c2a1c3c + Sh4cntx.r[4] * 4), Sh4cntx.pr,
                    ReadMem32(0x0c1fefe4 + 0x70), ReadMem32(0x0c20138c + 0x70));
            for (int i = 0; i < 16; ++i) {
                u32 bits;
                memcpy(&bits, &Sh4cntx.xf[i], 4);
                fprintf(draws, " %08x", bits);
            }
            fputc('\n', draws);
            fflush(draws);
        }
    }
    /* Cloth (0x8c072b50): each simulated panel is an ordinary linked model whose
     * vertex array is swapped for the simulated one around its submission
     * (r12 at 0x8c072ca0, r13 at 0x8c072caa). Record: ta, costume, model node,
     * head anchor, ROB base, vertex count, XF, count * {position, normal}. */
    if (((pc & 0x1fffffff) == 0x0c072ca2 || (pc & 0x1fffffff) == 0x0c072cac) &&
        taFrameCount >= 150) {
        static const char *path = getenv("VF3_TITLE_CLOTH");
        static const char *limit = getenv("VF3_TITLE_POSES_END");
        static const unsigned end = limit ? strtoul(limit, nullptr, 10) : 0;
        if (path && (!end || taFrameCount <= end)) {
            const u32 node = Sh4cntx.r[(pc & 0x1fffffff) == 0x0c072ca2 ? 12 : 13];
            const u32 owner = ReadMem32(Sh4cntx.r[15]);
            const u32 block = node ? ReadMem32(node + 4) : 0;
            const u32 vertices = block ? ReadMem32(block + 4) : 0;
            const u32 count = block ? ReadMem32(block + 8) : 0;
            const u32 player = (owner & 0x1fffffff) == 0x0c20138c ? 1 : 0;
            const u32 base = player ? 0x0c20138cu : 0x0c1fefe4u;
            const u32 head = ReadMem32(base + 0x70);
            if ((owner & 0x1fffffff) != base || head >= 0x10a4 || !vertices ||
                    count == 0 || count > 4096)
                std::abort();
            static FILE *cloth = fopen(path, "wb");
            if (!cloth)
                std::abort();
            put32(cloth, taFrameCount - 1);
            put32(cloth, ReadMem8(base + 0x60));
            put32(cloth, node & 0x1fffffff);
            put32(cloth, ReadMem32(0x0c2a1c3c + head * 4) & 0x1fffffff);
            put32(cloth, player ? 0x0c3d0800u : 0x0c350000u);
            put32(cloth, count);
            if (fwrite(Sh4cntx.xf, 4, 16, cloth) != 16)
                std::abort();
            for (u32 i = 0; i < count * 6; ++i)
                put32(cloth, ReadMem32(vertices + i * 4));
            if (fflush(cloth) != 0)
                std::abort();
        }
    }
    /* The interpreter advances PC before the instruction runs. */
    if ((pc & 0x1fffffff) == 0x0c0a7664 && taFrameCount >= 150) {
        static const char *path = getenv("VF3_TITLE_HAIR");
        static const char *limit = getenv("VF3_TITLE_POSES_END");
        static const unsigned end = limit ? strtoul(limit, nullptr, 10) : 0;
        const u32 selector = Sh4cntx.r[4];
        constexpr u32 descriptors = 0x0c2a1c3c;
        if (path && (!end || taFrameCount <= end) && selector < 0x10a4) {
            const u32 node = ReadMem32(descriptors + selector * 4) & 0x1fffffff;
            if (node < RAM_BASE || node >= RAM_BASE + RAM_LEN)
                return;
            const u32 caller = Sh4cntx.pr & 0x1fffffff;
            const bool attachment = caller == 0x0c094352 || caller == 0x0c094462 ||
                caller == 0x0c0941aa || caller == 0x0c0b1c78 || caller == 0x0c086a86;
            for (u32 base : {0x0c1fefe4u, 0x0c20138cu}) {
                /* Each player's ROB_*.POL loads at a fixed address and may
                 * overlap the head file's window, so a submission can yield
                 * two records: an offset from the head model, and (bit 31) an
                 * offset into ROB. tools/title_head_parts.py keeps only those
                 * that land exactly on a tagged slot. */
                const u32 body = base == 0x0c1fefe4u ? 0x0c350000u : 0x0c3d0800u;
                const u32 head = ReadMem32(base + 0x70);
                const u32 anchor = head < 0x10a4
                    ? ReadMem32(descriptors + head * 4) & 0x1fffffff : 0;
                const bool fromHead = anchor >= RAM_BASE && anchor < RAM_BASE + RAM_LEN &&
                    node > anchor && node - anchor < 0x100000;
                const bool fromBody = attachment && node >= body && node - body < 0x28000;
                for (int kind = 0; kind < 2; ++kind) {
                    if (kind == 0 ? !fromHead : !fromBody)
                        continue;
                    static FILE *hair = fopen(path, "wb");
                    if (!hair)
                        std::abort();
                    put32(hair, taFrameCount - 1);
                    put32(hair, ReadMem8(base + 0x60));
                    put32(hair, kind == 0 ? node - anchor : 0x80000000u | (node - body));
                    put32(hair, caller);
                    if (fwrite(Sh4cntx.xf, 4, 16, hair) != 16 || fflush(hair) != 0)
                        std::abort();
                }
            }
        }
    }
    if (hitsPath != nullptr) {
        if (pc >= IMAGE_BASE && pc < IMAGE_BASE + IMAGE_SIZE) {
            u32 off = pc - IMAGE_BASE;
            hitsTable[off >> 2]++;
        }
        if (++instrCount >= nextHitsDump) {
            nextHitsDump = instrCount + 100000000;
            FILE *h = fopen(hitsPath, "wb");
            if (h != nullptr) {
                fprintf(h, "pc,hits\n");
                for (u32 i = 0; i < hitsTable.size(); ++i)
                    if (hitsTable[i] != 0)
                        fprintf(h, "0x%08x,%u\n", IMAGE_BASE + 4 * i, hitsTable[i]);
                fclose(h);
            }
        }
    }
    /* A SH-4 RAM/register snapshot cannot reproduce an AICA mailbox service:
     * retain Flycast's serialized sound-chip state at the same instruction. */
    static const char *aicaStatePath = getenv("VF3_DUMP_AICA_STATE");
    static const char *aicaStatePcEnv = getenv("VF3_DUMP_AICA_PC");
    static const u32 aicaStatePc = aicaStatePcEnv ? (u32)strtoul(aicaStatePcEnv, nullptr, 0) : 0;
    static bool aicaStateDone = false;
    if (!aicaStateDone && aicaStatePath && *aicaStatePath && aicaStatePcEnv &&
        (pc & 0x1FFFFFFF) == (aicaStatePc & 0x1FFFFFFF)) {
        aicaStateDone = true;
        Serializer size;
        aica::serialize(size);
        std::vector<u8> data(size.size());
        Serializer state(data.data(), data.size());
        aica::serialize(state);
        FILE *file = fopen(aicaStatePath, "wb");
        if (!file) {
            fprintf(stderr, "[vf3dump] cannot write AICA state %s\n", aicaStatePath);
        } else {
            const size_t written = fwrite(data.data(), 1, data.size(), file);
            if (fclose(file) != 0 || written != data.size())
                fprintf(stderr, "[vf3dump] incomplete AICA state %s\n", aicaStatePath);
            else
                fprintf(stderr, "[vf3dump] wrote AICA state %s at pc %08x (%zu bytes)\n",
                        aicaStatePath, pc, written);
        }
    }
    if (statePath == nullptr)
        return;
    static const char *startTaIndex = getenv("VF3_DUMP_TA_INDEX");
    static const unsigned startTa = startTaIndex ? strtoul(startTaIndex, nullptr, 10) : 0;
    if (startTaIndex != nullptr && taFrameCount <= startTa)
        return;
    for (int i = 0; i < targetCount; ++i) {
        Target &t = targets[i];
        if (t.done)
            continue;
        if ((pc & 0x1FFFFFFF) != (t.pc & 0x1FFFFFFF))
            continue;
        if (t.hits++ < t.skip)
            continue;
        if (t.every == 0) {
            t.done = true;
            char path[1024];
            dumpName(path, sizeof path, statePath, t.pc, t.hits - 1, true);
            writeState(&Sh4cntx, path, t.noRam);
            fprintf(stderr, "[vf3state] instruction %08x cycle %llu\n", pc - 2u,
                    (unsigned long long)sh4_sched_now64());
            vf3DumpPvrStateOnce();
            continue;
        }
        if ((t.hits - 1 - t.skip) % t.every != 0)
            continue;
        /* one file per dump, named after the hit count: the hit count is the
         * distance from the start of the run, so it maps the state onto the frame
         * the reference video shows. */
        char path[1024];
        dumpName(path, sizeof path, statePath, t.pc, t.hits - 1, false);
        writeState(&Sh4cntx, path, t.noRam);
        fprintf(stderr, "[vf3state] instruction %08x cycle %llu\n", pc - 2u,
                (unsigned long long)sh4_sched_now64());
        vf3DumpPvrStateOnce();
    }
}
