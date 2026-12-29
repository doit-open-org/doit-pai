#include "sdl_port_event.h"
#include "../../app/page/page.h"
#include "../../app/system.h"
#include "SDL3/SDL_events.h"
#include "SDL3/SDL_init.h"
#include "SDL3/SDL_keycode.h"
#include "SDL3/SDL_timer.h"
#include <src/core/lv_group.h>
#include <src/core/lv_obj_pos.h>
#include <src/display/lv_display.h>
#include <src/misc/lv_area.h>
#include <src/misc/lv_types.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
extern SDL_Window *window;

typedef struct CurrentEvent {
  bool mouse_pressed;
  float mouse_x;
  float mouse_y;
  uint32_t key;
  bool key_state;
  int32_t encoder_diff;
  bool encoder_key_state;
  float window_scale_x;
  float window_scale_y;
} CurrentEvent;
static CurrentEvent currentEvent = {.window_scale_x = 1, .window_scale_y = 1};

bool sdl_port_event_get_mouse_state() { return currentEvent.mouse_pressed; }
float sdl_port_event_get_mouse_x() { return currentEvent.mouse_x; }
float sdl_port_event_get_mouse_y() { return currentEvent.mouse_y; }
uint32_t sdl_port_event_get_current_key() { return currentEvent.key; }
bool sdl_port_event_get_current_key_state() { return currentEvent.key_state; }
int32_t sdl_port_event_get_encoder_diff() {
  if (currentEvent.encoder_diff < 0) {
    currentEvent.encoder_diff += 1;
    return -1;
  }
  if (currentEvent.encoder_diff > 0) {
    currentEvent.encoder_diff -= 1;
    return 1;
  }
  return 0;
}
bool sdl_port_event_get_encoder_key_state() {
  return currentEvent.encoder_key_state;
}
float sdl_port_event_get_window_scale_x() {
  return currentEvent.window_scale_x;
}
float sdl_port_event_get_window_scale_y() {
  return currentEvent.window_scale_y;
}

