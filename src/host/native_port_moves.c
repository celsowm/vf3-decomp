#include "native_port_moves.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct vf3_port_move_row {
    struct vf3_port_move_row *next;
    unsigned side;
    unsigned line;
    vf3_native_preview_command command;
    uint32_t directions[VF3_NATIVE_PREVIEW_DIRECTION_WINDOW];
    vf3_native_strike strike;
    vf3_native_move_motion motion;
    vf3_native_move_motion victim;
    vf3_native_hit_window hits[VF3_NATIVE_PREVIEW_EXTRA_HITS];
    vf3_native_throw_damage throw_damage[VF3_NATIVE_PREVIEW_EXTRA_HITS];
} vf3_port_move_row;

static bool read_number(const char **input, unsigned base, unsigned limit, unsigned *value)
{
    const char *start = *input;
    if (!start || !*start || *start == '-' || *start == '+')
        return false;
    char *end;
    errno = 0;
    const unsigned long number = strtoul(start, &end, base);
    if (errno || end == start || number > limit)
        return false;
    *input = end;
    *value = (unsigned)number;
    return true;
}

static bool read_directions(vf3_port_move_row *row, const char *sequence, unsigned window)
{
    if (!strcmp(sequence, "-"))
        return window == 0;
    unsigned count = 0;
    for (;;) {
        unsigned mask;
        if (count == window || !read_number(&sequence, 16, 0xf, &mask))
            return false;
        const unsigned horizontal = VF3_NATIVE_MOVE_LEFT | VF3_NATIVE_MOVE_RIGHT;
        const unsigned depth = VF3_NATIVE_MOVE_BACK | VF3_NATIVE_MOVE_FWD;
        if ((mask & horizontal) == horizontal || (mask & depth) == depth ||
            (count && row->directions[count - 1] == mask))
            return false;
        row->directions[count++] = mask;
        if (*sequence != '/')
            break;
        ++sequence;
    }
    row->command.directions = row->directions;
    row->command.direction_count = count;
    row->command.window = window;
    return !*sequence;
}

static bool read_triplet(const char **field, unsigned *first, unsigned *second, unsigned *third)
{
    if (!read_number(field, 10, INT_MAX, first) || **field != ':')
        return false;
    ++*field;
    if (!read_number(field, 10, INT_MAX, second) || **field != ':')
        return false;
    ++*field;
    return read_number(field, 10, INT_MAX, third);
}

static bool read_hit_windows(vf3_port_move_row *row, const char *field)
{
    row->command.extra_hits = row->hits;
    for (;;) {
        unsigned first, end, damage;
        if (row->command.extra_hit_count == VF3_NATIVE_PREVIEW_EXTRA_HITS ||
            !read_triplet(&field, &first, &end, &damage))
            return false;
        row->hits[row->command.extra_hit_count++] = (vf3_native_hit_window){first, end, (int)damage};
        if (*field != '/')
            return !*field;
        ++field;
    }
}

static bool read_throw_damage(vf3_port_move_row *row, const char *field)
{
    row->command.throw_damage = row->throw_damage;
    for (;;) {
        unsigned delay, damage;
        if (row->command.throw_damage_count == VF3_NATIVE_PREVIEW_EXTRA_HITS ||
            !read_number(&field, 10, INT_MAX, &delay) || *field++ != ':' ||
            !read_number(&field, 10, INT_MAX, &damage))
            return false;
        row->throw_damage[row->command.throw_damage_count++] = (vf3_native_throw_damage){delay, (int)damage};
        if (*field != '/')
            return !*field;
        ++field;
    }
}

static bool read_move_options(vf3_port_move_row *row, const MtFile *motions)
{
    vf3_native_preview_command *command = &row->command;
    for (const char *field = strtok(NULL, " \t\r\n"); field; field = strtok(NULL, " \t\r\n")) {
        if (!strncmp(field, "id=", 3) && !command->id) {
            field += 3;
            if (!read_number(&field, 10, INT_MAX, &command->id) || *field || !command->id)
                return false;
        } else if (!strncmp(field, "chain=", 6) && !command->chain_from) {
            field += 6;
            if (!read_triplet(&field, &command->chain_from, &command->chain_first,
                              &command->chain_end) || *field || !command->chain_from)
                return false;
        } else if (!strncmp(field, "hits=", 5) && !command->extra_hit_count) {
            if (!read_hit_windows(row, field + 5))
                return false;
        } else if (!strncmp(field, "damage_at=", 10) && !command->throw_damage_count) {
            if (!read_throw_damage(row, field + 10))
                return false;
        } else if (!strncmp(field, "escape=", 7) && !command->escape_window) {
            field += 7;
            if (!read_number(&field, 10, INT_MAX, &command->escape_window) ||
                *field || !command->escape_window)
                return false;
        } else if (!strncmp(field, "victim=", 7) && !command->throw_reaction) {
            unsigned clip;
            field += 7;
            if (!read_number(&field, 10, UINT16_MAX, &clip) || *field ||
                vf3_native_move_motion_load(&row->victim, motions, (uint16_t)clip, 1) != 0)
                return false;
            row->victim.impact_frame = 0;
            command->throw_reaction = &row->victim;
            command->throw_reaction_ticks = row->victim.stream.cycle;
        } else {
            return false;
        }
    }
    return vf3_native_preview_command_valid(command);
}

