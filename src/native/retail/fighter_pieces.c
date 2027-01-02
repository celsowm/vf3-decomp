#include "fighter_pieces.h"

#include <stddef.h>

enum { BODY, HEAD };

/* `count` pieces in a row, from this number and this slot.  These are the
 * numbers that the program's routines at 0x0C10DEF0 give to the slots, for the
 * pieces that the strands, the accessories, the cloth and the shadows of hats ask for. */
typedef struct { uint16_t model; uint8_t slot, count, file; } run;

static const run runs[VF3_COSTUME_COUNT][18] = {
    [0] = {{0x228, 17, 4, HEAD}, {0x990, 63, 1, BODY}, {0x994, 64, 2, BODY},
            {0x26F, 66, 2, BODY}},
    [1] = {{0x401, 17, 1, HEAD}, {0x402, 19, 1, HEAD}, {0x404, 22, 9, HEAD}, {0x40D, 18, 1, HEAD},
            {0x40E, 31, 10, HEAD}, {0x418, 20, 1, HEAD}, {0x419, 41, 1, HEAD}, {0x41A, 21, 1, HEAD}},
    [2] = {{0xADA, 41, 1, HEAD}, {0xAE9, 17, 1, HEAD}, {0xAED, 18, 1, HEAD}, {0xAEF, 19, 2, HEAD},
            {0xAF3, 21, 1, HEAD}, {0xB01, 22, 8, HEAD}, {0xB0A, 30, 2, HEAD}, {0xB0D, 32, 5, HEAD},
            {0xB19, 37, 4, HEAD}},
    [3] = {{0x629, 17, 4, HEAD}, {0x652, 21, 1, HEAD}, {0x65E, 63, 4, BODY},
            {0xEDF, 67, 1, BODY}},
    [4] = {{0x730, 17, 2, HEAD},
            {0x769, 63, 2, BODY}},
    [5] = {{0x50B, 63, 2, BODY}, {0x517, 17, 1, HEAD}, {0x519, 18, 1, HEAD}},
    [6] = {{0x827, 19, 1, HEAD}, {0x835, 17, 2, HEAD},
            {0x86E, 63, 2, BODY}, {0xEE1, 65, 1, BODY}},
    [7] = {{0xE65, 63, 1, BODY}, {0xE74, 17, 3, HEAD}},
    [8] = {{0xC2D, 26, 1, HEAD}, {0xC45, 17, 3, HEAD}, {0xC4A, 20, 2, HEAD}, {0xC4D, 22, 1, HEAD},
            {0xC50, 23, 2, HEAD}, {0xC53, 25, 1, HEAD}, {0xC7B, 63, 2, BODY},
            {0xC8F, 65, 2, BODY}, {0xC7F, 67, 1, BODY}},
    [11] = {{0x100, 18, 1, HEAD}, {0x102, 19, 3, HEAD}, {0x106, 22, 5, HEAD}, {0x10C, 27, 1, HEAD},
            {0x10E, 28, 5, HEAD}, {0x114, 33, 5, HEAD}, {0x11C, 38, 1, HEAD}, {0x128, 39, 7, HEAD},
            {0x145, 46, 3, HEAD}, {0x160, 77, 2, BODY},
            {0x173, 81, 2, BODY}},
    [12] = {{0x9E2, 63, 1, BODY}},
    [13] = {{0x1AA, 17, 4, HEAD}, {0x98A, 63, 1, BODY}, {0x98E, 64, 2, BODY},
            {0x1EF, 66, 2, BODY}},
    [14] = {{0x36B, 17, 1, HEAD}, {0x36C, 19, 1, HEAD}, {0x36E, 22, 9, HEAD}, {0x377, 18, 1, HEAD},
            {0x378, 31, 10, HEAD}, {0x382, 20, 1, HEAD}, {0x383, 41, 1, HEAD}, {0x384, 21, 1, HEAD}},
    [15] = {{0xA15, 57, 1, HEAD}, {0xA19, 63, 2, BODY}, {0xA26, 66, 4, BODY}, {0xA2A, 17, 28, HEAD},
            {0xA5F, 45, 4, HEAD}, {0xA64, 49, 2, HEAD}, {0xA67, 51, 6, HEAD}},
    [16] = {{0x59C, 17, 4, HEAD}, {0x5A1, 21, 3, HEAD}, {0x5A6, 24, 3, HEAD}, {0x5B4, 27, 2, HEAD},
            {0x5B7, 29, 2, HEAD}, {0x5D4, 31, 1, HEAD}},
    [17] = {{0x6B6, 17, 2, HEAD},
            {0x6EF, 63, 2, BODY}},
    [18] = {{0x48B, 20, 1, HEAD}, {0x48C, 19, 1, HEAD}, {0x49A, 17, 2, HEAD}, {0xEDE, 63, 1, BODY}},
    [19] = {{0x7A2, 20, 3, HEAD}, {0x7A8, 23, 1, HEAD}, {0x7B4, 17, 3, HEAD},
            {0x7F1, 63, 4, BODY}, {0xEE2, 67, 1, BODY}},
    [20] = {{0xDED, 20, 1, HEAD}, {0xDEE, 63, 1, BODY}, {0xDF9, 17, 3, HEAD},
            {0xEE3, 64, 1, BODY}},
    [21] = {{0x353, 66, 1, BODY}, {0xB9A, 63, 1, BODY}, {0xBAE, 17, 3, HEAD}, {0xBB3, 20, 2, HEAD},
            {0xBB6, 22, 1, HEAD}, {0xBB9, 23, 2, HEAD}, {0xBBC, 25, 1, HEAD}, {0xBE3, 64, 2, BODY},
            {0xBF9, 67, 1, BODY}},
    [23] = {{0xCE8, 63, 1, BODY}},
    [24] = {{0x16, 18, 1, HEAD}, {0x18, 19, 3, HEAD}, {0x1C, 22, 5, HEAD}, {0x22, 27, 1, HEAD}, {0x24,
            28, 5, HEAD}, {0x2A, 33, 5, HEAD}, {0x32, 38, 1, HEAD}, {0x42, 39, 1, HEAD}, {0x44, 40, 1,
            HEAD}, {0x46, 41, 1, HEAD}, {0x48, 42, 1, HEAD}, {0x4A, 43, 1, HEAD}, {0x4C, 44, 1, HEAD},
            {0x4E, 45, 1, HEAD}, {0x6D, 46, 3, HEAD}, {0x89, 77, 2, BODY},
            {0x9C, 81, 2, BODY}},
    [25] = {{0x8F1, 63, 1, BODY}},
};

