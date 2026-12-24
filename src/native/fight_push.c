#include "fight_push.h"

#include <string.h>

/* Past the participation table at 0x0C110994, the last one read. */
#define IMAGE_BYTES 0x101000u

static float inside(float value, float low, float high)
{
    return value < low ? low : value > high ? high : value;
}

int vf3_fight_push_step(vf3_fight_push *push, const void *image, size_t image_size,
                        vf3_native_fight *fight,
                        const float points[2][VF3_BODY_POINTS][3],
                        const float center[2][3],
                        const vf3_motion_state *const state[2])
{
    vf3_native_fighter *fighters[2] = { &fight->player, &fight->cpu };
    vf3_push_fighter sides[2];

    if (!image || image_size < IMAGE_BYTES) return -1;
    for (unsigned i = 0; i < 2; ++i) {
        vf3_body *body = &push->body[i];
        const vf3_motion_state *m = state[i];
        memcpy(body->before, push->primed ? (const void *)body->now
                                          : (const void *)points[i], sizeof body->before);
        memcpy(body->now, points[i], sizeof body->now);
        vf3_body_shape(body, image, fighters[i]->fighter_kind, m->flags0, m->flags4c,
                       m->transition, 0);
        /* +56 and +0x2277 are not kept by the port; both read zero in the
         * captured fights. */
        sides[i] = (vf3_push_fighter){
            .state = m->flags0, .flags72 = m->flags72, .flags76 = m->flags4c,
            .profile = m->transition,
            .body_x = center[i][0], .body_z = center[i][2],
        };
    }
    push->primed = 1;

    /* A recorded throw or a knockdown places the fighters itself. */
    for (unsigned i = 0; i < 2; ++i)
        if (fighters[i]->throw_path || fighters[i]->action == VF3_NATIVE_LAUNCHED)
            return 0;

    vf3_body_overlap(&push->body[0], &push->body[1], &push->contact);
    vf3_body_push(&sides[0], &sides[1], &push->contact, 0.0f, 0.0f);

    for (unsigned i = 0; i < 2; ++i) {
        vf3_native_fighter *f = fighters[i];
        const float x = sides[i].push[0], z = sides[i].push[2];
        if (x == 0.0f && z == 0.0f) continue;
        f->x = inside(f->x + x / VF3_NATIVE_RING_SCENE_WIDTH,
                      VF3_NATIVE_RING_LEFT, VF3_NATIVE_RING_RIGHT);
        f->depth = inside(f->depth - z / VF3_NATIVE_RING_SCENE_DEPTH,
                          VF3_NATIVE_RING_REAR, VF3_NATIVE_RING_FRONT);
        /* 0x8C0748D4 moves the body points along with the fighter. */
        for (unsigned p = 0; p < VF3_BODY_POINTS; ++p) {
            push->body[i].now[p][0] += x;
            push->body[i].now[p][2] += z;
        }
    }
    return 0;
}
