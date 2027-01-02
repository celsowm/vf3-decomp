#include "records.h"

#include <stdio.h>
#include <string.h>

static void count(uint16_t *n)
{
    if (*n < VF3_RECORD_MOST) ++*n;
}

void vf3_records_match(vf3_records *records, const uint8_t kinds[2], unsigned side, unsigned how)
{
    const uint8_t won = kinds[side], lost = kinds[side ^ 1u];
    if (won >= VF3_RECORD_FIGHTERS || lost >= VF3_RECORD_FIGHTERS || how >= VF3_RECORD_ENDS) return;
    /* Wins in a row belong to a place at the machine, whoever fights there. */
    if (records->last_side == side + 1u) {
        count(&records->streak[won]);
    } else {
        records->streak[lost] = 0;
        records->streak[won] = 1;
    }
    records->last_side = (uint8_t)(side + 1u);
    vf3_record *winner = &records->fighter[won], *loser = &records->fighter[lost];
    if (winner->straight < records->streak[won]) winner->straight = records->streak[won];
    count(&records->fights[won][lost]);
    count(&records->fights[lost][won]);
    count(&records->wins[won][lost]);
    count(&winner->fights);
    count(&loser->fights);
    count(&winner->used);
    count(&loser->used);
    count(&winner->wins);
    count(&winner->ended[how]);
}

void vf3_records_combination(vf3_records *records, uint8_t kind, unsigned hits, unsigned damage)
{
    if (kind >= VF3_RECORD_FIGHTERS) return;
    vf3_record *record = &records->fighter[kind];
    if (hits > VF3_RECORD_MOST) hits = VF3_RECORD_MOST;
    if (damage > VF3_RECORD_MOST) damage = VF3_RECORD_MOST;
    if (record->hits < hits) record->hits = (uint16_t)hits;
    if (record->damage < damage) record->damage = (uint16_t)damage;
}

float vf3_records_rate(unsigned wins, unsigned fights)
{
    return fights ? 100.0f * (float)wins / (float)fights : 0.0f;
}

float vf3_records_use(const vf3_records *records, uint8_t kind)
{
    unsigned all = 0;
    for (unsigned i = 0; i < VF3_RECORD_FIGHTERS; ++i) all += records->fighter[i].used;
    return vf3_records_rate(records->fighter[kind].used, all);
}

static bool better(const vf3_record *a, const vf3_record *b)
{
    const float rate_a = vf3_records_rate(a->wins, a->fights);
    const float rate_b = vf3_records_rate(b->wins, b->fights);
    return rate_a > rate_b || (rate_a == rate_b && a->fights > b->fights);
}

void vf3_records_ranking(const vf3_records *records, uint8_t order[VF3_RECORD_FIGHTERS])
{
    for (unsigned i = 0; i < VF3_RECORD_FIGHTERS; ++i) {
        unsigned place = i;
        while (place && better(&records->fighter[i], &records->fighter[order[place - 1u]])) {
            order[place] = order[place - 1u];
            --place;
        }
        order[place] = (uint8_t)i;
    }
}

typedef struct {
    char *text;
    size_t size, used;
} page;

/* One line, a word and its numbers. */
static bool line(page *to, const char *name, const unsigned *values, unsigned count_of)
{
    int n = snprintf(to->text + to->used, to->size - to->used, "%s", name);
    for (unsigned i = 0;; ++i) {
        if (n < 0 || (size_t)n >= to->size - to->used) return false;
        to->used += (size_t)n;
        if (i > count_of) return true;
        n = i < count_of ? snprintf(to->text + to->used, to->size - to->used, " %u", values[i])
                         : snprintf(to->text + to->used, to->size - to->used, "\n");
    }
}

int vf3_records_write(const vf3_records *records, char *text, size_t size)
{
    page to = {text, size, 0};
    if (!line(&to, "ending", (const unsigned[]){records->ending}, 1)) return -1;
    for (unsigned i = 0; i < VF3_RECORD_FIGHTERS; ++i) {
        const vf3_record *r = &records->fighter[i];
        const unsigned values[] = {i, r->fights, r->wins, r->used, r->ended[0], r->ended[1],
                                   r->ended[2], r->straight, r->hits, r->damage};
        if (!line(&to, "fighter", values, 10)) return -1;
        for (unsigned j = 0; j < VF3_RECORD_FIGHTERS; ++j)
            if (records->fights[i][j] &&
                !line(&to, "pair", (const unsigned[]){i, j, records->fights[i][j], records->wins[i][j]}, 4))
                return -1;
    }
    return (int)to.used;
}

void vf3_records_read(vf3_records *records, const char *text)
{
    *records = (vf3_records){0};
    while (text && *text) {
        unsigned v[10] = {0};
        bool good = true;
        const int fighter = sscanf(text, "fighter %u %u %u %u %u %u %u %u %u %u",
            &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7], &v[8], &v[9]);
        const int pair = fighter == 10 ? 0 : sscanf(text, "pair %u %u %u %u", &v[0], &v[1], &v[2], &v[3]);
        for (unsigned i = 1; i < 10; ++i) good = good && v[i] <= VF3_RECORD_MOST;
        if (good && fighter == 10 && v[0] < VF3_RECORD_FIGHTERS && v[2] <= v[1]) {
            records->fighter[v[0]] = (vf3_record){
                (uint16_t)v[1], (uint16_t)v[2], (uint16_t)v[3],
                {(uint16_t)v[4], (uint16_t)v[5], (uint16_t)v[6]},
                (uint16_t)v[7], (uint16_t)v[8], (uint16_t)v[9]
            };
        } else if (good && pair == 4 && v[0] < VF3_RECORD_FIGHTERS && v[1] < VF3_RECORD_FIGHTERS &&
                   v[3] <= v[2]) {
            records->fights[v[0]][v[1]] = (uint16_t)v[2];
            records->wins[v[0]][v[1]] = (uint16_t)v[3];
        } else if (sscanf(text, "ending %u", &v[0]) == 1) {
            records->ending = v[0] == 1;
        }
        text = strchr(text, '\n');
        if (text) ++text;
    }
}
