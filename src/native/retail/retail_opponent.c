#include "retail_opponent.h"

#include "cpu_ai_guest.h"
#include "fighter_core.h"

enum {
    PROGRAM = 0x0C010000, PROGRAM_SIZE = 0x1F0000,
    FREE = 0x0C24F000,      /* stands for the task's own block, kept in brain */
    RANK = 0x0C29BCEF,
    CONTROL_HUMAN = 0x0A,
    FRESH = 0x0C29BB74, DRILL = 0x0C29BB75, DRILL_LEVEL = 0x0C29BB78, DRILL_ATTACK = 0x0C29BB7A,
    DRILL_FREQUENCY = 0x0C29BB7C, FOUND_LEVEL = 0x0C29BB80,
    /* of the game's event word, as in a Normal Mode fight */
    EVENTS = 0x00040008
};

static uint8_t *at(void *context, uint32_t address) { return ram_at(context, address); }

static void look(vf3_retail_opponent *cpu, vf3_retail *g, vf3_cpu_fighter *self, vf3_cpu_fighter *foe)
{
    const uint32_t controls = VF3_CPU_GUEST_CONTROLS;
    const vf3_cpu_guest_bases bases = {
        .brain = FREE, .self = vf3_retail_fighter(cpu->side), .opponent = vf3_retail_fighter(!cpu->side),
        .control0 = u32(g, controls), .control1 = u32(g, controls + 4u)
    };
    vf3_cpu_brain unused;
    vf3_cpu_guest_transfer(at, g, 0, &bases, &unused, self, foe, &cpu->env);
    cpu->env.system_flags |= EVENTS;
    cpu->env.rom = (vf3_cpu_ai_rom){ ram_at(g, PROGRAM), PROGRAM_SIZE, 0 };
    cpu->env.side = (uint8_t)cpu->side;
}

void vf3_retail_opponent_start(vf3_retail_opponent *cpu, vf3_retail_fight *fight, unsigned side,
                               uint8_t setting, int8_t rank)
{
    vf3_retail *g = vf3_retail_fight_memory(fight);
    vf3_cpu_fighter self, foe;
    *cpu = (vf3_retail_opponent){ .side = side };
    for (uint32_t i = 0; i < 2u; ++i)
        w32(g, u32(g, VF3_CPU_GUEST_CONTROLS + 4u * i), i == side ? 0u : CONTROL_HUMAN);
    w8(g, VF3_CPU_GUEST_SETTING, setting);
    w8(g, RANK, (uint8_t)rank);
    look(cpu, g, &self, &foe);
    vf3_cpu_init(&cpu->brain, &cpu->env);
    w8(g, FOUND_LEVEL, (uint8_t)cpu->env.adaptive_level);
    w8(g, FRESH, 0);
}

void vf3_retail_opponent_drill(vf3_retail_fight *fight, const vf3_retail_drill *drill)
{
    enum { FINDS_LEVEL = 10 };
    vf3_retail *g = vf3_retail_fight_memory(fight);
    w8(g, DRILL_LEVEL, drill->level);
    w8(g, DRILL, drill->level == 0 ? 1u : drill->level == FINDS_LEVEL ? 2u : 0u);
    w8(g, DRILL_ATTACK, drill->attack);
    w8(g, DRILL_FREQUENCY, drill->frequency);
    if (drill->fresh) w8(g, FRESH, 1);
}

uint8_t vf3_retail_opponent_pad(vf3_retail_opponent *cpu, vf3_retail_fight *fight)
{
    vf3_retail *g = vf3_retail_fight_memory(fight);
    vf3_cpu_fighter self, foe;
    look(cpu, g, &self, &foe);
    vf3_cpu_step(&cpu->brain, &self, &foe, &cpu->env);
    w32(g, VF3_CPU_GUEST_SEED, cpu->env.seed);
    if (cpu->env.level_raised) {
        w8(g, FOUND_LEVEL, (uint8_t)cpu->env.adaptive_level);
        vf3_cpu_load_odds(&cpu->brain, &cpu->env);
    }
    return self.pad;
}
