#ifndef _LV_PORT_SDL_H_
#define _LV_PORT_SDL_H_
#include <stdint.h>

typedef void (*update_callback_t)(uint32_t delta);

void lv_port_sdl_init();
void lv_port_sdl_run_loop(update_callback_t update_callback);

#endif