#include "motion_install.h"

static uint16_t half(const uint8_t *p)
{
    return (uint16_t)(p[0] | p[1] << 8);
}

static uint32_t word(const uint8_t *p)
{
    return half(p) | (uint32_t)half(p + 2) << 16;
}

/* Command sizes, opcode byte included (table 0x0C10F658; 0x16 is not in it and
 * is two bytes by its use in the scripts). */
static const uint8_t command_size[23] = {
    0, 3, 7, 22, 15, 8, 9, 3, 0, 12, 6, 11, 4, 3, 15, 3, 2, 7, 5, 3, 11, 13, 2
};

size_t vf3_motion_install(vf3_motion_state *m, const uint8_t *record,
                          size_t length_bytes, unsigned motion,
                          uint16_t frames, uint32_t global_b868)
{
    if (length_bytes < 13u) return 0;

    m->phase = 0;
    m->next_motion = 0;
    m->flags1a38 = 0;
    m->length = frames;
    m->end_active = frames;
    m->end_recovery = frames;

    m->transition = word(record);
    uint32_t flags = m->transition & UINT32_C(0xFFFFFBFF);
    if (flags & UINT32_C(0x1000)) flags &= UINT32_C(0xFFFDFFFF);
    uint32_t flags4c = word(record + 8);
    if ((global_b868 & UINT32_C(0x000C0000)) &&
        (motion == 0x40u || motion == 0x780u))
        flags4c |= UINT32_C(0x8000);
    m->flags72 = flags;
    m->flags4c = flags4c;

    size_t at = 12;
    for (;;) {
        if (at >= length_bytes) return 0;
        const unsigned opcode = record[at];
        if (opcode == 0) return at;
        if (opcode == 8) return at + 1;
        const unsigned size = opcode < sizeof command_size ? command_size[opcode] : 0;
        if (!size || length_bytes - at < size) return 0;
        const uint8_t *args = record + at + 1;

        switch (opcode) {
        case 0x01: m->next_motion = half(args); break;
        case 0x02:
            m->end_startup = half(args);
            m->end_active = half(args + 2);
            m->end_recovery = half(args + 4);
            m->phase = 1;
            m->flags72 |= UINT32_C(0x40000000);
            break;
        case 0x03: m->late_frame = half(args + 11); break;
        case 0x04: m->attack_class = args[1]; break;
        case 0x0B: /* 0x8C0ADD3E */
            m->flags1a38 = word(args);
            if (m->flags0 & UINT32_C(0x02000000))
                m->flags1a38 ^= UINT32_C(0x80000000);
            m->timer1a40 = (int16_t)half(args + 8);
            break;
        default: break;
        }
        at += size;
    }
}
