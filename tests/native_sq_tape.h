/* Store-queue output capture shared by the native strip differential tests. */
#ifndef VF3_TEST_NATIVE_SQ_TAPE_H
#define VF3_TEST_NATIVE_SQ_TAPE_H
#include <stdint.h>
#include <string.h>

extern void vf3_sq_reset(void);
extern int vf3_sq_model;
extern void (*vf3_ta_flush_hook)(const uint32_t *, unsigned);

typedef struct { uint32_t words[1024]; unsigned count, overflow; } native_sq_tape;
static native_sq_tape *sq_guest_tape;
static void sq_append(native_sq_tape *t, const uint32_t *words, unsigned n)
{
    if (n > 1024u - t->count) { t->overflow = 1; return; }
    memcpy(t->words + t->count, words, n * sizeof *words);
    t->count += n;
}
static void sq_guest_flush(const uint32_t *words, unsigned n) { sq_append(sq_guest_tape, words, n); }
static void sq_native_flush(void *ctx, const uint32_t *words, unsigned n) { sq_append(ctx, words, n); }
static void sq_ignore_write(void *ctx, uint32_t addr, unsigned size, uint32_t value)
{ (void)ctx; (void)addr; (void)size; (void)value; }
static void sq_guest_start(vf3_ram_map *map, native_sq_tape *t)
{
    memset(t, 0, sizeof *t); sq_guest_tape = t;
    map->device_write = sq_ignore_write;
    vf3_sq_reset(); vf3_sq_model = 1; vf3_ta_flush_hook = sq_guest_flush;
    vf3_matrix_write(map, 0xff000038u, 0x10u, 4);
    vf3_matrix_write(map, 0xff00003cu, 0x10u, 4);
}
static void sq_guest_stop(void) { vf3_ta_flush_hook = NULL; vf3_sq_model = 0; sq_guest_tape = NULL; }
static void sq_native_start(vf3_native_aim *a, native_sq_tape *t)
{
    memset(t, 0, sizeof *t); a->sq_model = 1; a->sq_qacr[0] = a->sq_qacr[1] = 0x10u;
    a->ta_ctx = t; a->ta_flush = sq_native_flush; a->pref = NULL;
}
static int sq_equal(const native_sq_tape *a, const native_sq_tape *b)
{
    return !a->overflow && !b->overflow && a->count == b->count && a->count &&
        !memcmp(a->words, b->words, a->count * sizeof a->words[0]);
}
#endif
