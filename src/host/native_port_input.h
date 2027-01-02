#ifndef VF3_NATIVE_PORT_INPUT_H
#define VF3_NATIVE_PORT_INPUT_H
#include <SDL3/SDL.h>
#include <stdint.h>
void vf3_port_input_open(void);
void vf3_port_input_event(const SDL_Event *event);
/* What each of two players holds.  With one person at the machine both are
 * theirs: the keyboard and every pad do the same. */
void vf3_port_input_read(uint32_t players[2]);
unsigned vf3_port_input_pads(void);
void vf3_port_input_close(void);
#endif
