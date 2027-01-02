#include "settings.h"

#include <stdio.h>
#include <string.h>

static const struct {
    const char *name;
    uint16_t first, last, step, standard;
} lines[VF3_SET_VALUES] = {
    [VF3_SET_MATCH_POINT] = {"match_point", 2, 5, 1, 3},
    [VF3_SET_DIFFICULTY] = {"difficulty", 0, 3, 1, 1},
    [VF3_SET_TIME_LIMIT] = {"time_limit", 0, 3, 1, 1},
    [VF3_SET_ENERGY_1P] = {"energy_1p", 160, 400, 20, 200},
    [VF3_SET_ENERGY_2P] = {"energy_2p", 160, 400, 20, 200},
    [VF3_SET_STAGE_SELECT] = {"stage_select", 0, 1, 1, 0},
    [VF3_SET_RECOVERY] = {"energy_recovery", 0, 2, 1, 0},
    [VF3_SET_RANKING] = {"ranking_mode", 0, 1, 1, 0}
};

void vf3_settings_reset(vf3_settings *settings)
{
    for (unsigned i = 0; i < VF3_SET_VALUES; ++i) settings->value[i] = lines[i].standard;
}

void vf3_settings_change(vf3_settings *settings, unsigned line, int direction)
{
    if (line >= VF3_SET_VALUES || !direction) return;
    const int first = lines[line].first, last = lines[line].last;
    int value = settings->value[line] + (direction < 0 ? -lines[line].step : lines[line].step);
    if (value < first) value = last;
    else if (value > last) value = first;
    settings->value[line] = (uint16_t)value;
}

unsigned vf3_settings_seconds(const vf3_settings *settings)
{
    static const uint16_t seconds[] = {15, 30, 60, 1000}; /* 0x8C10BDBC */
    return seconds[settings->value[VF3_SET_TIME_LIMIT] & 3u];
}

int vf3_settings_health(const vf3_settings *settings, unsigned side)
{
    return settings->value[side ? VF3_SET_ENERGY_2P : VF3_SET_ENERGY_1P] + 1; /* 0x8C0980C0 */
}

int vf3_settings_write(const vf3_settings *settings, char *text, size_t size)
{
    size_t at = 0;
    for (unsigned i = 0; i < VF3_SET_VALUES; ++i) {
        const int n = snprintf(text + at, size - at, "%s %u\n", lines[i].name, settings->value[i]);
        if (n < 0 || (size_t)n >= size - at) return -1;
        at += (size_t)n;
    }
    return (int)at;
}

void vf3_settings_read(vf3_settings *settings, const char *text)
{
    vf3_settings_reset(settings);
    while (text && *text) {
        char name[32];
        unsigned value;
        if (sscanf(text, "%31s %u", name, &value) == 2)
            for (unsigned i = 0; i < VF3_SET_VALUES; ++i)
                if (!strcmp(name, lines[i].name) && value >= lines[i].first && value <= lines[i].last
                    && (value - lines[i].first) % lines[i].step == 0u)
                    settings->value[i] = (uint16_t)value;
        text = strchr(text, '\n');
        if (text) ++text;
    }
}
