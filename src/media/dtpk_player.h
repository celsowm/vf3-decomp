#ifndef VF3_DTPK_PLAYER_H
#define VF3_DTPK_PLAYER_H

#include <stddef.h>
#include <stdint.h>

typedef struct dtpk_player DtpkPlayer;

/* Take a private copy of a bank and prepare a pattern-list track. */
DtpkPlayer *dtpk_player_create(const void *data, uint32_t size,
                               uint16_t command, uint8_t variant, uint8_t setup);
void dtpk_player_destroy(DtpkPlayer *player);
void dtpk_player_reset(DtpkPlayer *player);
/* PCM frame of the end-of-track event, or zero for an unbounded/invalid track. */
uint64_t dtpk_player_duration_frames(const DtpkPlayer *player);

/* Render 44,100 Hz signed stereo PCM in left, right order. */
void dtpk_player_render(DtpkPlayer *player, int16_t *stereo, size_t frames);

/* Short sounds: effects and voices from several banks at once. */
enum { DTPK_EFFECT_BANKS = 6 };
typedef struct dtpk_effects DtpkEffects;

DtpkEffects *dtpk_effects_create(void);
void dtpk_effects_destroy(DtpkEffects *effects);
/* Take a copy of a bank into one of the places, whose sounds stop.  The banks
 * share the sound chip's 2 MB.  Returns 0, or -1 for a bad or too large bank;
 * NULL data empties the place. */
int dtpk_effects_bank(DtpkEffects *effects, unsigned place, const void *data, uint32_t size);
/* Start a sound by its command and variant, from the first bank that has it.
 * Returns the number of voices it started. */
unsigned dtpk_effects_play(DtpkEffects *effects, uint16_t command, uint8_t variant);
void dtpk_effects_stop(DtpkEffects *effects);
unsigned dtpk_effects_playing(DtpkEffects *effects);
void dtpk_effects_render(DtpkEffects *effects, int16_t *stereo, size_t frames);

#endif
