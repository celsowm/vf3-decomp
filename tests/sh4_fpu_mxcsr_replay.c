/* The MXCSR path of src/fight/sh4_fpu.c against the <fenv.h> path it
 * replaced, on random and special operands, in every supported FPSCR mode and
 * under several host MXCSR states.  The reference is the same source built
 * with VF3_FPU_PORTABLE, included here under other names; the code under test
 * is the one in the library.  Run without arguments. */
#define vf3_fpu_supported portable_supported
#define vf3_fpu_fsca portable_fsca
#define vf3_fpu_fsrra portable_fsrra
#define vf3_fpu_fipr portable_fipr
#define vf3_fpu_ftrv portable_ftrv
#define vf3_fpu_binary portable_binary
#define vf3_fpu_sqrt portable_sqrt
#define vf3_fpu_float portable_float
#define vf3_fpu_ftrc portable_ftrc
#define vf3_fpu_mac portable_mac
#define VF3_FPU_PORTABLE 1
#include "../src/fight/sh4_fpu.c"
#undef vf3_fpu_supported
#undef vf3_fpu_fsca
#undef vf3_fpu_fsrra
#undef vf3_fpu_fipr
#undef vf3_fpu_ftrv
#undef vf3_fpu_binary
#undef vf3_fpu_sqrt
#undef vf3_fpu_float
#undef vf3_fpu_ftrc
#undef vf3_fpu_mac
#undef VF3_FPU_PORTABLE
#undef VF3_SH4_FPU_H
#include "fight/sh4_fpu.h"

#include <stdio.h>

static uint64_t seed = 0x9E3779B97F4A7C15ull;
static uint32_t rnd(void) {
    seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17;
    return (uint32_t)(seed >> 16);
}

static const uint32_t special[] = {
    0x00000000u, 0x80000000u, 0x3f800000u, 0xbf800000u, 0x7f800000u,
    0xff800000u, 0x7fc00000u, 0xffc00000u, 0x7f800001u, 0xff800002u,
    0x7fc00111u, 0x00000001u, 0x80000001u, 0x007fffffu, 0x00800000u,
    0x7f7fffffu, 0xff7fffffu, 0x34000000u, 0x33800000u, 0x1f800000u
};

static uint32_t operand(void) {
    uint32_t pick = rnd();
    switch (pick & 7u) {
    case 0: return special[(pick >> 3) % (sizeof special / sizeof special[0])];
    case 1: return rnd() & 0x807fffffu;                  /* denormal */
    case 2: return 0x3f800000u + (rnd() & 0xffu) - 128u; /* near one */
    case 3: return (rnd() & 0x81ffffffu) | 0x3e000000u;  /* small range */
    case 4: return (rnd() & 0x80ffffffu) | 0x20000000u;  /* underflows */
    default: return rnd();
    }
}

static unsigned long total, bad;
static void check(const char *what, uint32_t fpscr, unsigned host,
                  uint32_t want, uint32_t got) {
    ++total;
    if (want != got && bad++ < 12)
        fprintf(stderr, "%s fpscr %06x host %04x: %08x != %08x\n",
                what, fpscr, host, got, want);
}

