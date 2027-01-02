/* VS Records: what two people's matches leave (0x0C09D138), and what the
 * screen makes of it (0x0C06ADA0). */
#ifndef VF3_NATIVE_RECORDS_H
#define VF3_NATIVE_RECORDS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { VF3_RECORD_FIGHTERS = 13, VF3_RECORD_MOST = 999, VF3_RECORD_TEXT = 8192 };

/* How a match was decided. */
enum { VF3_RECORD_KNOCKOUT, VF3_RECORD_RING_OUT, VF3_RECORD_JUDGE, VF3_RECORD_ENDS };

typedef struct {
    uint16_t fights, wins, used;
    uint16_t ended[VF3_RECORD_ENDS]; /* the wins by how they came */
    uint16_t straight;               /* most wins in a row */
    uint16_t hits, damage;           /* of the best combinations */
} vf3_record;

typedef struct {
    vf3_record fighter[VF3_RECORD_FIGHTERS];
    /* [one][other]: their matches, and how many of them `one` won. */
    uint16_t fights[VF3_RECORD_FIGHTERS][VF3_RECORD_FIGHTERS];
    uint16_t wins[VF3_RECORD_FIGHTERS][VF3_RECORD_FIGHTERS];
    bool ending;                     /* seen, so that History shows it */
    /* Not kept: wins in a row since the program started. */
    uint16_t streak[VF3_RECORD_FIGHTERS];
    uint8_t last_side;               /* 1 or 2; 0 before the first match */
} vf3_records;

/* A match won by `side` (0 or 1) of `kinds`, which are 0 to 12. */
void vf3_records_match(vf3_records *records, const uint8_t kinds[2], unsigned side, unsigned how);
void vf3_records_combination(vf3_records *records, uint8_t kind, unsigned hits, unsigned damage);

/* Percentages, 0 without matches. */
float vf3_records_rate(unsigned wins, unsigned fights);
float vf3_records_use(const vf3_records *records, uint8_t kind);
/* The fighters from the best rate to the worst; the same rate goes by matches. */
void vf3_records_ranking(const vf3_records *records, uint8_t order[VF3_RECORD_FIGHTERS]);

/* Text, as settings.h.  Writing returns the length, or -1 if it does not fit
 * (VF3_RECORD_TEXT does). */
int vf3_records_write(const vf3_records *records, char *text, size_t size);
void vf3_records_read(vf3_records *records, const char *text);

#endif
