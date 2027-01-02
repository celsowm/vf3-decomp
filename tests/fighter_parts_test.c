/* Every part that the disc has for a fighter is either drawn by the port or
 * listed below with the reason why the game does not draw it either.
 *   fighter_parts_test ASSETS */
#include "pol.h"
#include "retail/fighter_pieces.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MODELS = 0x10A4, MAX_SLOTS = 128, BODY = 0, HEAD = 1, DURAL = 9, AOI = 11, KINDS = 13 };

static const char *const names[VF3_COSTUME_COUNT] = {
    "AKI", "JAC", "SAR", "KAG", "LAU", "JEF", "PAI", "WOL", "SUI", "DUR", "TOU", "AIK", "RIK",
    "AK2", "JA2", "SA2", "KA2", "LA2", "JE2", "PA2", "WO2", "SU2", "DU2", "TO2", "AI2", "RI2"
};

/* What all fighters have alike. */
typedef struct { uint8_t file, first, last; const char *what; bool drawn; } range;
static const range common[] = {
    { BODY, 0, 0, "the skin over the joints", true },
    { BODY, 1, 32, "the hands", true },
    { BODY, 33, 34, "never asked for by 0x0C0B1550", false },
    { BODY, 35, 36, "the feet", true },
    { BODY, 37, 40, "never asked for by 0x0C0B1550", false },
    { BODY, 41, 49, "shadows: the port has its own", false },
    { BODY, 50, 62, "the rigid parts", true },
    { HEAD, 0, 2, "faces", true },
    { HEAD, 3, 3, "the head", true },
    { HEAD, 4, 15, "eyelids and faces", true },
    { HEAD, 16, 16, "the eyes", true },
};
/* What one has of its own besides the pieces in fighter_pieces.c. */
static const struct { uint8_t costume; range part; } own[] = {
    { 0, { HEAD, 21, 21, "without a number in the program", false } },
    { 1, { HEAD, 42, 42, "without a number in the program", false } },
    { 11, { HEAD, 17, 17, "the head on the selection screen", true } },
    { 24, { HEAD, 17, 17, "the head on the selection screen", true } },
    { 11, { BODY, 63, 76, "the other body, for the opening", true } },
    { 24, { BODY, 63, 76, "the other body, for an opening without this suit", false } },
    { 11, { BODY, 79, 80, "the opening's sleeves", true } },
    { 24, { BODY, 79, 80, "sleeves for an opening without this suit", false } },
    { 15, { HEAD, 22, 22, "in none of the lists of strands", false } },
    { 15, { HEAD, 24, 24, "in none of the lists of strands", false } },
    { 15, { HEAD, 28, 29, "in none of the lists of strands", false } },
    { 15, { HEAD, 36, 36, "in none of the lists of strands", false } },
    { 15, { HEAD, 41, 43, "in none of the lists of strands", false } },
    { 15, { BODY, 65, 65, "in none of the lists of strands", false } },
    { 16, { BODY, 63, 63, "the mask's shadow, which the program forgets to load", false } },
};

static uint8_t *read_file(const char *folder, const char *kind, const char *name, uint32_t *size)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s_%s.POL", folder, kind, name);
    FILE *file = fopen(path, "rb");
    if (!file) return NULL;
    fseek(file, 0, SEEK_END);
    const long length = ftell(file);
    rewind(file);
    uint8_t *data = length > 0 ? malloc((size_t)length) : NULL;
    if (data && fread(data, 1, (size_t)length, file) != (size_t)length) {
        free(data);
        data = NULL;
    }
    fclose(file);
    *size = (uint32_t)length;
    return data;
}

int main(int argc, char **argv)
{
    const bool all = argc > 2 && !strcmp(argv[2], "all");
    unsigned missing = 0, drawn = 0, left = 0;
    if (argc < 2) return 2;
    for (unsigned costume = 0; costume < VF3_COSTUME_COUNT; ++costume) {
        if (costume % KINDS == DURAL) continue; /* one body of 19 parts, all drawn, and no head */
        for (unsigned file = BODY; file <= HEAD; ++file) {
            const char *why[MAX_SLOTS] = { 0 };
            bool shown[MAX_SLOTS] = { false };
            uint32_t size, count = 0;
            uint8_t *data = read_file(argv[1], file == HEAD ? "MKAO" : "ROB", names[costume], &size);
            if (!data || pol_slots(data, size, NULL, 0, &count) != -2 || count > MAX_SLOTS) {
                printf("cannot read the parts of %s\n", names[costume]);
                return 1;
            }
            free(data);
            for (size_t i = 0; i < sizeof common / sizeof common[0]; ++i)
                for (unsigned s = common[i].first; common[i].file == file && s <= common[i].last; ++s) {
                    why[s] = common[i].what;
                    shown[s] = common[i].drawn;
                }
            for (size_t i = 0; i < sizeof own / sizeof own[0]; ++i)
                for (unsigned s = own[i].part.first; own[i].costume == costume && own[i].part.file == file
                     && s <= own[i].part.last; ++s) {
                    why[s] = own[i].part.what;
                    shown[s] = own[i].part.drawn;
                }
            for (uint32_t model = 0; model < MODELS; ++model) {
                vf3_fighter_piece piece;
                if (!vf3_fighter_piece_find(costume, model, &piece) || piece.head != (file == HEAD)) continue;
                if (piece.slot >= count) {
                    printf("%s: piece 0x%x is slot %u of %u\n", names[costume], model, piece.slot, count);
                    ++missing;
                    continue;
                }
                why[piece.slot] = "hair, hats, sashes and cloth";
                shown[piece.slot] = true;
            }
            for (uint32_t s = 0; s < count; ++s) {
                if (!why[s]) {
                    printf("%s %s slot %u is NOT drawn\n", names[costume], file == HEAD ? "head" : "body", s);
                    ++missing;
                } else if (shown[s]) ++drawn;
                else {
                    ++left;
                    if (all) printf("%s %s slot %u: %s\n", names[costume], file == HEAD ? "head" : "body", s, why[s]);
                }
            }
        }
    }
    printf("%u parts drawn, %u that the game does not draw either, %u missing\n", drawn, left, missing);
    return missing != 0;
}