int main(void) {
    static const uint32_t modes[] = {0x0u, 0x1u, 0x40000u, 0x40001u, 0x240001u};
    /* default, the guest's own mode, round up, flush and denormals-are-zero */
    static const unsigned hosts[] = {0x1f80u, 0xff80u, 0x5f80u, 0x9fc0u};
    unsigned restored_bad = 0;
    /* NaN results are fixed by the source, so they are checked by value:
     * {a, b, c, result} for a*b+c, then FIPR with both operands NaN in one
     * element (element 1 keeps the second). */
    static const uint32_t mac_cases[][4] = {
        {0x7fbfffffu, 0xffc00001u, 0xff800000u, 0x7fffffffu},
        {0x7fc00111u, 0x7fc00222u, 0x7fc00333u, 0x7fc00111u},
        {0x3f800000u, 0x7fc00222u, 0x7fc00333u, 0x7fc00222u},
        {0x3f800000u, 0x3f800000u, 0x7f800001u, 0x7fc00001u},
        {0x7f800000u, 0x00000000u, 0x7fc00333u, 0x7fc00333u},
        {0x7f800000u, 0x00000000u, 0x3f800000u, 0xffc00000u},
        {0x7f800000u, 0x3f800000u, 0xff800000u, 0xffc00000u},
    };
    for (unsigned h = 0; h < sizeof hosts / sizeof hosts[0]; ++h) {
        for (unsigned m = 0; m < sizeof modes / sizeof modes[0]; ++m) {
            const uint32_t fpscr = modes[m];
            _mm_setcsr(hosts[h]);
            for (unsigned i = 0; i < sizeof mac_cases / sizeof mac_cases[0]; ++i)
                check("mac NaN", fpscr, hosts[h], mac_cases[i][3],
                      vf3_fpu_mac(mac_cases[i][0], mac_cases[i][1], mac_cases[i][2], fpscr));
            for (unsigned k = 0; k < 4u; ++k) {
                uint32_t u[4] = {0}, v[4] = {0}, got = 0;
                u[k] = 0x7fc00111u;
                v[k] = 0x7fc00222u;
                vf3_fpu_fipr(u, v, fpscr, &got);
                check("fipr NaN", fpscr, hosts[h],
                      k == 1 ? 0x7fc00222u : 0x7fc00111u, got);
            }
            for (unsigned i = 0; i < 8000u; ++i) {
                uint32_t a = operand(), b = operand(), c = operand(), r = 0, w = 0;
                const char ops[] = "+-*/";
                _mm_setcsr(hosts[h]);
                for (unsigned k = 0; k < 4u; ++k)
                    check("binary", fpscr, hosts[h],
                          portable_binary(a, b, fpscr, ops[k]),
                          vf3_fpu_binary(a, b, fpscr, ops[k]));
                check("sqrt", fpscr, hosts[h], portable_sqrt(a, fpscr),
                      vf3_fpu_sqrt(a, fpscr));
                check("float", fpscr, hosts[h], portable_float(a, fpscr),
                      vf3_fpu_float(a, fpscr));
                check("mac", fpscr, hosts[h], portable_mac(a, b, c, fpscr),
                      vf3_fpu_mac(a, b, c, fpscr));
                {
                    int x = portable_fsrra(a, fpscr, &w);
                    int y = vf3_fpu_fsrra(a, fpscr, &r);
                    check("fsrra ok", fpscr, hosts[h], (uint32_t)x, (uint32_t)y);
                    check("fsrra", fpscr, hosts[h], w, r);
                }
                {
                    uint32_t v[4], u[4], matrix[16], out[4], ref[4];
                    for (unsigned k = 0; k < 4u; ++k) {
                        v[k] = operand(); u[k] = operand();
                    }
                    for (unsigned k = 0; k < 16u; ++k) matrix[k] = operand();
                    r = w = 0;
                    portable_fipr(v, u, fpscr, &w);
                    vf3_fpu_fipr(v, u, fpscr, &r);
                    check("fipr", fpscr, hosts[h], w, r);
                    portable_ftrv(matrix, v, fpscr, ref);
                    vf3_fpu_ftrv(matrix, v, fpscr, out);
                    for (unsigned k = 0; k < 4u; ++k)
                        check("ftrv", fpscr, hosts[h], ref[k], out[k]);
                }
                /* sticky exception flags aside, the host mode comes back */
                if ((_mm_getcsr() & ~0x3fu) != (hosts[h] & ~0x3fu))
                    ++restored_bad;
            }
        }
    }
    _mm_setcsr(0x1f80u);
    printf("sh4_fpu mxcsr: %lu/%lu results match, %u host mode restores wrong "
           "(fma %s) - %s\n",
           total - bad, total, restored_bad,
           __builtin_cpu_supports("fma") ? "instruction" : "library",
           bad || restored_bad ? "FAIL" : "PASS");
    return bad || restored_bad ? 1 : 0;
}
