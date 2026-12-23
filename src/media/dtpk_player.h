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

#endif
