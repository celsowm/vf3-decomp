/* Shared plumbing of the matrix family: the guest's register-bank
 * macros and the small stack/FPU helpers the memory model and the
 * dispatch chain both use.  The two halves are matrix_family.c (the
 * chain) and matrix_family_memory.c (the memory view). */
#ifndef VF3_FIGHT_MATRIX_FAMILY_INTERNAL_H
#define VF3_FIGHT_MATRIX_FAMILY_INTERNAL_H

#include "fight/matrix_family.h"
#include "fight/sh4_matrix.h"
#include "fight/sh4_fpu.h"
#include "fight/fpu_tz.h"
#include "render/ta_stream.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#define rd vf3_matrix_read
#define wr vf3_matrix_write
#define load vf3_matrix_load
#define store vf3_matrix_store
#define mov vf3_matrix_move
#define swap_banks vf3_matrix_swap
#define R(n) s->v[n]
#define FR(n) s->v[21+(n)]
#define XF(n) s->v[37+(n)]
#define FPSCR s->v[18]
#define FPUL s->v[53]

static inline void t(vf3_matrix_state*s,int v) { R(17)=(R(17)&~1u)|(v!=0); }
static inline unsigned width(vf3_matrix_state*s) { return (FPSCR&0x100000u)?8:4; }
static inline uint32_t *bank(vf3_matrix_state*s,unsigned n) {
    if(width(s)==4) return &FR(n);
    return (n&1)?&XF(n&~1u):&FR(n&~1u);
}
static inline int transform(vf3_matrix_state*s,unsigned base) {
    return vf3_fpu_ftrv(&XF(0),&FR(base),FPSCR,&FR(base));
}
static inline void push(vf3_matrix_state*s,const vf3_ram_map*ram,uint32_t value) { R(15)-=4; wr(ram,R(15),value,4); }
static inline uint32_t pop(vf3_matrix_state*s,const vf3_ram_map*ram) { uint32_t a=rd(ram,R(15),4); R(15)+=4; return a; }

#endif
