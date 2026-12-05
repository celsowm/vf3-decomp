/* Differential test for the display walker's four-row FTRV. */
#include "display_list.h"
#include "aim_math.h"
#include "fight/sh4_fpu.h"
#include <stdio.h>
#include <string.h>

static uint32_t rng = 0x5d207bc3u;
static uint32_t next(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
static uint32_t finite_bits(void)
{
    uint32_t x = next();
    return (x & 0x807fffffu) | ((110u + next() % 34u) << 23);
}

int main(void)
{
    static vf3_native_aim a;
    uint32_t matrix[16], vector[4], expected[4];
    float input[4], actual[4];
    for (unsigned mode = 0; mode < 4; ++mode) {
        a.fpscr = ((mode & 2u) ? 0x40000u : 0u) | (mode & 1u);
        for (unsigned c = 0; c < 20000; ++c) {
            for (int i = 0; i < 16; ++i) { matrix[i] = c < 10000 ? finite_bits() : next(); a.xm[i] = vf3_aim_fbits(matrix[i]); }
            for (int i = 0; i < 4; ++i) { vector[i] = c < 10000 ? finite_bits() : next(); input[i] = vf3_aim_fbits(vector[i]); }
            if (!vf3_fpu_ftrv(matrix, vector, a.fpscr, expected)) return 2;
            vf3_native_display_transform(&a, input, actual);
            for (int i = 0; i < 4; ++i) {
                uint32_t got = vf3_aim_ubits(actual[i]);
                if (got != expected[i]) {
                    fprintf(stderr, "mode %u case %u row %d: %08x != %08x\n", mode, c, i, got, expected[i]);
                    return 1;
                }
            }
        }
    }
    puts("display FTRV: 40000 finite and 40000 full-bit-pattern vectors match (DN off/on)");
    return 0;
}
