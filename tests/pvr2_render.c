/* tests/pvr2_render.c - rasterise a captured TA command stream.
 *
 * usage: vf3pvr <ta.bin> <pvr2_state.bin> <out.ppm> [--scanout] [--vram FILE]
 *               [--dump-pvr FILE] | --self-test
 *
 * The TA file holds the 32-byte blocks the hardware received (little-endian
 * words); the state file holds the PVR2's register file and its VRAM, as the
 * reference emulator's instrument wrote them.  The tool decodes the stream
 * with our own decoder, rasterises it with our own rasteriser and writes the
 * framebuffer out as a PPM, so a frame can be looked at (and diffed) without
 * running the whole game.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "render/pvr2.h"

static uint32_t *read_words(const char *path, unsigned *count)
{
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "cannot open %s\n", path); return NULL; }
    fseek(f, 0, SEEK_END);
    const long bytes = ftell(f);
    fseek(f, 0, SEEK_SET);
    const unsigned n = (unsigned)(bytes / 4);
    uint32_t *words = malloc((size_t)n * 4 ? (size_t)n * 4 : 4);
    if (!words || (n && fread(words, 4, n, f) != n)) {
        fprintf(stderr, "cannot read %s\n", path);
        free(words);
        fclose(f);
        return NULL;
    }
    fclose(f);
    *count = n;
    return words;
}

static int write_ppm(const char *path, const vf3_pvr2 *pvr, unsigned w, unsigned h,
                     const uint32_t *scanout)
{
    FILE *f = fopen(path, "wb");
    if (!f) { fprintf(stderr, "cannot write %s\n", path); return -1; }
    fprintf(f, "P6\n%u %u\n255\n", w, h);
    for (unsigned i = 0; i < w * h; ++i) {
        const uint32_t px = scanout ? scanout[(i / w) * VF3_PVR2_WIDTH + i % w] :
                                     vf3_pvr2_pixel(pvr, i % w, i / w);
        const unsigned char rgb[3] = {
            (unsigned char)((px >> 16) & 0xFFu),
            (unsigned char)((px >> 8) & 0xFFu),
            (unsigned char)(px & 0xFFu)
        };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
    return 0;
}

static int check_itp_current(void)
{
    enum { ISP_BASE = 0x128, ITP_CURRENT = 0x138, LIST_INIT = 0x144 };
    vf3_pvr2 pvr;
    vf3_pvr2_init(&pvr);
    if (!pvr.regs) {
        vf3_pvr2_free(&pvr);
        return 1;
    }
    vf3_pvr2_reg_store(&pvr, ISP_BASE, 0x00400000);
    vf3_pvr2_reg_store(&pvr, LIST_INIT, 0);
    const uint32_t before = pvr.regs[ITP_CURRENT / 4];
    vf3_pvr2_reg_store(&pvr, LIST_INIT, 0x80000000);
    vf3_pvr2_reg_store(&pvr, ISP_BASE, 0);
    vf3_pvr2_reg_store(&pvr, ITP_CURRENT, 0);
    const uint32_t latched = pvr.regs[ITP_CURRENT / 4];
    vf3_pvr2_reg_store(&pvr, LIST_INIT, 0x80000000);
    const uint32_t after = pvr.regs[ITP_CURRENT / 4];
    vf3_pvr2_free(&pvr);

    const int valid = before == 0 && latched == 0x00400000 && after == 0;
    fprintf(valid ? stdout : stderr, "PVR ISP parameter pointer latch: %s\n", valid ? "ok" : "failed");
    return !valid;
}

static int check_scanout_banks(void)
{
    static uint32_t scanout[VF3_PVR2_PIXELS];
    vf3_pvr2 pvr;
    vf3_pvr2_init(&pvr);
    if (!pvr.regs || !pvr.vram || !pvr.fb || !pvr.depth) {
        vf3_pvr2_free(&pvr);
        return 1;
    }

    /* The logo's interleaved RGB565 layout, with different read/write banks. */
    vf3_pvr2_reg_store(&pvr, 0x44, 5);
    vf3_pvr2_reg_store(&pvr, 0x48, 9);
    vf3_pvr2_reg_store(&pvr, 0x4c, 160);
    vf3_pvr2_reg_store(&pvr, 0x50, 0x600000);
    vf3_pvr2_reg_store(&pvr, 0x54, 0x600500);
    vf3_pvr2_reg_store(&pvr, 0x5c, 0x1413b53f);
    vf3_pvr2_reg_store(&pvr, 0x60, 0x200000);
    vf3_pvr2_reg_store(&pvr, 0x68, 0x027f0000);
    vf3_pvr2_reg_store(&pvr, 0x6c, 0x01df0000);
    vf3_pvr2_reg_store(&pvr, 0xd0, 0x150);
    vf3_pvr2_vram_store_n(&pvr, 0x05600000, 0xf800, 2);
    vf3_pvr2_vram_store_n(&pvr, 0x05600500, 0x07e0, 2);

    /* A solid blue background in the pending render's parameter bank. */
    vf3_pvr2_reg_store(&pvr, 0x88, 0x3f800000);
    vf3_pvr2_reg_store(&pvr, 0x8c, 0x01000000);
    vf3_pvr2_vram_store(&pvr, 0x05000004, 0x20800000);
    vf3_pvr2_vram_store(&pvr, 0x05000018, 0xff);
    vf3_pvr2_vram_store(&pvr, 0x05000028, 0xff);
    vf3_pvr2_vram_store(&pvr, 0x05000038, 0xff);
    const vf3_ta_list empty = {0};
    vf3_pvr2_render_to_vram(&pvr, &empty);

    unsigned width, height;
    vf3_pvr2_scanout_size(&pvr, &width, &height);
    vf3_pvr2_scanout_argb(&pvr, 1, scanout);
    const int old_bank = scanout[0] == 0xfff80000 &&
                         scanout[VF3_PVR2_WIDTH] == 0xff00fc00;
    vf3_pvr2_reg_store(&pvr, 0x50, 0x200000);
    vf3_pvr2_reg_store(&pvr, 0x54, 0x200500);
    vf3_pvr2_scanout_argb(&pvr, 0, scanout);
    const int new_bank = scanout[0] == 0xff0000f8 &&
                         scanout[VF3_PVR2_WIDTH] == 0xff0000f8;
    vf3_pvr2_free(&pvr);

    const int valid = width == 640 && height == 476 && old_bank && new_bank;
    fprintf(valid ? stdout : stderr, "PVR RGB565 scanout bank swap: %s\n", valid ? "ok" : "failed");
    return !valid;
}

