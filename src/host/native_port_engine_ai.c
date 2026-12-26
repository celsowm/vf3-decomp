/* native_port_engine_ai.c - see native_port_engine_ai.h. */
#include "native_port_engine_ai.h"

#include <string.h>

#include "native/cpu_ai_guest.h"

#define IMAGE_SIZE 0x120000u /* 1ST_READ.BIN */
#define BRAIN_BYTES 0x88u
#define ACTOR_BYTES 0x23A8u

static unsigned steps, behaviours;
static unsigned reload_sides; /* bit n: side n takes its odds again */

void vf3_port_engine_ai_reload(void) { reload_sides = 3u; }

unsigned vf3_port_engine_ai_steps(void) { return steps; }
unsigned vf3_port_engine_ai_behaviours(void) { return behaviours; }

/* The engine maps the whole of main RAM in one window. */
static uint8_t *host(const vf3_ram_map *ram, uint32_t address)
{
    return ram->wins[0].data + ((address & 0x1FFFFFFFu) - ram->wins[0].base);
}

static int inside(const vf3_ram_map *ram, uint32_t address, uint32_t bytes)
{
    const uint32_t at = (address & 0x1FFFFFFFu) - ram->wins[0].base;
    return at < ram->wins[0].len && bytes <= ram->wins[0].len - at;
}

static uint8_t *guest_at(void *context, uint32_t address)
{
    return host(context, address);
}

static uint32_t word(const vf3_ram_map *ram, uint32_t address)
{
    uint32_t value;
    memcpy(&value, host(ram, address), sizeof value);
    return value;
}

int vf3_port_engine_ai_hook(uint32_t entry, vf3_matrix_state *s,
                            const vf3_ram_map *ram, int *handled)
{
    const int step = entry == VF3_CPU_GUEST_STEP0 || entry == VF3_CPU_GUEST_STEP1;
    const int init = entry == VF3_CPU_GUEST_INIT0 || entry == VF3_CPU_GUEST_INIT1;

    if (!step && !init)
        return 0;
    const unsigned side = entry == VF3_CPU_GUEST_STEP1 || entry == VF3_CPU_GUEST_INIT1;
    const vf3_cpu_guest_bases bases = {
        s->v[4],
        word(ram, VF3_CPU_GUEST_FIGHTERS + 4u * side),
        word(ram, VF3_CPU_GUEST_FIGHTERS + 4u * (side ^ 1u)),
        word(ram, VF3_CPU_GUEST_CONTROLS),
        word(ram, VF3_CPU_GUEST_CONTROLS + 4u),
    };
    /* Anything unexpected leaves the call to the translation, untouched. */
    if (!inside(ram, bases.brain, BRAIN_BYTES) || !inside(ram, bases.self, ACTOR_BYTES) ||
        !inside(ram, bases.opponent, ACTOR_BYTES) || !inside(ram, bases.control0, 4u) ||
        !inside(ram, bases.control1, 4u))
        return 0;

    vf3_cpu_brain brain;
    vf3_cpu_fighter self, opponent;
    vf3_cpu_env env = { .rom = { host(ram, VF3_CPU_GUEST_IMAGE), IMAGE_SIZE, 0 } };

    env.side = (uint8_t)side;
    vf3_cpu_guest_transfer(guest_at, (void *)ram, 0, &bases, &brain, &self, &opponent, &env);
    if (step) {
        if (reload_sides & (1u << side)) {
            vf3_cpu_load_odds(&brain, &env);
            reload_sides &= ~(1u << side);
        }
        vf3_cpu_step(&brain, &self, &opponent, &env);
    } else
        vf3_cpu_init(&brain, &env);
    if (env.rom.errors)
        return 0;
    vf3_cpu_guest_transfer(guest_at, (void *)ram, 1, &bases, &brain, &self, &opponent, &env);
    if (init) { /* the setup also names the task's step */
        const uint32_t next = side ? VF3_CPU_GUEST_STEP1 : VF3_CPU_GUEST_STEP0;
        memcpy(host(ram, bases.brain + 12u), &next, sizeof next);
    } else {
        ++steps;
        behaviours |= 1u << (brain.dispatched & 31u);
    }
    *handled = 1;
    if (env.sound) { /* the game's own sound code, returning to our caller */
        s->v[4] = env.sound;
        return vf3_matrix_family(VF3_CPU_GUEST_SOUND, s, ram);
    }
    s->pc = s->v[16];
    return 1;
}
