#include "native_port_movelist.h"

#include <stdlib.h>
#include <string.h>

#include "fight.h"
#include "retail/retail_fight.h"

enum { ROWS = 15, ROW_HEIGHT = 27, LIST_TOP = 76, LEFT = 36, COMMAND = 398, ICON = 22,
       LETTER = 9, LETTER_HEIGHT = 18, FIGHTERS = 13,
       COMBO_ROWS = 7, COMBO_HEIGHT = 56, REPEAT_DELAY = 18, REPEAT_EVERY = 4 };

static const char *const fighters[FIGHTERS] = {
    "AKIRA", "JACKY", "SARAH", "KAGE", "LAU", "JEFFRY", "PAI", "WOLF", "SHUN DI", "DURAL",
    "LION", "AOI", "TAKA-ARASHI"
};

/* Standing attacks first, then the throws, then what needs another motion. */
static int shelf(const vf3_move *move)
{
    return move->steps[0].context ? 2 : move->throws;
}

static int by_shelf(const void *a, const void *b)
{
    const vf3_move *x = a, *y = b;
    const int shelves = shelf(x) - shelf(y);
    if (shelves) return shelves;
    for (unsigned i = 0; i < x->step_count && i < y->step_count; ++i) {
        const vf3_move_step *p = &x->steps[i], *q = &y->steps[i];
        if (p->way_count != q->way_count) return (int)p->way_count - (int)q->way_count;
        const int ways = memcmp(p->ways, q->ways, p->way_count);
        if (ways) return ways;
        if (p->buttons != q->buttons) return (int)p->buttons - (int)q->buttons;
    }
    if (x->step_count != y->step_count) return (int)x->step_count - (int)y->step_count;
    return (int)x->motion - (int)y->motion;
}

void vf3_port_movelist_open(vf3_port_movelist *list, unsigned fighter)
{
    const int count = vf3_move_list(list->program, list->program_size, list->mothead,
                                    list->mothead_size, fighter, list->moves, VF3_PORT_MOVES_MAX);
    list->open = count > 0;
    list->count = SDL_max(count, 0);
    list->fighter = fighter;
    list->top = 0;
    list->held_ticks = 0;
    qsort(list->moves, (size_t)list->count, sizeof list->moves[0], by_shelf);
}

void vf3_port_movelist_step(vf3_port_movelist *list, uint32_t input, uint32_t pressed)
{
    if (pressed & (VF3_NATIVE_MOVE_LIST | VF3_NATIVE_KICK | VF3_NATIVE_START)) {
        list->open = false;
        return;
    }
    if (pressed & VF3_NATIVE_MOVE_LEFT)
        vf3_port_movelist_open(list, (list->fighter + FIGHTERS - 1u) % FIGHTERS);
    else if (pressed & VF3_NATIVE_MOVE_RIGHT)
        vf3_port_movelist_open(list, (list->fighter + 1u) % FIGHTERS);
    if (pressed & VF3_NATIVE_PUNCH) {
        list->combos = !list->combos;
        list->top = 0;
    }
    int lines = list->count, shown = ROWS;
    if (list->combos) {
        vf3_combos(list->fighter, &lines);
        shown = COMBO_ROWS;
    }
    const uint32_t vertical = input & (VF3_NATIVE_MOVE_FWD | VF3_NATIVE_MOVE_BACK);
    list->held_ticks = vertical ? list->held_ticks + 1u : 0;
    if (list->held_ticks == 1u ||
        (list->held_ticks > REPEAT_DELAY && list->held_ticks % REPEAT_EVERY == 0))
        list->top += vertical & VF3_NATIVE_MOVE_FWD ? 1 : -1;
    list->top = SDL_clamp(list->top, 0, SDL_max(0, lines - shown));
}

typedef struct {
    SDL_Renderer *renderer;
    SDL_Texture *icons, *letters;
} canvas;

/* The atlases are stored bottom up. */
static void cell(SDL_Renderer *renderer, SDL_Texture *atlas, float side, float u, float v, float w, float h,
                 SDL_FRect at)
{
    float width = 0;
    SDL_GetTextureSize(atlas, &width, NULL);
    const float texels = width / side; /* more than one in an upscaled page */
    const SDL_FRect source = {u * texels, (side - v - h) * texels, w * texels, h * texels};
    SDL_RenderTextureRotated(renderer, atlas, &source, &at, 0, NULL, SDL_FLIP_VERTICAL);
}

