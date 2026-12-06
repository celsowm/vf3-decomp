/* tests/pvr2_render.c - rasterise a captured TA command stream.
 *
 * usage: vf3pvr <ta.bin> <pvr2_state.bin> <out.ppm> [--scanout] [--vram FILE] | --self-test
 *
 * The TA file holds the 32-byte blocks the hardware received (little-endian
 * words); the state file holds the PVR2's register file and its VRAM, as the
 * reference emulator's instrument wrote them.  The tool decodes the stream
 * with our own decoder, rasterises it with our own rasteriser and writes the
 * framebuffer out as a PPM, so a frame can be looked at (and diffed) without
 * running the whole game.
 */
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

static int write_ppm(const char *path, const vf3_pvr2 *pvr, unsigned w, unsigned h)
{
    FILE *f = fopen(path, "wb");
    if (!f) { fprintf(stderr, "cannot write %s\n", path); return -1; }
    fprintf(f, "P6\n%u %u\n255\n", w, h);
    for (unsigned i = 0; i < w * h; ++i) {
        const uint32_t px = vf3_pvr2_pixel(pvr, i % w, i / w);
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

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "--self-test"))
        return check_itp_current();
    int scanout = 0;
    const char *vram_path = NULL;
    int arg = 4;
    for (; arg < argc; ++arg) {
        if (!strcmp(argv[arg], "--scanout") && !scanout) scanout = 1;
        else if (!strcmp(argv[arg], "--vram") && !vram_path && arg + 1 < argc) vram_path = argv[++arg];
        else break;
    }
    if (argc < 4 || arg != argc) {
        fprintf(stderr, "usage: %s <ta.bin> <pvr2_state.bin> <out.ppm> [--scanout] [--vram FILE] | --self-test\n", argv[0]);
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

    const unsigned pixels = vf3_pvr2_rasterise(&pvr, &list);
    printf("triangles %u, pixels %u, textured %u\n",
           pvr.stats.triangles, pixels, pvr.stats.textured);
    unsigned width = VF3_PVR2_WIDTH, height = VF3_PVR2_HEIGHT;
    if (scanout) vf3_pvr2_scanout_size(&pvr, &width, &height);
    if (write_ppm(argv[3], &pvr, width, height) != 0) {
        vf3_ta_free(&list);
        free(words);
        vf3_pvr2_free(&pvr);
        return 2;
    }
    printf("wrote %s\n", argv[3]);
    vf3_ta_free(&list);
    free(words);
    vf3_pvr2_free(&pvr);
    return 0;
}
