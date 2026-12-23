#include "motion_advance.h"

void vf3_motion_advance(vf3_motion_state *m)
{
    m->flags0 &= UINT32_C(0x7FEFDFFF);
    if (!(m->flags0 & UINT32_C(0x01000000))) return;

    ++m->updates;
    const uint32_t position = ((uint32_t)m->frame << 16 | m->fraction) +
                              ((uint32_t)m->rate << 8);
    m->frame = (uint16_t)(position >> 16);
    m->fraction = (uint16_t)position;

    if (m->frame < m->length) return;
    if (m->frame == m->length) {
        if (!m->fraction) return;
        m->fraction = 0;
    }
    m->flags0 |= UINT32_C(0x80000000);
    if (!m->next_motion) m->flags0 |= UINT32_C(0x2000);
}

vf3_motion_action vf3_motion_next(vf3_motion_state *m, unsigned slot,
                                  uint32_t choice, uint16_t opponent_motion,
                                  uint16_t *motion)
{
    /* table 0x0C102D6C */
    static const uint16_t picks[8] = { 383, 381, 375, 376, 378, 379, 380, 375 };

    if (m->frame <= m->length) return VF3_MOTION_PLAY;
    if (m->next_motion == 0x7FFFu) {
        m->frame = 1;
        m->fraction = 0;
        return VF3_MOTION_REPEAT;
    }
    *motion = m->next_motion == 0x7FFEu
        ? picks[(choice + slot + opponent_motion) & 7u]
        : m->next_motion;
    return *motion ? VF3_MOTION_CHANGE : VF3_MOTION_HOLD;
}

int vf3_motion_begin(vf3_motion_state *m, uint16_t motion)
{
    if (!m->rate_locked) m->rate = 0x100;
    m->frame = 1;
    m->fraction = 0;
    if (!motion) {
        m->flags72 &= UINT32_C(0x16028100);
        m->motion = 0;
        return 0;
    }

    m->flags0 = (m->flags0 | UINT32_C(0x00100000)) & ~UINT32_C(0x10);
    /* The outgoing motion's flags decide what carries over. */
    uint32_t old = m->flags72;
    if (motion & 0x4000u) old &= UINT32_C(0xF9FFFBFF);
    if (old & 1u) m->flags0 |= 4u;
    if (motion & 0x2000u) old &= UINT32_C(0xFBFFFBFF);
    if (old & UINT32_C(0x02000000)) m->angle = (uint16_t)(m->angle + m->turn);
    if (old & UINT32_C(0x400)) m->flags0 ^= UINT32_C(0x02000000);
    if (motion & 0x8000u) m->flags0 ^= UINT32_C(0x02000000);
    m->motion = motion & 0x1FFFu;
    return (old & UINT32_C(0x04000000)) != 0;
}

void vf3_motion_begun(vf3_motion_state *m, uint16_t motion, int moved)
{
    uint32_t flags = m->flags72;

    if (motion & 0x8000u) flags ^= UINT32_C(0x400);
    if (moved) flags |= UINT32_C(0x01000000);
    if (flags & UINT32_C(0x100)) {
        m->angle = m->face;
        m->word1b98 = 0;
    }
    if (flags & UINT32_C(0x00025000)) {
        m->word1bd0 = 0;
        m->word1bd4 = 0;
    }
    m->flags72 = flags;
}
