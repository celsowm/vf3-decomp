#include "motion_script.h"

/* The guest's `neg; shld` on 0x80000000: bit 31 counted downwards, with what
 * SH-4 does when the argument byte is read signed and is out of range. */
static uint32_t bit_from_top(int n)
{
    const int shift = -n;

    if (shift >= 0) return UINT32_C(0x80000000) << (shift & 31);
    if (!(shift & 31)) return 0;
    return UINT32_C(0x80000000) >> (32 - (shift & 31));
}

/* Set the bit when the argument is zero, clear it otherwise. */
static uint32_t set_if_zero(uint32_t word, uint32_t bit, unsigned argument)
{
    return argument ? word & ~bit : word | bit;
}

/* Bytes of each command, opcode and time included; zero is not ported. */
static const uint8_t command_size[0x20] = {
    [0x01] = 3, [0x02] = 3, [0x04] = 7, [0x05] = 4, [0x06] = 4, [0x07] = 4,
    [0x09] = 4, [0x0C] = 7, [0x11] = 4, [0x0E] = 4, [0x12] = 4, [0x13] = 7, [0x1A] = 3, [0x1B] = 4,
    [0x1C] = 4, [0x1D] = 4, [0x1E] = 4, [0x1F] = 4,
};

vf3_script_result vf3_motion_script_run(vf3_motion_state *m,
                                        const uint8_t *script, size_t length,
                                        uint32_t *flags, size_t *stop)
{
    size_t at = 0;

    for (;;) {
        *stop = at;
        if (at >= length) return VF3_SCRIPT_TRUNCATED;
        const unsigned opcode = script[at];
        if (!opcode) return VF3_SCRIPT_WAITING;
        if (length - at < 3u) return VF3_SCRIPT_TRUNCATED;
        const unsigned due = script[at + 1] | (unsigned)script[at + 2] << 8;
        if (m->frame < due) return VF3_SCRIPT_WAITING;

        const unsigned size = opcode < sizeof command_size ? command_size[opcode] : 0;
        if (!size) return VF3_SCRIPT_UNPORTED;
        if (length - at < size) return VF3_SCRIPT_TRUNCATED;
        const unsigned byte = size > 3 ? script[at + 3] : 0;

        switch (opcode) {
        case 0x01: *flags ^= UINT32_C(0x400); break;
        case 0x02:
            m->word52 = UINT32_C(0x0B000000);
            m->word102 = 0;
            m->word2006 = 0;
            break;
        case 0x05: *flags |= bit_from_top((int8_t)byte); break;
        case 0x06: *flags &= ~bit_from_top((int8_t)byte); break;
        case 0x07: *flags ^= bit_from_top((int8_t)byte); break;
        case 0x0E: *flags = set_if_zero(*flags, 0x10u, byte); break;
        case 0x12:
            m->flags0 = byte == 1 ? m->flags0 | 0x10u : m->flags0 & ~UINT32_C(0x10);
            break;
        case 0x1A: m->speed36 = 0; m->speed44 = 0; break;
        case 0x1B: m->flags4c |= bit_from_top((int8_t)byte); break;
        case 0x1C: m->flags4c &= ~bit_from_top((int)byte); break;
        case 0x1F:
            m->flags4c = set_if_zero(m->flags4c, UINT32_C(0x02000000), byte);
            break;
        /* The rest change nothing the AI reads: 0x04 sound, 0x13 pose blend,
         * 0x09 and 0x11 write +0x2232 (0x09 also globals and sound), 0x0C,
         * 0x1D and 0x1E only advance. */
        default: break;
        }
        at += size;
    }
}