static int check_triangle_colours(void)
{
    vf3_ta_vertex vertices[] = {
        {.x = 0, .y = 0, .z = 1, .colour = 0xffff0000u},
        {.x = 4, .y = 0, .z = 1, .colour = 0xff00ff00u},
        {.x = 0, .y = 4, .z = 1, .colour = 0xff0000ffu},
        {.x = 4, .y = 0, .z = 1, .intensity = 0.5f},
        {.x = 8, .y = 0, .z = 1, .intensity = 0.5f},
        {.x = 4, .y = 4, .z = 1, .intensity = 0.5f},
        {.x = 8, .y = 0, .z = 1, .intensity = 1.0f},
        {.x = 12, .y = 0, .z = 1, .intensity = 1.0f},
        {.x = 8, .y = 4, .z = 1, .intensity = 1.0f},
    };
    vf3_ta_prim prims[] = {
        {.param = {.isp_tsp = 0xe0000000u, .tsp = 0x20800000u}, .count = 3},
        {.param = {.pcw = 0x20, .isp_tsp = 0xe0000000u, .tsp = 0x20900000u,
                   .face = {0.5f, 1.0f, 0.5f, 0.25f}, .param_type = VF3_TA_PARAM_FACE},
         .count = 3, .vstart = 3},
        {.param = {.pcw = 0x30, .isp_tsp = 0xe0000000u, .tsp = 0x20900000u},
         .count = 3, .vstart = 6},
    };
    const vf3_ta_list list = {.prims = prims, .count = 3, .verts = vertices, .vcount = 9};
    vf3_pvr2 pvr;
    vf3_pvr2_init(&pvr);
    vf3_pvr2_rasterise(&pvr, &list);
    /* Flat blue comes from the final vertex. Intensities 127 and 255 scale
     * the latched RGB bytes (255, 127, 63), leaving alpha at 127. */
    const int valid = pvr.color && pvr.color[0] == 0xff0000ffu &&
                      pvr.color[4] == 0x7f7e3f1fu && pvr.color[8] == 0x7ffe7e3eu;
    vf3_pvr2_free(&pvr);
    fprintf(valid ? stdout : stderr, "PVR flat colour and intensity latch: %s\n", valid ? "ok" : "failed");
    return !valid;
}

