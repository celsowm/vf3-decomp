/* A small SH-4 interpreter for tests.  It runs one routine of the game's own
 * 1ST_READ.BIN, read from the user's disc files, so that a readable port can be
 * compared with the original code.  Test-only: no product target links it.
 *
 * Memory is the 16 MiB of main RAM and nothing else.  An access outside it, an
 * unknown instruction or too many steps stops the run with an error. */
#ifndef VF3_TEST_SH4_RUNNER_H
#define VF3_TEST_SH4_RUNNER_H

#include <stddef.h>
#include <stdint.h>

#define SH4_RAM_BASE 0x0C000000u
#define SH4_RAM_SIZE 0x01000000u
#define SH4_IMAGE_BASE 0x0C010000u
#define SH4_STACK_TOP 0x0C00F000u

typedef struct sh4_runner sh4_runner;

/* Called before the instruction at a hooked address.  Return nonzero when the
 * hook stood in for the routine: the run goes on at pr. */
typedef int (*sh4_hook)(sh4_runner *cpu, void *user);

/* Called when a watched routine starts and again when it returns. */
typedef void (*sh4_watch)(sh4_runner *cpu, void *user);

enum { SH4_MAX_HOOKS = 256, SH4_MAX_CALLS = 64, SH4_FILTER = 4096 };

struct sh4_runner {
    uint8_t *ram;
    uint32_t r[16];
    uint32_t fr[2][16]; /* fr[0] is the current bank */
    uint32_t pc, pr, gbr, mach, macl, fpul, fpscr;
    uint32_t t, s, q, m;
    const char *error;
    uint32_t error_pc, error_address;
    uint64_t steps;
    struct { uint32_t address; sh4_hook run; sh4_watch before, after; void *user; } hooks[SH4_MAX_HOOKS];
    unsigned hook_count;
    uint8_t hook_filter[SH4_FILTER]; /* nonzero where some hook may sit */
    struct { uint32_t back, stack; unsigned hook; } calls[SH4_MAX_CALLS]; /* watched, still running */
    unsigned call_depth;
    /* Optional: called on every store, before it is made. */
    void (*on_write)(sh4_runner *cpu, uint32_t address, uint32_t value, unsigned size, void *user);
    void *write_user;
};

/* ram is SH4_RAM_SIZE bytes owned by the caller. */
void sh4_init(sh4_runner *cpu, uint8_t *ram);
/* Returns 1 when the file was read. */
int sh4_load_image(sh4_runner *cpu, const char *path);
void sh4_add_hook(sh4_runner *cpu, uint32_t address, sh4_hook run, void *user);
/* before sees the arguments in r4..r7, after the results in r0 or fr0.
 * Either may be NULL. */
void sh4_add_watch(sh4_runner *cpu, uint32_t address, sh4_watch before, sh4_watch after, void *user);

/* Calls a routine with up to four arguments; returns 0 when it came back. */
int sh4_call(sh4_runner *cpu, uint32_t address, const uint32_t *args, unsigned count,
             uint64_t budget);

uint32_t sh4_read(sh4_runner *cpu, uint32_t address, unsigned size);
void sh4_write(sh4_runner *cpu, uint32_t address, uint32_t value, unsigned size);
uint8_t *sh4_at(sh4_runner *cpu, uint32_t address);

#endif
