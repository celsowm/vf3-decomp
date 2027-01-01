#include "native_port_movelist.h"

#include <stdlib.h>
#include <string.h>

#include "fight.h"

enum { ROWS = 15, ROW_HEIGHT = 27, LIST_TOP = 76, LEFT = 36, COMMAND = 398, ICON = 22,
       LETTER = 9, LETTER_HEIGHT = 18, FIGHTERS = 13,
       REPEAT_DELAY = 18, REPEAT_EVERY = 4 };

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
    const uint32_t vertical = input & (VF3_NATIVE_MOVE_FWD | VF3_NATIVE_MOVE_BACK);
    list->held_ticks = vertical ? list->held_ticks + 1u : 0;
    if (list->held_ticks == 1u ||
        (list->held_ticks > REPEAT_DELAY && list->held_ticks % REPEAT_EVERY == 0))
        list->top += vertical & VF3_NATIVE_MOVE_FWD ? 1 : -1;
    list->top = SDL_clamp(list->top, 0, SDL_max(0, list->count - ROWS));
}

typedef struct {
    SDL_Renderer *renderer;
    SDL_Texture *icons, *letters;
} canvas;

/* The atlases are stored bottom up. */
static void cell(SDL_Renderer *renderer, SDL_Texture *atlas, float u, float v, float w, float h,
                 SDL_FRect at)
{
    float side = 0;
    SDL_GetTextureSize(atlas, NULL, &side);
    const SDL_FRect source = {u, side - v - h, w, h};
    SDL_RenderTextureRotated(renderer, atlas, &source, &at, 0, NULL, SDL_FLIP_VERTICAL);
}

/* The 8 x 16 letters of CP_ASC, from the space at line 160. */
static float write(const canvas *c, float x, float y, float limit, const char *text)
{
    for (; *text && x + LETTER <= limit; ++text, x += LETTER) {
        const unsigned letter = (unsigned char)*text;
        if (letter > ' ' && letter < 0x7Fu)
            cell(c->renderer, c->letters, (float)((letter & 15u) * 8u),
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
    cell(c->renderer, c->icons, (float)(208u + column * 16u), (float)(376u + row * 16u), 16, 16,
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

static float command(const canvas *c, float x, float y, const vf3_move *move)
{
    static const uint8_t button_cells[4][2] = {{0, 0}, {1, 0}, {0, 1}, {2, 0}}; /* P K G E */
    for (unsigned s = 0; s < move->step_count; ++s) {
        const vf3_move_step *step = &move->steps[s];
        if (s) x = write(c, x + 2, y + 2, 1e9f, ">") + 2;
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

void vf3_port_movelist_draw(const vf3_port_movelist *list, SDL_Renderer *renderer,
                            SDL_Texture *icons, SDL_Texture *letters, int width, int height)
{
    const canvas c = {renderer, icons, letters};
    char line[64];
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 8, 12, 24, 222);
    SDL_RenderFillRect(renderer, &(SDL_FRect){0, 0, (float)width, (float)height});

    ink(&c, 255, 214, 120);
    SDL_snprintf(line, sizeof line, "%s   %d moves", fighters[list->fighter], list->count);
    write(&c, LEFT, 18, (float)width, line);
    ink(&c, 150, 160, 190);
    write(&c, LEFT, 48, (float)width, "Move");
    write(&c, COMMAND, 48, (float)width, "Command");
    write(&c, 742, 48, (float)width, "Frames");
    write(&c, 868, 48, (float)width, "Damage");
    for (int row = 0; row < ROWS && list->top + row < list->count; ++row) {
        const vf3_move *move = &list->moves[list->top + row];
        const float y = (float)(LIST_TOP + row * ROW_HEIGHT);
        if (row & 1) {
            SDL_SetRenderDrawColor(renderer, 60, 78, 120, 70);
            SDL_RenderFillRect(renderer, &(SDL_FRect){LEFT - 12, y - 3, (float)width - 2 * LEFT + 24,
                                                      ROW_HEIGHT});
        }
        const char *name = vf3_move_name(list->fighter, move->motion);
        if (name) ink(&c, 255, 255, 255);
        else {
            ink(&c, 130, 138, 160);
            SDL_snprintf(line, sizeof line, "(motion %03X)", move->motion);
            name = line;
        }
        write(&c, LEFT, y + 2, COMMAND - 8, name);
        ink(&c, 255, 255, 255);
        const float end = command(&c, COMMAND, y, move);
        ink(&c, 120, 200, 220);
        write(&c, end + 6, y + 2, 738, condition(move));
        ink(&c, 255, 255, 255);
        if (move->total == 0xFFFFu) {
            SDL_snprintf(line, sizeof line, "%u/%u/-", move->startup, move->active);
            write(&c, 742, y + 2, 866, line);
        } else if (move->total) {
            SDL_snprintf(line, sizeof line, "%u/%u/%u", move->startup, move->active, move->total);
            write(&c, 742, y + 2, 866, line);
        }
        if (move->damage) SDL_snprintf(line, sizeof line, "%u", move->damage);
        else SDL_snprintf(line, sizeof line, "hold");
        write(&c, 868, y + 2, (float)width, line);
    }
    ink(&c, 150, 160, 190);
    write(&c, LEFT, (float)height - 42, (float)width,
          "Frames: before the hit / until it ends / all.   Names come from players, not from the disc.");
    write(&c, LEFT, (float)height - 22, (float)width,
          "Up/Down scroll   Left/Right fighter   L or kick closes");
    ink(&c, 255, 255, 255);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
}