bool vf3_fighter_piece_is_shadow(uint32_t model)
{
    return model == 0xC7Fu || (model >= 0xEDEu && model <= 0xEE3u);
}

bool vf3_fighter_piece_find(unsigned costume, uint32_t model, vf3_fighter_piece *piece)
{
    if (costume >= VF3_COSTUME_COUNT) return false;
    for (const run *at = runs[costume]; at < runs[costume] + sizeof runs[0] / sizeof runs[0][0]; ++at) {
        if (!at->count || model < at->model || model - at->model >= at->count) continue;
        *piece = (vf3_fighter_piece){ at->file == HEAD, (uint8_t)(at->slot + (model - at->model)) };
        return true;
    }
    return false;
}

/* The lists at 0x0C0F30D4. */
bool vf3_fighter_cloth_find(unsigned costume, unsigned index, uint32_t *model, unsigned *joint)
{
    enum { PANELS = 4, ROOT = 0, HIPS = 11 };
    static const struct { uint16_t model[PANELS]; uint8_t joint; } cloth[VF3_COSTUME_COUNT] = {
        [0] = {{0x270, 0x26F}, HIPS}, [4] = {{0x76A, 0x769}, HIPS}, [6] = {{0x86F, 0x86E}, HIPS},
        [8] = {{0xC90, 0xC8F}, HIPS}, [11] = {{0x173, 0x174}, ROOT}, [12] = {{0x9E2}, HIPS},
        [13] = {{0x1F0, 0x1EF}, HIPS}, [17] = {{0x6F0, 0x6EF}, HIPS},
        [19] = {{0x7F3, 0x7F4, 0x7F1, 0x7F2}, HIPS}, [21] = {{0xBF9}, ROOT},
        [24] = {{0x09C, 0x09D}, ROOT}, [25] = {{0x8F1}, HIPS},
    };
    if (costume >= VF3_COSTUME_COUNT || index >= PANELS || !cloth[costume].model[index]) return false;
    *model = cloth[costume].model[index];
    *joint = cloth[costume].joint;
    return true;
}