static int check_argb4444_texture(void)
{
    vf3_ta_vertex vertices[] = {
        {.x = 0, .y = 0, .z = 1},
        {.x = 4, .y = 0, .z = 1},
        {.x = 0, .y = 4, .z = 1},
    };
    vf3_ta_prim prim = {
        .param = {.pcw = 8, .isp_tsp = 0xe0000000u, .tsp = 0x20800000u,
                  .tcw = 0x10000000u},
        .count = 3,
    };
    const vf3_ta_list list = {.prims = &prim, .count = 1, .verts = vertices, .vcount = 3};
    vf3_pvr2 pvr;
    vf3_pvr2_init(&pvr);
    vf3_pvr2_vram_store_n(&pvr, 0x04000000, 0x8f24, 2);
    vf3_pvr2_rasterise(&pvr, &list);
    const int valid = pvr.color && pvr.color[0] == 0x88ff2244u;
    vf3_pvr2_free(&pvr);
    fprintf(valid ? stdout : stderr, "PVR ARGB4444 texture channels: %s\n", valid ? "ok" : "failed");
    return !valid;
}

static int check_subpixel_interpolation(void)
{
    vf3_ta_vertex vertices[] = {
        {.x = 206.4f, .y = 426.75f, .z = 625, .u = 0.15625f},
        {.x = 443.76f, .y = 426.75f, .z = 625, .u = 0.515625f},
        {.x = 206.4f, .y = 398.0f, .z = 625, .u = 0.15625f},
    };
    vf3_ta_prim prim = {
        .param = {.pcw = 8, .isp_tsp = 0xe0000000u, .tsp = 0x20800030u,
                  .tcw = 0x0c000000u},
        .count = 3,
    };
    const vf3_ta_list list = {.prims = &prim, .count = 1, .verts = vertices, .vcount = 3};
    vf3_pvr2 pvr;
    vf3_pvr2_init(&pvr);
    vf3_pvr2_vram_store(&pvr, 0x04000000u + 168u * 2u, 0xf8000000u);
    vf3_pvr2_vram_store(&pvr, 0x04000000u + 170u * 2u, 0x07e0u);
    vf3_pvr2_rasterise(&pvr, &list);
    /* On the subpixel grid, the sample at x=322.5 reaches just below u*512=170. */
    const int valid = pvr.color && pvr.color[413 * VF3_PVR2_WIDTH + 322] == 0xffff0000u;
    vf3_pvr2_free(&pvr);
    fprintf(valid ? stdout : stderr, "PVR subpixel texture interpolation: %s\n", valid ? "ok" : "failed");
    return !valid;
}