static bool read_row(vf3_port_move_row *row, char *first, const MtFile *motions,
                     const vf3_native_motion_bank *bank)
{
    enum { SIDE, TRIGGER, ACTION, WINDOW, FIRST, END, DURATION, DAMAGE, COUNTER, CLIP, IMPACT, FIELD_COUNT };
    static const unsigned limits[FIELD_COUNT] = {
        2, VF3_NATIVE_ACTION_THROW, VF3_NATIVE_ACTION_THROW, VF3_NATIVE_PREVIEW_DIRECTION_WINDOW,
        INT_MAX, INT_MAX, INT_MAX, INT_MAX / 2, 1, UINT16_MAX, UINT16_MAX
    };
    unsigned fields[FIELD_COUNT] = {0};
    const char *field = first;
    bool authored = false;
    for (unsigned i = 0; i < FIELD_COUNT; ++i) {
        if (i == FIRST && field && !strncmp(field, "clip=", 5)) {
            field += 5;
            if (!read_number(&field, 10, UINT16_MAX, &fields[CLIP]) || *field || !fields[CLIP])
                return false;
            field = strtok(NULL, " \t\r\n");
            authored = true;
            break;
        }
        if (!read_number(&field, 10, limits[i], &fields[i]) || *field)
            return false;
        field = strtok(NULL, " \t\r\n");
    }
    if (!field || !read_directions(row, field, fields[WINDOW]) ||
        !fields[SIDE] || !fields[TRIGGER] || !fields[ACTION])
        return false;
    const uint16_t clip = (uint16_t)fields[CLIP];
    if (authored) {
        if (fields[ACTION] == VF3_NATIVE_ACTION_THROW ||
            vf3_native_move_motion_load_authored(&row->motion, &row->strike, motions, clip,
                bank->mothead, bank->mothead_size) != 0)
            return false;
    } else {
        const uint16_t impact = (uint16_t)fields[IMPACT];
        if ((clip == 0) != (impact == 0) ||
            (clip && vf3_native_move_motion_load(&row->motion, motions, clip, impact) != 0))
            return false;
        row->strike = (vf3_native_strike){
            .first = fields[FIRST], .end = fields[END], .duration = fields[DURATION],
            .damage = (int)fields[DAMAGE], .counter_vulnerable = fields[COUNTER] != 0
        };
    }
    row->side = fields[SIDE] - 1;
    row->command.trigger = (vf3_native_action)fields[TRIGGER];
    row->command.action = (vf3_native_action)fields[ACTION];
    row->command.strike = &row->strike;
    row->command.motion = clip ? &row->motion : NULL;
    return read_move_options(row, motions);
}

void vf3_port_moves_free(vf3_port_moves *moves)
{
    free(moves->commands[0]);
    free(moves->commands[1]);
    while (moves->rows) {
        vf3_port_move_row *row = moves->rows;
        moves->rows = row->next;
        free(row);
    }
    *moves = (vf3_port_moves){0};
}

bool vf3_port_moves_load(vf3_port_moves *moves, vf3_native_fight *fight,
                         const MtFile *motions, const vf3_native_motion_bank *bank, const char *path)
{
    FILE *file = fopen(path, "rb");
    if (!file) {
        fprintf(stderr, "vf3port: cannot open move repertoire %s\n", path);
        return false;
    }
    unsigned count[2] = {0};
    unsigned line_number = 0;
    char line[512];
    bool valid = true;
    vf3_port_move_row **tail = &moves->rows;
    while (fgets(line, sizeof line, file)) {
        ++line_number;
        if (!strchr(line, '\n') && !feof(file)) {
            valid = false;
            break;
        }
        char *comment = strchr(line, '#');
        if (comment)
            *comment = '\0';
        char *field = strtok(line, " \t\r\n");
        if (!field)
            continue;
        vf3_port_move_row *row = calloc(1, sizeof *row);
        if (!row || !read_row(row, field, motions, bank) || count[row->side] == UINT_MAX) {
            free(row);
            valid = false;
            break;
        }
        ++count[row->side];
        row->line = line_number;
        *tail = row;
        tail = &row->next;
    }
    const bool read_all = valid && !ferror(file);
    fclose(file);
    if (!read_all) {
        fprintf(stderr, "vf3port: invalid move repertoire %s at line %u\n", path, line_number);
        return false;
    }
    for (const vf3_port_move_row *row = moves->rows; row; row = row->next) {
        const unsigned parent_id = row->command.chain_from;
        const unsigned id = row->command.id;
        if (!id && !parent_id)
            continue;
        const vf3_port_move_row *parent = NULL;
        for (const vf3_port_move_row *other = moves->rows; other; other = other->next) {
            if (row->side != other->side)
                continue;
            if (id && other != row && other->command.id == id) {
                fprintf(stderr, "vf3port: duplicate move id %u in %s at line %u\n", id, path, row->line);
                return false;
            }
            if (parent_id && other->command.id == parent_id)
                parent = other;
        }
        if (parent_id && (!parent || row->command.chain_end > parent->strike.duration)) {
            fprintf(stderr, "vf3port: invalid move chain in %s at line %u\n", path, row->line);
            return false;
        }
    }
    for (unsigned side = 0; side < 2; ++side) {
        if (!count[side])
            continue;
        moves->commands[side] = calloc(count[side], sizeof *moves->commands[side]);
        if (!moves->commands[side]) {
            fprintf(stderr, "vf3port: cannot allocate move commands for %s\n", path);
            return false;
        }
    }
    unsigned index[2] = {0};
    for (const vf3_port_move_row *row = moves->rows; row; row = row->next)
        moves->commands[row->side][index[row->side]++] = row->command;
    fight->player.preview_commands = moves->commands[0];
    fight->player.preview_command_count = count[0];
    fight->cpu.preview_commands = moves->commands[1];
    fight->cpu.preview_command_count = count[1];
    return true;
}
