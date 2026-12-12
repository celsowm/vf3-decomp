/* tests/ta_decode.c - decode a captured Tile Accelerator command stream.
 *
 * usage: vf3ta <file.bin> [limit [texture-byte-address]] | --self-test
 *
 * The file holds the TA words the port captured (one 32-bit word each, little
 * endian).  The tool decodes them with our own TA decoder and prints what the
 * stream holds: the primitives, their lists, their textures and the range the
 * vertices cover.  It is the check that the capture is a well formed display
 * list before the rasteriser is written against it.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "render/ta.h"

static int check_modifier_volume(void)
{
    static const uint32_t stream[] = {
        /* The lower object-control bits resemble a 64-byte polygon header. */
        0x8100006cu, 0x20000000u, 0xdeadbeefu, 0, 0, 0, 0, 0,
        0xe0000000u, 0x3f800000u, 0x40000000u, 0x40400000u,
                     0x40800000u, 0x40a00000u, 0x40c00000u, 0x40e00000u,
        0x41000000u, 0x41100000u, 0x7f800000u, 0x7f800000u, 0, 0, 0, 0,
        0xf0000000u, 0x41200000u, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0,
        0x80000000u, 0, 0, 0, 0, 0, 0, 0,
        0xf0000000u, 0x41300000u, 0, 0, 0, 0, 0xffabcdefu, 0,
        0, 0, 0, 0, 0, 0, 0, 0,
    };
    vf3_ta_list list;
    const int result = vf3_ta_decode(stream, sizeof stream / sizeof *stream, &list);
    const int valid = result == 0 && list.count == 2 && list.vcount == 7 && list.invalid == 0 &&
                      list.prims[0].is_modvol && list.prims[0].param.param_words == 8 &&
                      list.prims[0].param.tsp == 0 && list.prims[0].count == 6 &&
                      list.verts[2].x == 7 && list.verts[2].y == 8 && list.verts[2].z == 9 &&
                      list.verts[3].x == 10 && list.prims[1].vstart == 6 &&
                      list.prims[1].count == 1 && list.verts[6].x == 11 &&
                      list.verts[6].colour == 0xffabcdefu;
    vf3_ta_free(&list);
    fprintf(valid ? stdout : stderr, "TA modifier-volume parameter and triangle layout: %s\n",
            valid ? "ok" : "failed");
    return !valid;
}