static int check_modifier_shadows(void)
{
    vf3_ta_vertex vertices[] = {
        {.x = 0, .y = 0, .z = 1, .colour = 0xffff0000u},
        {.x = 4, .y = 0, .z = 1, .colour = 0xffff0000u},
        {.x = 0, .y = 4, .z = 1, .colour = 0xffff0000u},
        {.x = 4, .y = 0, .z = 1, .colour = 0xffff0000u},
        {.x = 8, .y = 0, .z = 1, .colour = 0xffff0000u},
        {.x = 4, .y = 4, .z = 1, .colour = 0xffff0000u},
        {.x = 8, .y = 0, .z = 3, .colour = 0xffff0000u},
        {.x = 12, .y = 0, .z = 3, .colour = 0xffff0000u},
        {.x = 8, .y = 4, .z = 3, .colour = 0xffff0000u},
        {.x = 0, .y = 0, .z = 2}, {.x = 16, .y = 0, .z = 2}, {.x = 0, .y = 16, .z = 2},
        {.x = 0, .y = 0, .z = 2}, {.x = 1.5f, .y = 0, .z = 2}, {.x = 0, .y = 1.5f, .z = 2},
    };
    vf3_ta_prim prims[] = {
        {.param = {.pcw = 0x80, .isp_tsp = 0xe0000000u, .tsp = 0x20800000u}, .count = 3},
        {.param = {.isp_tsp = 0xe0000000u, .tsp = 0x20800000u}, .count = 3, .vstart = 3},
        {.param = {.pcw = 0x80, .isp_tsp = 0xe0000000u, .tsp = 0x20800000u}, .count = 3, .vstart = 6},
        {.param = {.pcw = 0x40, .isp_tsp = 0x20000000u}, .count = 3, .vstart = 9,
         .is_modvol = 1, .list_type = VF3_TA_LIST_OPAQUE_MODVOL},
        {.param = {.pcw = 0x40, .isp_tsp = 0x40000000u}, .count = 3, .vstart = 12,
         .is_modvol = 1, .list_type = VF3_TA_LIST_OPAQUE_MODVOL},
    };
    const vf3_ta_list list = {.prims = prims, .count = 5, .verts = vertices, .vcount = 15};
    vf3_pvr2 pvr;
    vf3_pvr2_init(&pvr);
    vf3_pvr2_reg_store(&pvr, 0x74, 128);
    vf3_pvr2_reg_store(&pvr, 0x68, 15u << 16);
    vf3_pvr2_reg_store(&pvr, 0x6c, 15u << 16);
    vf3_pvr2_rasterise(&pvr, &list);
    /* The exclusion, the disabled receiver and the nearer receiver stay red. */
    const int valid = pvr.fb && pvr.fb[0] == 0xf800u && pvr.fb[1] == 0x8000u &&
                      pvr.fb[4] == 0xf800u && pvr.fb[8] == 0xf800u;
    vf3_pvr2_free(&pvr);
    fprintf(valid ? stdout : stderr, "PVR modifier volume depth and receiver mask: %s\n",
            valid ? "ok" : "failed");
    return !valid;
}

