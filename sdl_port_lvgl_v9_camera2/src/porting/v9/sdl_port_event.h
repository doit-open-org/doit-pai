#ifndef __EVENT__H__
#define __EVENT__H__
#include <stdbool.h>
#include <stdint.h>

bool sdl_port_event_get_mouse_state();
float sdl_port_event_get_mouse_x();
float sdl_port_event_get_mouse_y();
void sdl_port_event_loop();
uint32_t sdl_port_event_get_current_key();
bool sdl_port_event_get_current_key_state();
int32_t sdl_port_event_get_encoder_diff();
bool sdl_port_event_get_encoder_key_state();
float sdl_port_event_get_window_scale_x();
float sdl_port_event_get_window_scale_y();

#endif