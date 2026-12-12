#ifndef VF3_NATIVE_MOTION_AIM_H
#define VF3_NATIVE_MOTION_AIM_H

#include <stdint.h>

/* Native port of the aim-frame builders the pose orchestration (0x8C09EAF2)
 * calls: 0x8C09E060 (aim_frame, three matrices into the block at actor+0x200
 * and +0x300) and 0x8C09E6B2 (aim_frame_b, the blocks at actor+0x480/+0x540).
 *
 * The guest builders run on XMTRX (the current transform), the FR bank and a
 * 0x40-byte matrix stack whose control block lives at 0x0C19D2E4.  The native
 * port keeps the same shape: `vf3_native_aim` carries a flat matrix RAM (every
 * guest address the builder touches resolves through `ram_base`), XMTRX, a
 * local matrix stack, the FR bank and the register file, so the arithmetic
 * (fsca/fsrra/ftrv/fmac) is reproduced with sinf/cosf/sqrtf and a float
 * multiply-add.
 *
 * See docs/re/motion_aim.md. */

typedef struct vf3_native_aim {
    float *ram;              /* flat matrix RAM, 4-byte words, little-endian */
    uint32_t ram_base;       /* the guest address of ram[0] */
    uint32_t ram_bytes;      /* the size of the ram buffer (0 = unbounded) */
    uint32_t f;              /* the builder's frame address (sp0 - 340) */
    float xm[16];            /* XMTRX, column-major */
    float stk[16][16];       /* the matrix stack */
    int sp;
    float fr[16];            /* the FR bank */
    float xf[16];            /* the XF (shadow) bank - FRCHG swaps fr <-> xf */
    uint32_t r[16];          /* r0..r15 */
    uint32_t pr, sr, fpscr;
    uint32_t fpul;           /* the FPUL register (guest r53) */
    uint32_t gbr;            /* the GBR register (guest r59 / VBR sibling) */
    uint32_t bank[8];        /* the banked r0..r7 (the bank switch) */
    uint32_t macl;           /* saved MACL value for integer multiply helpers */
    const uint32_t *recorded_facing; /* final heading/pitch for opening pose replay */
    /* guest->native call dispatcher: the render walkers call functions through
     * tables (GBR[+12], the writer table); the native port routes each target
     * through this hook, which maps the guest address to a native function. */
    int (*call)(struct vf3_native_aim *a, uint32_t target, uint32_t ret);
    /* device-write sink for out-of-window stores (the store queue 0xE0000000) */
    void (*device_write)(void *ctx, uint32_t addr, unsigned size, uint32_t value);
    void *device_ctx;
    /* Optional guest bus PREF hook, used when a caller owns the store queues. */
    void (*pref)(void *ctx, uint32_t addr);
    /* device-read sink for out-of-window reads (the QACR 0xFF000038/3C) */
    uint32_t (*device_read)(void *ctx, uint32_t addr, unsigned size);
    /* store queues (SH-4 0xE0000000..0xE3FFFFFF).  A 32-bit store fills SQ0/SQ1
     * (address bit 5) and PREF bursts the 32 bytes to (QACRn.AREA<<26)|(addr &
     * 0x03FFFFE0), exactly as the reference model in src/fight/matrix_family.c
     * does.  Off by default (sq_model 0): the stores then only reach the device
     * sink and PREF does nothing, as the older ports expect.  The state persists
     * across calls, like the reference's static queues, so a test that reuses one
     * struct keeps both sides in step.  ta_flush receives the polygon-stream
     * bursts (area 4, below 8 MB) and may be NULL. */
    uint32_t sq_buf[2][8];
    uint32_t sq_qacr[2];
    int sq_model;
    uint32_t ta_flush_dest;
    void (*ta_flush)(void *ctx, const uint32_t *words, unsigned n);
    void *ta_ctx;
} vf3_native_aim;

/* Run 0x8C09E060.  `record_a` is r4 (the kind record), `block_b` r5 (the
 * output block), `object` r6, `object7` r7, `fr4` the FR4 input.  The
 * caller's eight stack words (sp0+0..+28) must be in the flat RAM at
 * `f + 340` .. `f + 368`.  Returns 0 on success, -1 on a rejected argument,
 * -2 on a non-finite intermediate. */
int vf3_native_aim_frame(vf3_native_aim *aim, const float *record_a,
                         float *block_b, const float *object,
                         const float *object7, float fr4);

/* Run 0x8C09E6B2.  The registers differ from the first builder: `owner` is
 * r4 (a pointer parked in the frame at +20), `record_a` r5 (the record),
 * `object` r6 (only its address is used - it is the matrix-store target),
 * `object7` r7 (the object whose words 0..3 feed the two translates and the
 * clearance), `fr4` the FR4 input.  The caller's six stack words
 * (sp0+0..+20) must be in the flat RAM at `f + 348` .. `f + 372`. */
int vf3_native_aim_frame_b(vf3_native_aim *aim, const float *record_a,
                           const float *owner, const float *object,
                           const float *object7, float fr4);

#endif