static int check_depth_quantization(void)
{
    const float nearer = nextafterf(1.0f, 2.0f);
    vf3_ta_vertex vertices[] = {
        {.x = 0, .y = 0, .z = 1.0f, .colour = 0xffff0000u},
        {.x = 4, .y = 0, .z = 1.0f, .colour = 0xffff0000u},
        {.x = 0, .y = 4, .z = 1.0f, .colour = 0xffff0000u},
        {.x = 0, .y = 0, .z = nearer, .colour = 0xff00ff00u},
        {.x = 4, .y = 0, .z = nearer, .colour = 0xff00ff00u},
        {.x = 0, .y = 4, .z = nearer, .colour = 0xff00ff00u},
    };
    vf3_ta_prim prims[] = {
        {.param = {.isp_tsp = 0x80000000u, .tsp = 0x20800000u}, .count = 3},
        {.param = {.isp_tsp = 0x80000000u, .tsp = 0x20800000u}, .count = 3, .vstart = 3},
    };
    const vf3_ta_list list = {.prims = prims, .count = 2, .verts = vertices, .vcount = 6};
    vf3_pvr2 pvr;
    vf3_pvr2_init(&pvr);
    vf3_pvr2_rasterise(&pvr, &list);
    const int strict = pvr.color && pvr.color[0] == 0xffff0000u;
    prims[1].param.isp_tsp = 0xc0000000u;
    vf3_pvr2_rasterise(&pvr, &list);
    const int inclusive = pvr.color && pvr.color[0] == 0xff00ff00u;
    vf3_pvr2_free(&pvr);
    const int valid = strict && inclusive;
    fprintf(valid ? stdout : stderr, "PVR depth ties at 24 bits: %s\n", valid ? "ok" : "failed");
    return !valid;
}

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "--self-test")) {
        const int itp_failed = check_itp_current();
        const int scanout_failed = check_scanout_banks();
        const int colour_failed = check_triangle_colours();
        const int texture_failed = check_argb4444_texture();
        const int subpixel_failed = check_subpixel_interpolation();
        const int shadow_failed = check_modifier_shadows();
        const int depth_failed = check_depth_quantization();
        return itp_failed || scanout_failed || colour_failed || texture_failed ||
               subpixel_failed || shadow_failed || depth_failed;
    }
    int scanout = 0;
    const char *vram_path = NULL;
    const char *dump_pvr = NULL;
    int arg = 4;
    for (; arg < argc; ++arg) {
        if (!strcmp(argv[arg], "--scanout") && !scanout) scanout = 1;
        else if (!strcmp(argv[arg], "--vram") && !vram_path && arg + 1 < argc) vram_path = argv[++arg];
        else if (!strcmp(argv[arg], "--dump-pvr") && !dump_pvr && arg + 1 < argc) dump_pvr = argv[++arg];
        else break;
    }
    if (argc < 4 || arg != argc || (dump_pvr && !scanout)) {
        fprintf(stderr, "usage: %s <ta.bin> <pvr2_state.bin> <out.ppm> [--scanout [--dump-pvr FILE]] [--vram FILE] | --self-test\n", argv[0]);
        return 2;
    }
    unsigned n = 0;
    uint32_t *words = read_words(argv[1], &n);
    if (!words) return 2;

    vf3_pvr2 pvr;
    vf3_pvr2_init(&pvr);
    if (vf3_pvr2_load_state(&pvr, argv[2]) != 0) {
        fprintf(stderr, "cannot load the PVR2 state %s\n", argv[2]);
        free(words);
        vf3_pvr2_free(&pvr);
        return 2;
    }
    if (dump_pvr && (pvr.pack_mode != 1 || (pvr.fb_base & 0x1000000u))) {
        fprintf(stderr, "--dump-pvr requires RGB565 framebuffer writeback\n");
        free(words);
        vf3_pvr2_free(&pvr);
        return 2;
    }
    if (vram_path) {
        FILE *vram = fopen(vram_path, "rb");
        const int valid = vram && fread(pvr.vram, 1, pvr.vram_bytes, vram) == pvr.vram_bytes &&
                          fgetc(vram) == EOF && !ferror(vram);
        if (vram) fclose(vram);
        if (!valid) {
            fprintf(stderr, "cannot read %u bytes of raw VRAM from %s\n", pvr.vram_bytes, vram_path);
            free(words);
            vf3_pvr2_free(&pvr);
            return 2;
        }
    }
    printf("framebuffer %ux%u, stride %u, base %08x, pack %u, clip %u..%u %u..%u\n",
           pvr.fb_width, pvr.fb_height, pvr.fb_stride, pvr.fb_base, pvr.pack_mode,
           pvr.clip_x0, pvr.clip_x1, pvr.clip_y0, pvr.clip_y1);

    vf3_ta_list list;
    const int rc = vf3_ta_decode(words, n, &list);
    if (rc) {
        fprintf(stderr, "the stream did not parse at word %u (block %u)\n",
                list.words, list.blocks);
        vf3_ta_free(&list);
        free(words);
        vf3_pvr2_free(&pvr);
        return 1;
    }
    printf("blocks %u, primitives %u, lists %u, invalid %u, vertices %u\n",
           list.blocks, list.count, list.lists, list.invalid, list.vcount);

    const unsigned pixels = dump_pvr ? vf3_pvr2_render_to_vram(&pvr, &list) :
                                      vf3_pvr2_rasterise(&pvr, &list);
    printf("triangles %u, pixels %u, textured %u\n",
           pvr.stats.triangles, pixels, pvr.stats.textured);
    unsigned width = VF3_PVR2_WIDTH, height = VF3_PVR2_HEIGHT;
    const uint32_t *display = NULL;
    if (dump_pvr) {
        enum { FB_R_SOF1 = 0x50, FB_R_SOF2 = 0x54 };
        static uint32_t frame[VF3_PVR2_PIXELS];
        const uint32_t field_delta = pvr.regs[FB_R_SOF2 / 4] - pvr.regs[FB_R_SOF1 / 4];
        vf3_pvr2_reg_store(&pvr, FB_R_SOF1, pvr.fb_base);
        vf3_pvr2_reg_store(&pvr, FB_R_SOF2, pvr.fb_base + field_delta);
        vf3_pvr2_scanout_argb(&pvr, 0, frame);
        display = frame;
    }
    if (scanout) vf3_pvr2_scanout_size(&pvr, &width, &height);
    int status = 0;
    if (write_ppm(argv[3], &pvr, width, height, display) != 0) {
        status = 2;
    } else if (dump_pvr && vf3_pvr2_save_state(&pvr, dump_pvr) != 0) {
        fprintf(stderr, "cannot save PVR2 state %s\n", dump_pvr);
        status = 2;
    } else {
        printf("wrote %s\n", argv[3]);
    }
    vf3_ta_free(&list);
    free(words);
    vf3_pvr2_free(&pvr);
    return status;
}
