/* Training: the choice of fighters and stage (0x0C09B36C), the page behind
 * START (0x0C097AA4) and what the fight then counts (0x0C07BA28). */
#ifndef VF3_NATIVE_TRAINING_H
#define VF3_NATIVE_TRAINING_H

#include <stdbool.h>
#include <stdint.h>

enum { VF3_TRAIN_FACES = 12, VF3_TRAIN_DURAL = 9, VF3_TRAIN_ALTERNATE = 13, VF3_TRAIN_WAIT = 32 };

typedef enum { VF3_TRAIN_PLAYER, VF3_TRAIN_COM, VF3_TRAIN_STAGE, VF3_TRAIN_CHOSEN } vf3_training_page;

typedef struct {
    vf3_training_page page;
    uint8_t row, column;  /* two rows of six; the first stages are seven */
    uint8_t code;         /* how far into down, up, right, left and START */
    uint8_t wait;         /* fields until the page takes input */
    uint8_t costume[2];   /* 0 to 12, and the same again for the other suit */
    uint8_t stage;
} vf3_training_choice;

typedef enum { VF3_TRAIN_GO_ON, VF3_TRAIN_LEAVE, VF3_TRAIN_START } vf3_training_result;

void vf3_training_open(vf3_training_choice *choice);
/* One field, with the inputs of fight.h.  The page is VF3_TRAIN_CHOSEN for the
 * last VF3_TRAIN_WAIT fields before VF3_TRAIN_START. */
vf3_training_result vf3_training_choose(vf3_training_choice *choice, uint32_t held, uint32_t pressed);

/* The lines of the page behind START. */
enum { VF3_TRAIN_COMMANDS, VF3_TRAIN_LEVEL, VF3_TRAIN_ATTACK, VF3_TRAIN_FREQUENCY, VF3_TRAIN_LINES };
enum { VF3_TRAIN_LEVEL_AUTO = 10, VF3_TRAIN_LEVELS, VF3_TRAIN_ATTACKS = 12, VF3_TRAIN_FREQUENCIES = 5 };
enum { VF3_TRAIN_INPUTS = 16 };

typedef struct {
    uint8_t pad;      /* of retail_fight.h */
    uint32_t fields;  /* held for */
} vf3_training_input;

typedef struct {
    uint8_t line;
    bool commands;     /* show what the player enters */
    uint8_t level;     /* 0 repeats one attack; 1 to 9; then by itself */
    uint8_t attack, frequency;
    uint8_t reached;   /* the level it has found by itself, from 0 */
    uint16_t damage[2], most[2]; /* of a combination, by each side */
    vf3_training_input inputs[VF3_TRAIN_INPUTS]; /* the last one first */
} vf3_training;

void vf3_training_begin(vf3_training *training);
/* The lines that can be reached: a level of its own has no attack to choose. */
unsigned vf3_training_lines(const vf3_training *training);
/* True when the opponent has to start over with what was changed. */
bool vf3_training_change(vf3_training *training, uint32_t pressed);
/* One field of the fight. */
void vf3_training_count(vf3_training *training, uint8_t pad, const uint16_t damage[2]);

#endif