/* The 8 x 16 letters of CP_ASC, from the space at line 160. */
static float write(const canvas *c, float x, float y, float limit, const char *text)
{
    for (; *text && x + LETTER <= limit; ++text, x += LETTER) {
        const unsigned letter = (unsigned char)*text;
        if (letter > ' ' && letter < 0x7Fu)
            cell(c->renderer, c->letters, 256, (float)((letter & 15u) * 8u),
                 (float)(160u + ((letter >> 4) - 2u) * 16u), 8, 16,
                 (SDL_FRect){x, y, LETTER, LETTER_HEIGHT});
    }
    return x;
}

static void ink(const canvas *c, Uint8 r, Uint8 g, Uint8 b)
{
    SDL_SetTextureColorMod(c->letters, r, g, b);
}

static float icon(const canvas *c, float x, float y, unsigned column, unsigned row)
{
    cell(c->renderer, c->icons, 512, (float)(208u + column * 16u), (float)(376u + row * 16u), 16, 16,
         (SDL_FRect){x, y, ICON, ICON});
    return x + ICON;
}

/* The arrows follow the buttons in the sheet: red above, yellow below. */
static float arrow(const canvas *c, float x, float y, uint8_t way)
{
    static const int8_t columns[16] = {
        -1, 5, 6, -1, 4, 10, 8, -1, 3, 9, 7, -1, -1, -1, -1, -1
    };
    const int column = columns[way & 15u];
    return column < 0 ? x : icon(c, x, y, (unsigned)column, way & VF3_WAY_HELD ? 1 : 0);
}

static float command(const canvas *c, float x, float y, const vf3_move *move, unsigned first_step)
{
    static const uint8_t button_cells[4][2] = {{0, 0}, {1, 0}, {0, 1}, {2, 0}}; /* P K G E */
    for (unsigned s = first_step; s < move->step_count; ++s) {
        const vf3_move_step *step = &move->steps[s];
        if (s > first_step) x = write(c, x + 2, y + 2, 1e9f, ">") + 2;
        if (step->crouching && !(step->way_count && step->ways[0] & VF3_WAY_DOWN))
            x = arrow(c, x, y, VF3_WAY_DOWN | VF3_WAY_HELD);
        for (unsigned w = 0; w < step->way_count; ++w) x = arrow(c, x, y, step->ways[w]);
        bool first = true;
        for (unsigned b = 0; b < 4; ++b) {
            if (!(step->buttons >> b & 1u)) continue;
            if (!first) x = icon(c, x - 4, y, 2, 1) - 4;
            x = icon(c, x, y, button_cells[b][0], button_cells[b][1]);
            first = false;
        }
        if (step->let_go) x = write(c, x + 2, y + 2, 1e9f, "let G go");
    }
    return x;
}

void vf3_port_movelist_pad(SDL_Renderer *renderer, SDL_Texture *icons, SDL_Texture *letters,
                           float x, float y, uint8_t pad, uint32_t fields)
{
    static const struct { uint8_t pad, way; } ways[] = {
        {VF3_PAD_DOWN, VF3_WAY_DOWN}, {VF3_PAD_UP, VF3_WAY_UP},
        {VF3_PAD_RIGHT, VF3_WAY_FORWARD}, {VF3_PAD_LEFT, VF3_WAY_BACK}
    };
    const canvas c = {renderer, icons, letters};
    char held[16];
    uint8_t way = 0;
    for (unsigned i = 0; i < SDL_arraysize(ways); ++i)
        if (pad & ways[i].pad) way |= ways[i].way;
    SDL_snprintf(held, sizeof held, "%u", (unsigned)SDL_min(fields, 9999u));
    const vf3_move entered = {.step_count = 1, .steps = {{.ways = {way}, .way_count = 1,
                              .buttons = (uint8_t)(pad & 15u)}}};
    ink(&c, 255, 255, 255);
    write(&c, x, y + 2, 1e9f, held);
    command(&c, x + 5 * LETTER, y, &entered, 0);
}