uint32_t key_convert(uint32_t key) {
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

static uint32_t current_key;
static uint32_t last_key;
static uint32_t last_click_key; // 用于双击检测
static uint64_t key_down_tick;
static uint64_t last_click_tick; // 上次点击的时间戳
  static bool is_key_down = false;
  static bool is_long_press = false;
  static bool is_first_click = false; // 是否是第一次点击

void sdl_port_event_loop() {
  SDL_Event event;
  key_event_cb_t *g_key_cbs = page_get_key_event_cb();
  uint64_t current_tick = SDL_GetTicks();

  while (SDL_PollEvent(&event)) {
    switch (event.type) {
    case SDL_EVENT_QUIT:
      SDL_Quit();
      exit(0);
      break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
      currentEvent.mouse_pressed = true;
      if (event.button.button == 2) {
        currentEvent.encoder_key_state = true;
      }
      break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
      currentEvent.mouse_pressed = false;
      if (event.button.button == 2) {
        currentEvent.encoder_key_state = false;
      }
      break;
    case SDL_EVENT_MOUSE_WHEEL:
      currentEvent.encoder_diff += -event.wheel.y;
      break;
    case SDL_EVENT_MOUSE_MOTION:
      currentEvent.mouse_x = event.motion.x / currentEvent.window_scale_x;
      currentEvent.mouse_y = event.motion.y / currentEvent.window_scale_y;
      break;
    case SDL_EVENT_KEY_DOWN:
      // 立即触发KEY_DOWN事件，确保无延迟
      if (g_key_cbs != NULL) {
        uint32_t converted_key = key_convert(event.key.key);
        if (converted_key == LV_KEY_UP && g_key_cbs->key_up_cb) {
          g_key_cbs->key_up_cb(KEY_BTN_EVENT_PRESS_DOWN);
        } else if (converted_key == LV_KEY_DOWN && g_key_cbs->key_down_cb) {
          g_key_cbs->key_down_cb(KEY_BTN_EVENT_PRESS_DOWN);
        } else if (converted_key == LV_KEY_LEFT && g_key_cbs->key_left_cb) {
          g_key_cbs->key_left_cb(KEY_BTN_EVENT_PRESS_DOWN);
        } else if (converted_key == LV_KEY_RIGHT && g_key_cbs->key_right_cb) {
          g_key_cbs->key_right_cb(KEY_BTN_EVENT_PRESS_DOWN);
        } else if (event.key.key == SDLK_RETURN && g_key_cbs->key_onoff_cb) {
          g_key_cbs->key_onoff_cb(KEY_BTN_EVENT_PRESS_DOWN);
        } else if (event.key.key == SDLK_SPACE && g_key_cbs->key_take_cb) {
          g_key_cbs->key_take_cb(KEY_BTN_EVENT_PRESS_DOWN);
        }
      }

      // 如果是新按键或者之前已经释放了按键，则重新开始计时
      if (current_key != event.key.key || !is_key_down) {
        is_key_down = true;
        currentEvent.key = key_convert(event.key.key);
        currentEvent.key_state = true;
        current_key = event.key.key;
        key_down_tick = current_tick;
        is_long_press = false; // 重置长按状态
        last_key = current_key;
      }
      break;
    case SDL_EVENT_KEY_UP:
      current_tick = SDL_GetTicks();
      is_key_down = false;
      currentEvent.key = key_convert(event.key.key);
      currentEvent.key_state = false;

      // 立即触发KEY_UP事件，确保无延迟
      if (g_key_cbs != NULL) {
        uint32_t converted_key = key_convert(event.key.key);
        if (converted_key == LV_KEY_UP && g_key_cbs->key_up_cb) {
          g_key_cbs->key_up_cb(KEY_BTN_EVENT_PRESS_UP);
        } else if (converted_key == LV_KEY_DOWN && g_key_cbs->key_down_cb) {
          g_key_cbs->key_down_cb(KEY_BTN_EVENT_PRESS_UP);
        } else if (converted_key == LV_KEY_LEFT && g_key_cbs->key_left_cb) {
          g_key_cbs->key_left_cb(KEY_BTN_EVENT_PRESS_UP);
        } else if (converted_key == LV_KEY_RIGHT && g_key_cbs->key_right_cb) {
          g_key_cbs->key_right_cb(KEY_BTN_EVENT_PRESS_UP);
        } else if (event.key.key == SDLK_RETURN && g_key_cbs->key_onoff_cb) {
          g_key_cbs->key_onoff_cb(KEY_BTN_EVENT_PRESS_UP);
        } else if (event.key.key == SDLK_SPACE && g_key_cbs->key_take_cb) {
          g_key_cbs->key_take_cb(KEY_BTN_EVENT_PRESS_UP);
        }
      }

      // 判断是否为长按释放（长按时不触发后续的点击/双击逻辑）
      if (is_long_press) {
        last_key = current_key;
        current_key = 0;
        is_long_press = false;
        is_first_click = false;
        break;
      }

      if (g_key_cbs == NULL || g_key_cbs->key_up_cb == 0 ||
          g_key_cbs->key_down_cb == 0 || g_key_cbs->key_left_cb == 0 ||
          g_key_cbs->key_right_cb == 0 || g_key_cbs->key_onoff_cb == 0 ||
          g_key_cbs->key_take_cb == 0) {
        break;
      }

      // 双击检测
      if (is_first_click && current_key == last_click_key && 
          current_tick - last_click_tick < 500) { // 500ms内的连续点击视为双击
        // 触发双击事件
        if (current_key == SDLK_UP) {
          g_key_cbs->key_up_cb(KEY_BTN_EVENT_DOUBLE_CLICK);
        } else if (current_key == SDLK_DOWN) {
          g_key_cbs->key_down_cb(KEY_BTN_EVENT_DOUBLE_CLICK);
        } else if (current_key == SDLK_LEFT) {
          g_key_cbs->key_left_cb(KEY_BTN_EVENT_DOUBLE_CLICK);
        } else if (current_key == SDLK_RIGHT) {
          g_key_cbs->key_right_cb(KEY_BTN_EVENT_DOUBLE_CLICK);
        } else if (current_key == SDLK_RETURN) {
          g_key_cbs->key_onoff_cb(KEY_BTN_EVENT_DOUBLE_CLICK);
        } else if (current_key == SDLK_SPACE) {
          g_key_cbs->key_take_cb(KEY_BTN_EVENT_DOUBLE_CLICK);
        }
        is_first_click = false;
        last_click_key = 0;
        last_click_tick = 0;
        current_key = 0;
        break;
      }

      // 点击事件判断 - 只有在按下时间较短时才触发点击事件
      if (current_tick - key_down_tick < 2000) { // 按下时间小于2秒认为是点击
        last_key = current_key;
        last_click_key = current_key;
        last_click_tick = current_tick;

        if (!is_first_click) {
          is_first_click = true;
        } else {
          if (current_key == SDLK_UP) {
            g_key_cbs->key_up_cb(KEY_BTN_EVENT_CLICK);
          } else if (current_key == SDLK_DOWN) {
            g_key_cbs->key_down_cb(KEY_BTN_EVENT_CLICK);
          } else if (current_key == SDLK_LEFT) {
            g_key_cbs->key_left_cb(KEY_BTN_EVENT_CLICK);
          } else if (current_key == SDLK_RIGHT) {
            g_key_cbs->key_right_cb(KEY_BTN_EVENT_CLICK);
          } else if (current_key == SDLK_RETURN) {
            g_key_cbs->key_onoff_cb(KEY_BTN_EVENT_CLICK);
          } else if (current_key == SDLK_SPACE) {
            g_key_cbs->key_take_cb(KEY_BTN_EVENT_CLICK);
          }
          is_first_click = false;
        }
      } else {
        is_first_click = false;
      }

      current_key = 0;
      break;
    case SDL_EVENT_FINGER_DOWN:
      currentEvent.mouse_pressed = true;
      break;
    case SDL_EVENT_FINGER_UP:
      currentEvent.mouse_pressed = false;
      break;
    case SDL_EVENT_FINGER_MOTION:
      currentEvent.mouse_x = event.tfinger.x / currentEvent.window_scale_x;
      currentEvent.mouse_y = event.tfinger.y / currentEvent.window_scale_y;
      break;
    case SDL_EVENT_WINDOW_RESIZED:
      currentEvent.window_scale_x = (event.window.data1) / (float)LV_HOR_RES;
      currentEvent.window_scale_y = (event.window.data2) / (float)LV_VER_RES;
      break;
    }
  }

  current_tick = SDL_GetTicks();

  g_key_cbs = page_get_key_event_cb();

  if (is_first_click && current_tick - last_click_tick >= 200) {
    if (g_key_cbs != NULL) {
      if (last_click_key == SDLK_UP && g_key_cbs->key_up_cb) {
        g_key_cbs->key_up_cb(KEY_BTN_EVENT_CLICK);
        is_first_click = false;
      } else if (last_click_key == SDLK_DOWN && g_key_cbs->key_down_cb) {
        g_key_cbs->key_down_cb(KEY_BTN_EVENT_CLICK);
        is_first_click = false;
      } else if (last_click_key == SDLK_LEFT && g_key_cbs->key_left_cb) {
        g_key_cbs->key_left_cb(KEY_BTN_EVENT_CLICK);
        is_first_click = false;
      } else if (last_click_key == SDLK_RIGHT && g_key_cbs->key_right_cb) {
        g_key_cbs->key_right_cb(KEY_BTN_EVENT_CLICK);
        is_first_click = false;
      } else if (last_click_key == SDLK_RETURN && g_key_cbs->key_onoff_cb) {
        g_key_cbs->key_onoff_cb(KEY_BTN_EVENT_CLICK);
        is_first_click = false;
      } else if (last_click_key == SDLK_SPACE && g_key_cbs->key_take_cb) {
        g_key_cbs->key_take_cb(KEY_BTN_EVENT_CLICK);
        is_first_click = false;
      } else {
        // Callback function pointer is NULL, reset to prevent infinite retry
        is_first_click = false;
      }
    } else {
      // Callback structure is NULL, reset to prevent retry
      is_first_click = false;
    }
  }

  if (is_key_down && !is_long_press) {
    if (g_key_cbs == NULL || g_key_cbs->key_up_cb == 0 ||
        g_key_cbs->key_down_cb == 0 || g_key_cbs->key_left_cb == 0 ||
        g_key_cbs->key_right_cb == 0 || g_key_cbs->key_onoff_cb == 0 ||
        g_key_cbs->key_take_cb == 0) {
      return;
    }

    if (current_key == last_key && current_tick - key_down_tick >= 1000) {
      if (current_key == SDLK_UP) {
        g_key_cbs->key_up_cb(KEY_BTN_EVENT_LONG_PRESS);
      } else if (current_key == SDLK_DOWN) {
        g_key_cbs->key_down_cb(KEY_BTN_EVENT_LONG_PRESS);
      } else if (current_key == SDLK_LEFT) {
        g_key_cbs->key_left_cb(KEY_BTN_EVENT_LONG_PRESS);
      } else if (current_key == SDLK_RIGHT) {
        g_key_cbs->key_right_cb(KEY_BTN_EVENT_LONG_PRESS);
      } else if (current_key == SDLK_RETURN) {
        g_key_cbs->key_onoff_cb(KEY_BTN_EVENT_LONG_PRESS);
      } else if (current_key == SDLK_SPACE) {
        g_key_cbs->key_take_cb(KEY_BTN_EVENT_LONG_PRESS);
      }
      is_long_press = true;
      is_first_click = false;
    } else if (current_key != last_key) {
      key_down_tick = current_tick;
      last_key = current_key;
      is_long_press = false;
    }
  }
}