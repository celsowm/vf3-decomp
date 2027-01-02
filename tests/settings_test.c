#include "settings.h"

#include <stdio.h>

#define CHECK(x) do { if (!(x)) { printf("settings_test: line %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main(void)
{
    static const unsigned steps[VF3_SET_VALUES] = {4, 4, 4, 13, 13, 2, 3, 2};
    vf3_settings s, back;
    char text[512];
    vf3_settings_reset(&s);
    CHECK(s.value[VF3_SET_MATCH_POINT] == 3 && s.value[VF3_SET_DIFFICULTY] == 1);
    CHECK(vf3_settings_seconds(&s) == 30 && vf3_settings_health(&s, 0) == 201);
    /* Each line comes back to where it was after all its values, both ways. */
    for (unsigned line = 0; line < VF3_SET_VALUES; ++line)
        for (int way = -1; way <= 1; way += 2) {
            const unsigned before = s.value[line];
            unsigned n = 0;
            do vf3_settings_change(&s, line, way); while (++n < 100u && s.value[line] != before);
            CHECK(n == steps[line]);
        }
    vf3_settings_change(&s, VF3_SET_EXIT, 1); /* has no value */
    vf3_settings_change(&s, VF3_SET_ENERGY_2P, -1);
    vf3_settings_change(&s, VF3_SET_TIME_LIMIT, -1);
    CHECK(vf3_settings_health(&s, 1) == 181 && vf3_settings_seconds(&s) == 15);
    CHECK(vf3_settings_write(&s, text, sizeof text) > 0);
    vf3_settings_read(&back, text);
    for (unsigned i = 0; i < VF3_SET_VALUES; ++i) CHECK(back.value[i] == s.value[i]);
    CHECK(vf3_settings_write(&s, text, 10) < 0);
    vf3_settings_read(&back, "difficulty 9\nenergy_1p 170\nmatch_point 5\nnonsense\n");
    CHECK(back.value[VF3_SET_DIFFICULTY] == 1 && back.value[VF3_SET_ENERGY_1P] == 200);
    CHECK(back.value[VF3_SET_MATCH_POINT] == 5);
    puts("settings_test: pass");
    return 0;
}
