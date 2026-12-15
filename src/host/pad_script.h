#ifndef VF3_HOST_PAD_SCRIPT_H
#define VF3_HOST_PAD_SCRIPT_H

#include <stddef.h>
#include <stdint.h>

typedef struct { unsigned first, end; uint16_t pressed; } vf3_pad_range;
typedef struct {
    vf3_pad_range *ranges;
    size_t count, current;
    unsigned poll;
} vf3_pad_script;

/* Lines are START END HEX_MASK; polls are one-based, ranges half-open. */
int vf3_pad_script_load(vf3_pad_script *script, const char *path);
uint16_t vf3_pad_script_buttons(uint16_t buttons, void *context);
void vf3_pad_script_close(vf3_pad_script *script);
#endif
