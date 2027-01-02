#include "records.h"

#include <stdio.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { printf("records_test: line %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main(void)
{
    static char text[VF3_RECORD_TEXT], again[VF3_RECORD_TEXT];
    static vf3_records r, back;
    uint8_t order[VF3_RECORD_FIGHTERS];
    const uint8_t akira_wolf[2] = {0, 7}, lion_wolf[2] = {10, 7}, akiras[2] = {0, 0};
    CHECK(vf3_records_use(&r, 0) == 0 && vf3_records_rate(0, 0) == 0);
    vf3_records_ranking(&r, order);
    for (unsigned i = 0; i < VF3_RECORD_FIGHTERS; ++i) CHECK(order[i] == i);

    vf3_records_match(&r, akira_wolf, 0, VF3_RECORD_KNOCKOUT);
    vf3_records_match(&r, akira_wolf, 0, VF3_RECORD_RING_OUT);
    vf3_records_match(&r, lion_wolf, 0, VF3_RECORD_JUDGE); /* the same side, another fighter */
    vf3_records_match(&r, akira_wolf, 0, VF3_RECORD_KNOCKOUT);
    vf3_records_match(&r, akira_wolf, 1, VF3_RECORD_KNOCKOUT);
    CHECK(r.fighter[0].fights == 4 && r.fighter[0].wins == 3 && r.fighter[0].straight == 3);
    CHECK(r.fighter[0].ended[VF3_RECORD_KNOCKOUT] == 2 && r.fighter[0].ended[VF3_RECORD_RING_OUT] == 1);
    CHECK(r.fighter[10].wins == 1 && r.fighter[10].ended[VF3_RECORD_JUDGE] == 1);
    CHECK(r.streak[0] == 0 && r.streak[7] == 1 && r.fighter[7].straight == 1);
    CHECK(r.fights[0][7] == 4 && r.fights[7][0] == 4 && r.wins[0][7] == 3 && r.wins[7][0] == 1);
    CHECK(vf3_records_rate(r.wins[0][7], r.fights[0][7]) == 75);
    CHECK(vf3_records_use(&r, 7) == 50);
    /* Lion never lost; Wolf has one win of five; the others follow as they stand. */
    vf3_records_ranking(&r, order);
    CHECK(order[0] == 10 && order[1] == 0 && order[2] == 7 && order[3] == 1 && order[12] == 12);
    vf3_records_match(&r, akiras, 1, VF3_RECORD_KNOCKOUT);
    CHECK(r.fighter[0].fights == 6 && r.fights[0][0] == 2 && r.wins[0][0] == 1);

    vf3_records_combination(&r, 7, 4, 120);
    vf3_records_combination(&r, 7, 2, 130);
    vf3_records_combination(&r, 99, 2, 130);
    CHECK(r.fighter[7].hits == 4 && r.fighter[7].damage == 130);

    /* The fullest book fits its page and comes back the same; numbers stop at 999. */
    for (unsigned i = 0; i < VF3_RECORD_FIGHTERS; ++i)
        for (unsigned j = 0; j < VF3_RECORD_FIGHTERS; ++j)
            for (unsigned n = 0; n < 1100; ++n)
                vf3_records_match(&r, (const uint8_t[]){(uint8_t)i, (uint8_t)j}, n & 1u, n % 3u);
    CHECK(r.fights[3][5] == VF3_RECORD_MOST && r.fighter[12].wins == VF3_RECORD_MOST);
    r.ending = true;
    const int length = vf3_records_write(&r, text, sizeof text);
    CHECK(length > 0 && (size_t)length == strlen(text));
    vf3_records_read(&back, text);
    CHECK(vf3_records_write(&back, again, sizeof again) == length && !strcmp(text, again));
    CHECK(back.ending && back.streak[0] == 0);
    CHECK(vf3_records_write(&r, again, (size_t)length) < 0);
    /* Nonsense leaves nothing behind. */
    vf3_records_read(&back, "fighter 13 1 1 1 1 1 1 1 1 1\nfighter 2 5 9 1 1 1 1 1 1 1\npair 1 2 1000 3\nending 7\n?");
    CHECK(vf3_records_write(&back, text, sizeof text) > 0);
    vf3_records_read(&back, NULL);
    CHECK(vf3_records_write(&back, again, sizeof again) > 0 && !strcmp(text, again));
    puts("records_test: pass");
    return 0;
}
