/* cpu_ai_guest.c - see cpu_ai_guest.h. */
#include "cpu_ai_guest.h"

#include <string.h>

#define STAGE 0x0C29BB7Au
#define COURSE 0x0C29BB7Cu
#define RANK 0x0C29BCEFu
#define PHASE 0x0C29B864u

/* A field of one, two or four bytes, or a block the host does not look into. */
#ifdef VF3_PAGED_RAM
#define PLACE(size, address) (size == 1u ? (address) ^ 3u : size == 2u ? (address) ^ 2u : (address))
#else
#define PLACE(size, address) (address)
#endif
#define FIELD(field, address) \
    do { \
        uint8_t *const place = at(context, PLACE(sizeof(field), address)); \
        if (write) memcpy(place, &(field), sizeof(field)); \
        else memcpy(&(field), place, sizeof(field)); \
    } while (0)

/* The fields both fighters are read for. */
static void transfer_fighter(vf3_cpu_guest_at *at, void *context, int write,
                             uint32_t base, vf3_cpu_fighter *f)
{
    FIELD(f->flags0, base + 0u);
    FIELD(f->angle30, base + 30u);
    FIELD(f->state3b, base + 0x3Bu);
    FIELD(f->motion, base + 60u);
    FIELD(f->frame62, base + 62u);
    FIELD(f->flags72, base + 72u);
    FIELD(f->flags4c, base + 0x4Cu);
    FIELD(f->flags80, base + 80u);
    FIELD(f->value5c, base + 0x5Cu);
    FIELD(f->character, base + 97u);
    FIELD(f->timer100, base + 100u);
    FIELD(f->timer102, base + 102u);
    FIELD(f->angle106, base + 106u);
    FIELD(f->angle1394, base + 0x1394u);
    FIELD(f->value140c, base + 0x140Cu);
    FIELD(f->value1410, base + 0x1410u);
    FIELD(f->flags1a04, base + 0x1A04u);
    FIELD(f->length1a0c, base + 0x1A0Cu);
    FIELD(f->attack_class, base + 0x1A21u);
    FIELD(f->flags1a7c, base + 0x1A7Cu);
    FIELD(f->pad, base + 0x1B80u);
    FIELD(f->word1b98, base + 0x1B98u);
    FIELD(f->value1bce, base + 0x1BCEu);
    FIELD(f->value224a, base + 0x224Au);
    FIELD(f->flag2277, base + 0x2277u);
}

static void transfer_brain(vf3_cpu_guest_at *at, void *context, int write,
                           uint32_t base, vf3_cpu_brain *b)
{
    FIELD(b->flags16, base + 16u);
    FIELD(b->hold, base + 20u);
    FIELD(b->countdown, base + 22u);
    FIELD(b->wait, base + 24u);
    FIELD(b->still, base + 28u);
    FIELD(b->timer30, base + 30u);
    FIELD(b->idle, base + 32u);
    FIELD(b->roll, base + 34u);
    FIELD(b->ready, base + 36u);
    FIELD(b->counter, base + 38u);
    FIELD(b->move, base + 40u);
    FIELD(b->index, base + 44u);
    FIELD(b->buttons, base + 45u);
    FIELD(b->odds, base + 46u);
    FIELD(b->behaviour, base + 64u);
    FIELD(b->dispatched, base + 65u);
    FIELD(b->behaviour_bit, base + 68u);
    FIELD(b->phase, base + 72u);
    FIELD(b->queued_move, base + 74u);
    FIELD(b->pick, base + 76u);
    FIELD(b->variant, base + 78u);
    FIELD(b->level, base + 79u);
    FIELD(b->combo_score, base + 80u);
    FIELD(b->last_value, base + 84u);
    FIELD(b->foe_frames, base + 88u);
    FIELD(b->foe_run, base + 100u);
    FIELD(b->foe_runs, base + 104u);
    FIELD(b->own_frames, base + 108u);
    FIELD(b->own_run, base + 120u);
    FIELD(b->own_runs, base + 124u);
    FIELD(b->raise_bonus, base + 128u);
    FIELD(b->side, base + 0x84u);
    FIELD(b->burst, base + 0x85u);
    FIELD(b->long_burst, base + 0x86u);
}

void vf3_cpu_guest_transfer(vf3_cpu_guest_at *at, void *context, int write,
                            const vf3_cpu_guest_bases *bases,
                            vf3_cpu_brain *brain, vf3_cpu_fighter *self,
                            vf3_cpu_fighter *opponent, vf3_cpu_env *env)
{
    transfer_brain(at, context, write, bases->brain, brain);
    FIELD(env->phase_flags, PHASE);
    FIELD(env->phase_flags4, PHASE + 4u);
    FIELD(env->value_now, PHASE + 0x304u);
    FIELD(env->value_best, PHASE + 0x30Cu);
    FIELD(env->new_session, PHASE + 0x310u);
    FIELD(env->mode, PHASE + 0x311u);
    FIELD(env->level_raised, PHASE + 0x312u);
    FIELD(env->ladder_rank, PHASE + 0x314u);
    FIELD(env->adaptive_level, PHASE + 0x31Cu);
    FIELD(env->system_flags, 0x0C29BCCCu);
    FIELD(env->stop_flags, 0x0C29BCC0u);
    FIELD(env->control[0], bases->control0);
    FIELD(env->control[1], bases->control1);
    FIELD(env->setting, VF3_CPU_GUEST_SETTING);
    transfer_fighter(at, context, write, bases->self, self);
    transfer_fighter(at, context, write, bases->opponent, opponent);
    FIELD(env->seed, VF3_CPU_GUEST_SEED);
    FIELD(env->rank, RANK);
    FIELD(env->stage, STAGE);
    FIELD(env->course, COURSE);
}
