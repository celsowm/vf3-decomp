#ifndef VF3_NATIVE_PORT_INPUT_H
#define VF3_NATIVE_PORT_INPUT_H
#include <SDL3/SDL.h>
#include <stdint.h>
void vf3_port_input_open(void);
void vf3_port_input_event(const SDL_Event *event);
uint32_t vf3_port_input_read(void);
void vf3_port_input_close(void);
#endif
