#include "motion_phase.h"

void vf3_motion_phase(vf3_motion_state *m, uint32_t *flags)
{
    uint32_t f = *flags;
    unsigned phase = m->phase;

    if (phase == 0) return;
    if (phase == 1) {
        if (m->frame < m->end_startup) goto done;
        ++phase;
        f &= UINT32_C(0xBFFFFFFF);
    }
    if (phase == 2) {
        if (m->frame < m->end_active) goto done;
        f &= ~((f & UINT32_C(0x2000)) ? UINT32_C(0x00800008) : UINT32_C(0x00808008));
        f |= UINT32_C(0x20000000);
        m->flags4c &= UINT32_C(0xDFB7FFFF);
        if (m->word1bd0) m->word52 = m->word1bd0;
        ++phase;
    }
    if ((f & UINT32_C(0x00080000)) && (f & UINT32_C(0x08000000)) &&
        m->late_frame && m->frame >= (uint32_t)(int32_t)(int16_t)m->late_frame)
        f &= UINT32_C(0x7FFFFFFF);
    if (m->frame >= m->end_recovery) {
        m->flags4c &= UINT32_C(0xFFFBFFFF);
        f &= UINT32_C(0x7FF7FFFF);
        if (m->word1bd4) m->word52 = m->word1bd4;
        ++phase;
    }
done:
    m->phase = (uint8_t)phase;
    *flags = f;
}

int vf3_motion_script_end(vf3_motion_state *m, uint32_t flags,
                          uint32_t global_b864, uint32_t global_b868)
{
    int turn_root = 0;

    if (flags & UINT32_C(0x800)) {
        flags &= ~UINT32_C(0x800);
        if (!((global_b868 | global_b864) & UINT32_C(0x000C0000)))
            m->angle = (uint16_t)(m->angle + 0x8000u);
    }
    if (m->transition & UINT32_C(0x01000000)) flags |= UINT32_C(0x04000000);
    if (flags & UINT32_C(0x01000000)) {
        flags &= UINT32_C(0xFEFFFFFF);
        turn_root = 1;
    }
    if (m->flags0 & UINT32_C(0x00080000)) {
        m->flags0 &= UINT32_C(0xFFF7FFFF);
        flags |= UINT32_C(0x80000000);
    }
    m->flags72 = flags;
    return turn_root;
}
