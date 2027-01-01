/* Sound requests the fight makes. */
#include "fighter_core.h"

/* 0x0C0C9EFE keeps up to four requests of a frame for the camera and replay. */
void note_sound(vf3_retail *g, uint32_t request)
{
    enum { COUNT = 0x0C29B881, LIST = 0x0C29B894 };
    const uint32_t count = u8(g, COUNT);
    if (count >= 4u) return;
    for (uint32_t i = 0; i <= count; ++i)
        if (u32(g, LIST + 4u * i) == request) return;
    w32(g, LIST + 4u * count, request);
    w8(g, COUNT, count + 1u);
}

void play_sound(vf3_retail *g, uint32_t request)
{
    if (u8(g, G_MODE + 8u) == 3u && u8(g, 0x0C11E507u)) return; /* muted demo */
    if (g->sound) g->sound(g->user, request);
}

/* kind 0: a step; 1: a fall.  Heavy fighters add a thud of their own. */
void fall_sound(vf3_retail *g, uint32_t f, unsigned kind)
{
    const uint32_t list = u32(g, 0x0C113374u + 4u * kind), who = u8(g, f + F_CHARACTER);
    uint32_t pick = 0, extra = 0;
    if (who == 9u) {
        extra = u32(g, list + 8u);
        pick = 9u;
    } else if (kind == 0u) {
        if (who == 6u || who == 10u || who == 8u || who == 11u) extra = 0x70u;
        else if (who == 12u || who == 7u || who == 5u) extra = 0x71u;
        const float x = f32(g, f + 0x530u), z = f32(g, f + 0x538u);
        if (stage(g) == 9u && x <= 0x1.0cccccp+2f && x >= -0x1.0cccccp+2f
            && z <= 0x1.b99998p+2f && z >= -0x1.b99998p+2f)
            pick = 1u;
    }
    if (extra) {
        note_sound(g, extra);
        play_sound(g, extra);
    }
    const uint32_t request = u32(g, list + 4u * pick);
    note_sound(g, request);
    play_sound(g, request);
}
