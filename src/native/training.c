#include "training.h"

#include <string.h>

#include "fight.h"

/* 0x0C1104A0 and 0x0C112228: what stands in each place. */
static const uint8_t faces[2][7] = {{0, 6, 4, 7, 5, 3, 9}, {2, 1, 8, 10, 11, 12, 9}};
static const uint8_t stages[2][7] = {{14, 9, 12, 4, 1, 5, 2}, {7, 11, 8, 6, 15, 13, 4}};

enum { COLUMNS = 6, CODE_DONE = 5 };

void vf3_training_open(vf3_training_choice *choice)
{
    *choice = (vf3_training_choice){.wait = VF3_TRAIN_WAIT, .stage = stages[0][0]};
}

/* Dural has no picture: down, up, right, left, then START. */
static void follow_code(vf3_training_choice *choice, uint32_t pressed)
{
    static const uint32_t code[CODE_DONE] = {VF3_NATIVE_MOVE_FWD, VF3_NATIVE_MOVE_BACK,
        VF3_NATIVE_MOVE_RIGHT, VF3_NATIVE_MOVE_LEFT, VF3_NATIVE_START};
    const uint32_t moves = VF3_NATIVE_MOVE_FWD | VF3_NATIVE_MOVE_BACK | VF3_NATIVE_MOVE_LEFT | VF3_NATIVE_MOVE_RIGHT;
    if (choice->code < CODE_DONE && (pressed & code[choice->code])) ++choice->code;
    else if (pressed & moves) choice->code = (pressed & VF3_NATIVE_MOVE_FWD) != 0;
}

static void move_cursor(vf3_training_choice *choice, uint32_t pressed)
{
    const unsigned columns = COLUMNS + (choice->page == VF3_TRAIN_STAGE && !choice->row);
    if (pressed & VF3_NATIVE_MOVE_LEFT)
        choice->column = (uint8_t)((choice->column + columns - 1u) % columns);
    if (pressed & VF3_NATIVE_MOVE_RIGHT)
        choice->column = (uint8_t)((choice->column + 1u) % columns);
    if (pressed & (VF3_NATIVE_MOVE_FWD | VF3_NATIVE_MOVE_BACK)) {
        choice->row ^= 1u;
        if (choice->row && choice->column >= COLUMNS) choice->column = COLUMNS - 1;
    }
}

vf3_training_result vf3_training_choose(vf3_training_choice *choice, uint32_t held, uint32_t pressed)
{
    if (choice->wait) {
        --choice->wait;
        return VF3_TRAIN_GO_ON;
    }
    if (choice->page == VF3_TRAIN_CHOSEN) return VF3_TRAIN_START;
    move_cursor(choice, pressed);
    follow_code(choice, pressed);
    if (choice->page == VF3_TRAIN_STAGE) {
        choice->stage = stages[choice->row][choice->column];
    } else {
        uint8_t who = choice->code == CODE_DONE ? VF3_TRAIN_DURAL : faces[choice->row][choice->column];
        if (held & VF3_NATIVE_START) who += VF3_TRAIN_ALTERNATE;
        choice->costume[choice->page] = who;
    }
    if (pressed & VF3_NATIVE_PUNCH) {
        /* Nobody meets their own suit. */
        if (choice->page == VF3_TRAIN_COM && choice->costume[0] == choice->costume[1])
            choice->costume[1] = (uint8_t)((choice->costume[1] + VF3_TRAIN_ALTERNATE) % (2 * VF3_TRAIN_ALTERNATE));
        ++choice->page;
    } else if (pressed & VF3_NATIVE_KICK) {
        if (choice->page == VF3_TRAIN_PLAYER) return VF3_TRAIN_LEAVE;
        --choice->page;
    } else {
        return VF3_TRAIN_GO_ON;
    }
    choice->code = 0;
    choice->wait = VF3_TRAIN_WAIT;
    return VF3_TRAIN_GO_ON;
}

void vf3_training_begin(vf3_training *training)
{
    *training = (vf3_training){.commands = true, .frequency = 2};
}

unsigned vf3_training_lines(const vf3_training *training)
{
    return training->level ? VF3_TRAIN_ATTACK : VF3_TRAIN_LINES;
}

bool vf3_training_change(vf3_training *training, uint32_t pressed)
{
    const unsigned lines = vf3_training_lines(training);
    const int down = !!(pressed & VF3_NATIVE_MOVE_FWD) - !!(pressed & VF3_NATIVE_MOVE_BACK);
    const int right = !!(pressed & VF3_NATIVE_MOVE_RIGHT) - !!(pressed & VF3_NATIVE_MOVE_LEFT);
    static const uint8_t count[] = {2, VF3_TRAIN_LEVELS, VF3_TRAIN_ATTACKS, VF3_TRAIN_FREQUENCIES};
    training->line = (uint8_t)((training->line + lines + (unsigned)down) % lines);
    if (!right) return false;
    uint8_t *const values[] = {NULL, &training->level, &training->attack, &training->frequency};
    if (training->line == VF3_TRAIN_COMMANDS) {
        training->commands = !training->commands;
        return false;
    }
    uint8_t *value = values[training->line];
    *value = (uint8_t)((*value + count[training->line] + (unsigned)right) % count[training->line]);
    return training->line == VF3_TRAIN_LEVEL;
}

void vf3_training_count(vf3_training *training, uint8_t pad, const uint16_t damage[2])
{
    for (unsigned side = 0; side < 2; ++side) {
        training->damage[side] = damage[side];
        if (training->most[side] < damage[side]) training->most[side] = damage[side];
    }
    if (training->inputs[0].fields && training->inputs[0].pad == pad) {
        ++training->inputs[0].fields;
        return;
    }
    memmove(training->inputs + 1, training->inputs, sizeof training->inputs - sizeof training->inputs[0]);
    training->inputs[0] = (vf3_training_input){pad, 1};
}
