#include "sdl_port_event.h"
#include "SDL3/SDL_events.h"
#include "SDL3/SDL_init.h"
#include "SDL3/SDL_keycode.h"
#include <src/core/lv_group.h>
#include <src/core/lv_obj_pos.h>
#include <src/hal/lv_hal_disp.h>
#include <src/misc/lv_area.h>
#include <src/misc/lv_types.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct CurrentEvent {
  bool mouse_pressed;
  float mouse_x;
  float mouse_y;
  uint32_t key;
  bool key_state;
} CurrentEvent;
static CurrentEvent currentEvent;

bool sdl_port_event_get_mouse_state() { return currentEvent.mouse_pressed; }
float sdl_port_event_get_mouse_x() { return currentEvent.mouse_x; }
float sdl_port_event_get_mouse_y() { return currentEvent.mouse_y; }
uint32_t sdl_port_event_get_current_key() {return currentEvent.key;}
bool sdl_port_event_get_current_key_state() { return currentEvent.key_state; }

uint32_t key_convert(uint32_t key){
    switch (key) {
  case SDLK_DOWN:
    key = LV_KEY_DOWN;
    break;
  case SDLK_UP:
    key = LV_KEY_UP;
    break;
  case SDLK_LEFT:
    key = LV_KEY_LEFT;
    break;
  case SDLK_RIGHT:
    key = LV_KEY_RIGHT;
    break;
  case SDLK_HOME:
    key = LV_KEY_HOME;
    break;
  case SDLK_END:
    key = LV_KEY_END;
    break;
  case SDLK_ESCAPE:
    key = LV_KEY_ESC;
    break;
  case SDLK_BACKSPACE:
    key = LV_KEY_BACKSPACE;
    break;
  case SDLK_DELETE:
    key = LV_KEY_DEL;
    break;
  case SDLK_PAGEDOWN:
    key = LV_KEY_NEXT;
    break;
  case SDLK_PAGEUP:
    key = LV_KEY_PREV;
    break;
  }
  return key;
}

void sdl_port_event_loop() {
  SDL_Event event;
  while (SDL_PollEvent(&event)) {
    switch (event.type) {
    case SDL_EVENT_QUIT:
      SDL_Quit();
      exit(0);
      break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
      currentEvent.mouse_pressed = true;
      break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
      currentEvent.mouse_pressed = false;
      break;
    case SDL_EVENT_MOUSE_MOTION:
      currentEvent.mouse_x = event.motion.x;
      currentEvent.mouse_y = event.motion.y;
      break;
    case SDL_EVENT_KEY_DOWN:
      currentEvent.key = key_convert(event.key.key);
      currentEvent.key_state = true;
      break;
    case SDL_EVENT_KEY_UP:
      currentEvent.key = key_convert(event.key.key);
      currentEvent.key_state = false;
      break;
    case SDL_EVENT_FINGER_DOWN:
      currentEvent.mouse_pressed = true;
    break;
    case SDL_EVENT_FINGER_UP:
      currentEvent.mouse_pressed = false;
    break;
    case SDL_EVENT_FINGER_MOTION:
      currentEvent.mouse_x = event.tfinger.x;
      currentEvent.mouse_y = event.tfinger.y;
    break;
    case SDL_EVENT_WINDOW_RESIZED:
      // printf("data1:%d,data2:%d\n",event.window.data1,event.window.data2);
      // lv_display_set_resolution(lv_display_get_default(), event.window.data1, event.window.data2);
      // lv_display_set_physical_resolution(lv_display_get_default(), event.window.data1, event.window.data2);
    break;
    }
  }
}