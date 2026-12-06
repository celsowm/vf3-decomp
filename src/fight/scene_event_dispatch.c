/* Retail scene event registry dispatch at 0x0c0c61a8.
 *
 * The first argument is an event type.  The routine validates its handler
 * slot, walks the retail 8-byte registration records until the empty record,
 * and dispatches the first record with the requested type.  The list and the
 * handler table stay in guest RAM: their contents are owned by the scene
 * system and vary with the active scene.
 */
#include "fight/matrix_family.h"

#define R(n) s->v[(n)]
#define READ(a,n) vf3_matrix_read(ram,(a),(n))
#define WRITE(a,v,n) vf3_matrix_write(ram,(a),(v),(n))

static void scene_event_condition(vf3_matrix_state *s, int yes)
{
    R(17) = (R(17) & ~1u) | (yes != 0);
}

static void scene_event_push(vf3_matrix_state *s, const vf3_ram_map *ram,
                             uint32_t value)
{
    R(15) -= 4;
    WRITE(R(15), value, 4);
}

static uint32_t scene_event_pop(vf3_matrix_state *s, const vf3_ram_map *ram)
{
    uint32_t value = READ(R(15), 4);
    R(15) += 4;
    return value;
}

static int scene_event_call(vf3_matrix_state *s, const vf3_ram_map *ram,
                            uint32_t target, uint32_t return_pc)
{
    R(16) = return_pc;
    return vf3_matrix_family(target, s, ram);
}

int vf3_scene_event_dispatch_c(vf3_matrix_state *s, const vf3_ram_map *ram)
{
    const uint32_t selector_bound = 0x0c0c6256u;
    const uint32_t selector_table_literal = 0x0c0c625cu;
    const uint32_t current_record_literal = 0x0c0c6260u;
    const uint32_t event_records_literal = 0x0c0c6268u;
    const uint32_t event_capacity_literal = 0x0c0c6258u;
    const uint32_t audio_context_literal = 0x0c0c6264u;
    const uint32_t audio_context_bias_literal = 0x0c0c626cu;

    scene_event_push(s, ram, R(14));
    scene_event_condition(s, (int32_t)R(4) >= 0);
    scene_event_push(s, ram, R(13));
    scene_event_push(s, ram, R(12));
    scene_event_push(s, ram, R(11));
    scene_event_push(s, ram, R(10));
    scene_event_push(s, ram, R(9));
    scene_event_push(s, ram, R(8));
    scene_event_push(s, ram, R(16));
    R(15) -= 4;

    if (!(R(17) & 1u)) goto done;

    R(2) = (uint32_t)(int32_t)(int16_t)READ(selector_bound, 2);
    scene_event_condition(s, (int32_t)R(4) >= (int32_t)R(2));
    if (R(17) & 1u) goto done;

    R(3) = READ(selector_table_literal, 4);
    R(1) = R(4) << 2;
    R(1) += R(3);
    WRITE(R(15), R(1), 4);
    R(2) = READ(R(1), 4);
    scene_event_condition(s, (int32_t)R(2) >= 0);
    if (!(R(17) & 1u)) goto done;

    R(10) = READ(audio_context_literal, 4);
    R(12) = 0;
    R(11) = READ(event_records_literal, 4);
    R(13) = READ(audio_context_bias_literal, 4);
    R(9) = READ(current_record_literal, 4);
    R(8) = (uint32_t)(int32_t)(int16_t)READ(event_capacity_literal, 2);

    for (;;) {
        /* The retail table uses two words per record: handler data, then type.
         * Its zero type is the terminator. */
        R(14) = R(12) << 2;
        scene_event_condition(s, (R(14) & 0x80000000u) != 0);
        R(14) <<= 1;
        R(14) += R(11);
        R(3) = READ(R(14) + 4u, 4);
        scene_event_condition(s, R(3) == 0);
        if (R(17) & 1u) goto done;

        R(2) = READ(R(14) + 4u, 4);
        scene_event_condition(s, R(4) == R(2));
        if (!(R(17) & 1u)) {
            ++R(12);
            continue;
        }

        R(3) = READ(R(9), 4);
        R(1) = READ(R(14), 4);
        scene_event_condition(s, R(3) == R(1));
        if (R(17) & 1u) {
            /* The current registration is already selected; submit its
             * handler-table command and leave the list untouched. */
            R(3) = READ(0x0c0c6284u, 4);
            R(4) = READ(READ(R(15), 4), 4);
            if (!scene_event_call(s, ram, R(3), 0x0c0c623au)) return 0;
            goto done;
        }

        R(5) = READ(R(10), 4) + R(13);
        R(3) = READ(0x0c0c6270u, 4);
        R(4) = READ(R(14), 4);
        if (!scene_event_call(s, ram, R(3), 0x0c0c6206u)) return 0;

        R(4) = READ(0x0c0c6274u, 4);
        R(5) = 0;
        if (!scene_event_call(s, ram, 0x0c0c5c94u, 0x0c0c620cu)) return 0;

        R(3) = READ(0x0c0c6278u, 4);
        R(4) = 3;
        if (!scene_event_call(s, ram, R(3), 0x0c0c6212u)) return 0;

        R(2) = READ(0x0c0c627cu, 4);
        R(5) = 3;
        R(4) = READ(R(10), 4) + R(13);
        if (!scene_event_call(s, ram, R(2), 0x0c0c621cu)) return 0;

        scene_event_condition(s, R(0) == 0);
        if (!(R(17) & 1u)) {
            R(2) = READ(0x0c0c6280u, 4);
            R(5) = R(8);
            R(4) = 1;
            if (!scene_event_call(s, ram, R(2), 0x0c0c6228u)) return 0;
        }

        R(12) <<= 2;
        scene_event_condition(s, (R(12) & 0x80000000u) != 0);
        R(12) <<= 1;
        R(12) += R(11);
        R(3) = READ(R(12), 4);
        WRITE(R(9), R(3), 4);

        /* All successful registrations submit the selected table command. */
        R(3) = READ(0x0c0c6284u, 4);
        R(4) = READ(READ(R(15), 4), 4);
        if (!scene_event_call(s, ram, R(3), 0x0c0c623au)) return 0;
        goto done;
    }

done:
    R(15) += 4;
    R(16) = scene_event_pop(s, ram);
    R(8) = scene_event_pop(s, ram);
    R(9) = scene_event_pop(s, ram);
    R(10) = scene_event_pop(s, ram);
    R(11) = scene_event_pop(s, ram);
    R(12) = scene_event_pop(s, ram);
    R(13) = scene_event_pop(s, ram);
    R(14) = scene_event_pop(s, ram);
    s->pc = R(16);
    return ram->oob == 0;
}

#undef R
#undef READ
#undef WRITE
