/* Numbers of the parts of the fight that do most of its arithmetic.
 *
 * On a processor with floating point a num is a float and every operation here
 * is the one the console does, rounding included.  The Saturn has none
 * (VF3_SOFT_FLOAT): there a num is 16.16 fixed point, which is some 15 times as
 * quick and off by less than a tenth of a millimetre.  The fight's memory holds
 * floats on both; rn() and wn() come between. */
#ifndef VF3_NATIVE_FIGHT_NUMBER_H
#define VF3_NATIVE_FIGHT_NUMBER_H

#include "fighter_core.h"

#ifdef VF3_SOFT_FLOAT

typedef int32_t num;
#define N(value) ((num)((value) * 65536.0f))

num vf3_number(uint32_t bits);                  /* from a float's bits */
uint32_t vf3_bits(num value);                   /* and back to them */
num vf3_scaled(int32_t a, int32_t b, int32_t by); /* a * b / by in 64 bits */
num vf3_root(num square);
num vf3_length(num x, num y, num z);

static inline num rn(const vf3_retail *g, uint32_t a) { return vf3_number(u32(g, a)); }
static inline void wn(vf3_retail *g, uint32_t a, num v) { w32(g, a, vf3_bits(v)); }
/* Numbers of memory that nobody else reads stay as they are. */
static inline num own(const vf3_retail *g, uint32_t a) { return (num)u32(g, a); }
static inline void put(vf3_retail *g, uint32_t a, num v) { w32(g, a, (uint32_t)v); }
static inline num middle(int64_t v) { return (num)((uint32_t)(v >> 32) << 16 | (uint32_t)v >> 16); }
static inline num times(num a, num b) { return middle((int64_t)a * b); }
static inline num muladd(num a, num b, num c) { return middle((int64_t)a * b) + c; }
static inline num nsum2(num a, num b, num c, num d) { return middle((int64_t)a * b + (int64_t)c * d); }
static inline num nsum3(num a, num b, num c, num d, num e, num f, num g)
{
    return middle((int64_t)a * b + (int64_t)c * d + (int64_t)e * f) + g;
}
static inline num ratio(num a, num b) { return vf3_scaled(a, 65536, b); }
static inline num nroot(num square) { return square > 0 ? vf3_root(square) : 0; }
static inline num length2(num x, num y) { return vf3_length(x, y, 0); }
static inline void nsine_cosine(uint32_t angle, num *sine, num *cosine)
{
    union { float f; uint32_t u; } s, c;
    sine_cosine(angle, &s.f, &c.f);
    *sine = vf3_number(s.u);
    *cosine = vf3_number(c.u);
}
int32_t nheading(vf3_retail *g, num x, num z);
#define STAYS(by) ((by) == 0) /* adding nothing can be left out */

#else

#include <math.h>

typedef float num;
#define N(value) (value)
#define rn f32
#define wn wf
#define own f32
#define put wf
#define muladd fmaf
#define nsum2 sum2
#define nsum3 sum3
#define nsine_cosine sine_cosine
#define nheading heading
#define STAYS(by) 0
static inline num times(num a, num b) { return a * b; }
static inline num ratio(num a, num b) { return a / b; }
static inline num nroot(num square) { return 0x1.ad7f28p-24f > square ? 0.0f : sqrtf(square); }
static inline num length2(num x, num y) { return nroot(fmaf(x, x, y * y)); }

#endif
#endif
