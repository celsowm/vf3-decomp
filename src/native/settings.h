/* The values of the game's OPTIONS screen (0x8C09BC1C, 0x8C09BAD0; the
 * defaults are 0x8C08E5C4) and how its lines change. */
#ifndef VF3_NATIVE_SETTINGS_H
#define VF3_NATIVE_SETTINGS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The lines, in the order of the screen. */
enum {
    VF3_SET_MATCH_POINT, VF3_SET_DIFFICULTY, VF3_SET_TIME_LIMIT, VF3_SET_ENERGY_1P,
    VF3_SET_ENERGY_2P, VF3_SET_STAGE_SELECT, VF3_SET_RECOVERY, VF3_SET_RANKING,
    VF3_SET_VALUES, /* the lines up to here hold a value */
    VF3_SET_KEY_ASSIGN = VF3_SET_VALUES, VF3_SET_SOUND_TEST, VF3_SET_DEFAULT, VF3_SET_EXIT,
    VF3_SET_LINES
};

enum { VF3_TIME_UNLIMITED = 3 }; /* the time limit without a clock */

/* Match point 2 to 5; difficulty 0 (easy) to 3; time limit 0 to 3; energy 160
 * to 400; stage select 0 by the challenger, 1 off; recovery 0 variable, 1
 * full, 2 none; ranking 0 on, 1 off. */
typedef struct {
    uint16_t value[VF3_SET_VALUES];
} vf3_settings;

void vf3_settings_reset(vf3_settings *settings);
/* One step left (-1) or right (1), wrapping round as the game does. */
void vf3_settings_change(vf3_settings *settings, unsigned line, int direction);
unsigned vf3_settings_seconds(const vf3_settings *settings);
/* What a fighter starts a round with: one more than the option says. */
int vf3_settings_health(const vf3_settings *settings, unsigned side);

/* Text of one "name value" line each.  Reading leaves what is missing or out
 * of range at its default. */
int vf3_settings_write(const vf3_settings *settings, char *text, size_t size);
void vf3_settings_read(vf3_settings *settings, const char *text);

#endif