static int check_float_colour(void)
{
    static const uint32_t stream[] = {
        0x80000010u, 0, 0, 0, 0, 0, 0, 0,
        /* xyz, then A = 0.5, R = 0.25, G = -1, B = 2. */
        0xf0000000u, 0, 0, 0x3f800000u, 0x3f000000u, 0x3e800000u, 0xbf800000u, 0x40000000u,
        0x8000001cu, 0, 0, 0, 0, 0, 0, 0,
        0xf0000000u, 0, 0, 0x3f800000u, 0, 0, 0, 0,
        /* The first word of each pair of halves is an alpha component. */
        0x3e800000u, 0x3f000000u, 0x3f800000u, 0,
        0x3f800000u, 0, 0x3e800000u, 0x3f000000u,
        0x8000001du, 0, 0, 0, 0, 0, 0, 0,
        0xf0000000u, 0, 0, 0x3f800000u, 0x3e803f00u, 0, 0, 0,
        0x3e800000u, 0x3f000000u, 0x3f800000u, 0,
        0x3f800000u, 0, 0x3e800000u, 0x3f000000u,
        0, 0, 0, 0, 0, 0, 0, 0,
    };
    vf3_ta_list list;
    const int result = vf3_ta_decode(stream, sizeof stream / sizeof *stream, &list);
    const int valid = result == 0 && list.vcount == 3 && list.invalid == 0 &&
                      list.verts[0].colour == 0x7f3f00ffu &&
                      list.verts[1].colour == 0x3f7fff00u && list.verts[1].offset_colour == 0xff003f7fu &&
                      list.verts[2].colour == 0x3f7fff00u && list.verts[2].offset_colour == 0xff003f7fu &&
                      list.verts[2].u == 0.25f && list.verts[2].v == 0.5f;
    vf3_ta_free(&list);
    fprintf(valid ? stdout : stderr, "TA float vertex colour and alpha: %s\n", valid ? "ok" : "failed");
    return !valid;
}

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "--self-test")) {
        const int modvol_failed = check_modifier_volume();
        return check_float_colour() || modvol_failed;
    }
    if (argc < 2) {
        fprintf(stderr, "usage: %s <ta.bin> [limit [texture-byte-address]] | --self-test\n", argv[0]);
        return 2;
    }
    FILE *f = fopen(argv[1], "rb");
    if (!f) { fprintf(stderr, "cannot open %s\n", argv[1]); return 2; }
    fseek(f, 0, SEEK_END);
    long bytes = ftell(f);
    fseek(f, 0, SEEK_SET);
    const unsigned n = (unsigned)(bytes / 4);
    uint32_t *words = malloc((size_t)n * 4);
    if (!words || fread(words, 4, n, f) != n) {
        fprintf(stderr, "cannot read %s\n", argv[1]);
        return 2;
    }
    fclose(f);

    vf3_ta_list list;
    const int rc = vf3_ta_decode(words, n, &list);
    printf("words %u, blocks %u, primitives %u, consumed %u words (%s)\n",
           n, list.blocks, list.count, list.words, rc ? "PARSE ERROR" : "ok");
    if (rc) {
        printf("the stream did not parse at word %u (block %u)\n", list.words, list.blocks);
        vf3_ta_free(&list);
        return 1;
    }

    unsigned polys = 0, sprites = 0, textured = 0;
    float minx = 1e30f, maxx = -1e30f, miny = 1e30f, maxy = -1e30f;
    unsigned lists[8] = {0};
    for (unsigned i = 0; i < list.count; ++i) {
        const vf3_ta_prim *p = &list.prims[i];
        if (p->is_sprite) sprites++; else polys++;
        if (vf3_ta_texture(p->param.pcw)) textured++;
        if (p->list_type < 8) lists[p->list_type]++;
        for (unsigned v = 0; v < p->count; ++v) {
            const vf3_ta_vertex *q = &list.verts[p->vstart + v];
            if (q->x < minx) minx = q->x;
            if (q->x > maxx) maxx = q->x;
            if (q->y < miny) miny = q->y;
            if (q->y > maxy) maxy = q->y;
        }
    }
    printf("polygons %u, sprites %u, textured %u\n", polys, sprites, textured);
    printf("lists: opaque %u, opaque+modvol %u, translucent %u, translucent+modvol %u, punch %u\n",
           lists[0], lists[1], lists[2], lists[3], lists[4]);
    printf("vertex range: x %g .. %g, y %g .. %g\n", minx, maxx, miny, maxy);

    const unsigned limit = argc > 2 ? (unsigned)strtoul(argv[2], 0, 0) : 12u;
    const unsigned texture_address = argc > 3 ? (unsigned)strtoul(argv[3], 0, 0) : 0u;

    /* the distinct textures the frame uses */
    {
        printf("\ndistinct textures:\n");
        for (unsigned i = 0; i < list.count; ++i) {
            const vf3_ta_prim *p = &list.prims[i];
            if (!vf3_ta_texture(p->param.pcw)) continue;
            int seen = 0;
            for (unsigned j = 0; j < i; ++j) {
                const vf3_ta_prim *q = &list.prims[j];
                if (q->param.tsp == p->param.tsp && q->param.tcw == p->param.tcw) {
                    seen = 1;
                    break;
                }
            }
            if (seen) continue;
            const uint32_t tsp = p->param.tsp;
            const uint32_t tcw = p->param.tcw;
            printf("  tsp %08x tcw %08x: %ux%u, addr 0x%05x -> 0x%06x, fmt %u, vq %u, "
                   "filter %u, flip %u%u, clamp %u%u, shad %u\n",
                   tsp, tcw, 8u << ((tsp >> 3) & 7u), 8u << (tsp & 7u),
                   tcw & 0x1FFFFFu, (tcw & 0x1FFFFFu) << 3, (tcw >> 27) & 7u,
                   (tcw >> 30) & 1u, (tsp >> 13) & 3u, (tsp >> 18) & 1u, (tsp >> 17) & 1u,
                   (tsp >> 16) & 1u, (tsp >> 15) & 1u, (tsp >> 6) & 3u);
        }
    }

    for (unsigned i = 0, printed = 0; i < list.count && printed < limit; ++i) {
        const vf3_ta_prim *p = &list.prims[i];
        if (argc > 3 && (!vf3_ta_texture(p->param.pcw) ||
                         ((p->param.tcw & 0x1fffffu) << 3) != texture_address))
            continue;
        ++printed;
        printf("prim %u: %s list %u vtype %u verts %u pcw %08x isp %08x tsp %08x tcw %08x\n",
               i, p->is_sprite ? "sprite" : "polygon", p->list_type, p->param.vertex_type,
               p->count, p->param.pcw, p->param.isp_tsp, p->param.tsp, p->param.tcw);
        for (unsigned v = 0; v < p->count; ++v) {
            const vf3_ta_vertex *q = &list.verts[p->vstart + v];
            printf("   v%u: x %g y %g z %g u %g v %g col %08x\n",
                   v, q->x, q->y, q->z, q->u, q->v, q->colour);
        }
    }
    vf3_ta_free(&list);
    free(words);
    return 0;
}