static const char *condition(const vf3_move *move)
{
    enum { TURNED = 0x80000000u, DOWN = 0x04000000u, LOW = 0x00100000u,
           CLOSE = 0x00800000u, BEHIND = 0x00200000u, BESIDE = 0x00003800u,
           LOW_FRONT = 0x00400000u, LOW_BEHIND = 0x00040000u, LOW_BESIDE = 0x00000300u };
    const vf3_move_step *step = &move->steps[0];
    static const char *const contexts[] = {"to a high jump", "to a low jump", "in the air",
                                           "in the air", "running", "holding them",
                                           "held by them"};
    if (step->context && step->context <= 7) return contexts[step->context - 1];
    if (step->running) return "running";
    if (step->own_wall || step->other_wall) return "by a wall";
    if (step->drinks) {
        static char drinks[16];
        SDL_snprintf(drinks, sizeof drinks, "%u drinks", step->drinks);
        return drinks;
    }
    if (step->facing & TURNED) return "back turned";
    if (step->facing & (DOWN | LOW)) return "on the ground";
    if (move->throws && step->facing & LOW_FRONT) return "crouched";
    if (move->throws && step->facing & LOW_BEHIND) return "crouched, behind";
    if (move->throws && step->facing & LOW_BESIDE) return "crouched, side";
    if (move->throws && step->facing & BEHIND) return "from behind";
    if (step->against == 0x80000000u >> 12) return "on Taka";
    if (move->throws && step->facing & BESIDE) return "from the side";
    if (step->nearer > 0) return "near";
    if (step->farther > 0) return "far";
    if (move->throws && step->facing & CLOSE) return "close";
    return "";
}

static void stripe(SDL_Renderer *renderer, float y, float width, float height)
{
    SDL_SetRenderDrawColor(renderer, 60, 78, 120, 70);
    SDL_RenderFillRect(renderer, &(SDL_FRect){LEFT - 12, y - 3, width - 2 * LEFT + 24, height});
}

/* Each combo takes two lines: the commands, then the names. */
static void draw_combos(const vf3_port_movelist *list, const canvas *c, float width)
{
    enum { COUNTER = 690, DAMAGE = 868, HITS = 800 };
    char line[64];
    int count;
    const vf3_combo *combos = vf3_combos(list->fighter, &count);
    ink(c, 150, 160, 190);
    write(c, LEFT, 48, width, "Combo");
    write(c, COUNTER, 48, width, "Also on");
    write(c, HITS, 48, width, "Hits");
    write(c, DAMAGE, 48, width, "Damage");
    for (int row = 0; row < COMBO_ROWS && list->top + row < count; ++row) {
        const vf3_combo *combo = &combos[list->top + row];
        const float y = (float)(LIST_TOP + row * COMBO_HEIGHT);
        float x = LEFT, name_x = LEFT;
        if (row & 1) stripe(c->renderer, y, width, COMBO_HEIGHT);
        for (unsigned i = 0; i < VF3_COMBO_LINKS && combo->links[i]; ++i) {
            const vf3_move *move = NULL;
            for (int m = 0; m < list->count; ++m)
                if (list->moves[m].motion == combo->links[i]) move = &list->moves[m];
            if (!move) continue;
            /* Going on with a string only takes its last step. */
            const unsigned first = i ? move->step_count - 1u : 0;
            const char *name = vf3_move_name(list->fighter, combo->links[i]);
            if (name && first) {
                const char *last = SDL_strrchr(name, ',');
                if (last) name = last + 2;
            }
            if (!name) {
                SDL_snprintf(line, sizeof line, "(motion %03X)", combo->links[i]);
                name = line;
            }
            ink(c, 255, 255, 255);
            if (i) x = write(c, x + 8, y + 2, width, ">") + 8;
            x = command(c, x, y, move, first);
            ink(c, 150, 190, 220);
            if (i) name_x = write(c, name_x, y + 26, COUNTER - 8, " > ");
            name_x = write(c, name_x, y + 26, COUNTER - 8, name);
        }
        ink(c, 255, 190, 110);
        if (combo->flags & VF3_COMBO_COUNTER) write(c, COUNTER, y + 2, width, "counter");
        SDL_snprintf(line, sizeof line, "%s%s%s%s", combo->flags & VF3_COMBO_LIGHT ? "Pai " : "",
                     combo->flags & VF3_COMBO_HEAVY ? "Jeffry " : "",
                     combo->flags & VF3_COMBO_HEAVIEST ? "Taka " : "",
                     combo->flags & VF3_COMBO_ROLLS ? "(rolls)" : "");
        ink(c, 150, 160, 190);
        write(c, COUNTER, y + 26, width, line);
        ink(c, 255, 255, 255);
        SDL_snprintf(line, sizeof line, "%u", combo->hits);
        write(c, HITS, y + 2, width, line);
        SDL_snprintf(line, sizeof line, "%u", combo->damage);
        write(c, DAMAGE, y + 2, width, line);
    }
}

