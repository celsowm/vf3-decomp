/* Which music a match plays, read from the game's own tables in 1ST_READ.BIN
 * (`image` is the whole file). The music follows the stage, not the file name:
 * Lion's stage plays BGM_ITO3.BIN, and BGM_LEON.BIN belongs to stage 24. */
#ifndef VF3_STAGE_MUSIC_H
#define VF3_STAGE_MUSIC_H

#include <stddef.h>
#include <stdint.h>

#define VF3_DURAL_MUSIC 33u /* the Dural fight keeps its own, whatever the stage */

/* The name of a file number, or NULL for none. */
const char *vf3_image_file(const uint8_t *image, size_t size, uint32_t number);

/* The sound number a stage plays. */
uint32_t vf3_stage_music(const uint8_t *image, size_t size, uint8_t stage);

/* The bank that holds a sound number, e.g. "BGM_ITO3.BIN", or NULL. */
const char *vf3_music_bank(const uint8_t *image, size_t size, uint32_t number);

#endif
