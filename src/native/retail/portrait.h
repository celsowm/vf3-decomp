/* The turning heads of the selection screen: where each is, its light, its
 * blinks and its hair.  0x0C0C437C and what it calls. */
#ifndef VF3_NATIVE_PORTRAIT_H
#define VF3_NATIVE_PORTRAIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { VF3_PORTRAIT_PIECES = 64 };

typedef struct {
    uint8_t slot;     /* in MKAO_xxx.POL */
    float matrix[16]; /* before the eye, which looks along -z with y up */
} vf3_portrait_piece;

typedef struct {
    float matrix[16]; /* the head, as above */
    float light[3];   /* toward it, as above */
    uint8_t face;     /* slot of the face as it is now */
    uint8_t rest;     /* slot of the head's other part */
    unsigned count;
    vf3_portrait_piece pieces[VF3_PORTRAIT_PIECES];
} vf3_portrait_view;

typedef struct vf3_portraits vf3_portraits; /* one on each side of the screen */

vf3_portraits *vf3_portraits_create(const void *program, size_t size); /* 1ST_READ.BIN */
void vf3_portraits_destroy(vf3_portraits *portraits);
/* Another fighter came under the cursor. */
void vf3_portraits_show(vf3_portraits *portraits, unsigned side, unsigned costume);
/* Whether the fighter is taken, which changes the face. */
void vf3_portraits_take(vf3_portraits *portraits, unsigned side, bool taken);
/* One 1/60 second. */
void vf3_portraits_step(vf3_portraits *portraits);
void vf3_portraits_view(vf3_portraits *portraits, unsigned side, vf3_portrait_view *view);

#endif