static void draw_moves(const vf3_port_movelist *list, const canvas *c, float width)
{
    char line[64];
    ink(c, 150, 160, 190);
    write(c, LEFT, 48, width, "Move");
    write(c, COMMAND, 48, width, "Command");
    write(c, 742, 48, width, "Frames");
    write(c, 868, 48, width, "Damage");
    for (int row = 0; row < ROWS && list->top + row < list->count; ++row) {
        const vf3_move *move = &list->moves[list->top + row];
        const float y = (float)(LIST_TOP + row * ROW_HEIGHT);
        if (row & 1) stripe(c->renderer, y, width, ROW_HEIGHT);
        const char *name = vf3_move_name(list->fighter, move->motion);
        if (name) ink(c, 255, 255, 255);
        else {
            ink(c, 130, 138, 160);
            SDL_snprintf(line, sizeof line, "(motion %03X)", move->motion);
            name = line;
        }
        write(c, LEFT, y + 2, COMMAND - 8, name);
        ink(c, 255, 255, 255);
        const float end = command(c, COMMAND, y, move, 0);
        ink(c, 120, 200, 220);
        write(c, end + 6, y + 2, 738, condition(move));
        ink(c, 255, 255, 255);
        if (move->total == 0xFFFFu) {
            SDL_snprintf(line, sizeof line, "%u/%u/-", move->startup, move->active);
            write(c, 742, y + 2, 866, line);
        } else if (move->total) {
            SDL_snprintf(line, sizeof line, "%u/%u/%u", move->startup, move->active, move->total);
            write(c, 742, y + 2, 866, line);
        }
        if (move->damage) SDL_snprintf(line, sizeof line, "%u", move->damage);
        else SDL_snprintf(line, sizeof line, "hold");
        write(c, 868, y + 2, width, line);
    }
}

void vf3_port_movelist_draw(const vf3_port_movelist *list, SDL_Renderer *renderer,
                            SDL_Texture *icons, SDL_Texture *letters, int width, int height)
{
    const canvas c = {renderer, icons, letters};
    char line[64];
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 8, 12, 24, 222);
    SDL_RenderFillRect(renderer, &(SDL_FRect){0, 0, (float)width, (float)height});

    int lines = list->count;
    if (list->combos) vf3_combos(list->fighter, &lines);
    ink(&c, 255, 214, 120);
    SDL_snprintf(line, sizeof line, "%s   %d %s", fighters[list->fighter],
                 lines, list->combos ? "combos" : "moves");
    write(&c, LEFT, 18, (float)width, line);
    if (list->combos) draw_combos(list, &c, (float)width);
    else draw_moves(list, &c, (float)width);
    ink(&c, 150, 160, 190);
    write(&c, LEFT, (float)height - 42, (float)width,
          list->combos ? "Found by playing with the game's rules on a middleweight.   (rolls): P+K+G gets away." :
          "Frames: before the hit / until it ends / all.   Names come from players, not from the disc.");
    write(&c, LEFT, (float)height - 22, (float)width,
          list->combos ? "Up/Down scroll   Left/Right fighter   Punch: moves   L or kick closes"
                       : "Up/Down scroll   Left/Right fighter   Punch: combos   L or kick closes");
    ink(&c, 255, 255, 255);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
}
