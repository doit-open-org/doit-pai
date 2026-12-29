#include "brick_breaker.h"
#include "../../system.h"
#include "../page.h"
#include "../statusbar/statusbar.h"
#include "brick_breaker_view.h"
#include <stdio.h>

static brick_breaker_t brick_breaker;
static key_event_cb_t key_cbs;

static void key_any_cb(key_btn_event_t e) { (void)e; }

static void ensure_game_can_continue(void) {
  if (!brick_breaker.view) {
    return;
  }
  if (brick_breaker.view->state == BRICK_BREAKER_STATE_GAME_OVER ||
      brick_breaker.view->state == BRICK_BREAKER_STATE_READY) {
    brick_breaker_view_start_game(brick_breaker.view);
  }
}

static void key_up_cb(key_btn_event_t e) {
  key_any_cb(e);
  if (!brick_breaker.view) {
    return;
  }
  if (brick_breaker_view_is_help_visible(brick_breaker.view)) {
    if (e == KEY_BTN_EVENT_PRESS_DOWN) {
      brick_breaker.view->help_scroll_dir = -1;
      brick_breaker.view->help_scrolling = true;
      lv_timer_resume(brick_breaker.view->help_scroll_timer);
    } else if (e == KEY_BTN_EVENT_PRESS_UP) {
      brick_breaker.view->help_scrolling = false;
      lv_timer_pause(brick_breaker.view->help_scroll_timer);
    }
    return;
  }
  if (brick_breaker.view->pause_menu_visible && e == KEY_BTN_EVENT_PRESS_DOWN) {
    brick_breaker_view_pause_menu_next(brick_breaker.view, -1);
    return;
  }
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    ensure_game_can_continue();
    if (system_get_device_type() == SYSTEM_DEVICE_TYPE_GEN_5) {
      brick_breaker_view_set_move_left(brick_breaker.view, true);
    }
    break;
  case KEY_BTN_EVENT_PRESS_UP:
    if (system_get_device_type() == SYSTEM_DEVICE_TYPE_GEN_5) {
      brick_breaker_view_set_move_left(brick_breaker.view, false);
    }
    break;
  default:
    break;
  }
}

static void key_down_cb(key_btn_event_t e) {
  key_any_cb(e);
  if (!brick_breaker.view) {
    return;
  }
  if (brick_breaker_view_is_help_visible(brick_breaker.view)) {
    if (e == KEY_BTN_EVENT_PRESS_DOWN) {
      brick_breaker.view->help_scroll_dir = 1;
      brick_breaker.view->help_scrolling = true;
      lv_timer_resume(brick_breaker.view->help_scroll_timer);
    } else if (e == KEY_BTN_EVENT_PRESS_UP) {
      brick_breaker.view->help_scrolling = false;
      lv_timer_pause(brick_breaker.view->help_scroll_timer);
    }
    return;
  }
  if (brick_breaker.view->pause_menu_visible && e == KEY_BTN_EVENT_PRESS_DOWN) {
    brick_breaker_view_pause_menu_next(brick_breaker.view, 1);
    return;
  }
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    ensure_game_can_continue();
    if (system_get_device_type() == SYSTEM_DEVICE_TYPE_GEN_5) {
      brick_breaker_view_set_move_right(brick_breaker.view, true);
    }
    break;
  case KEY_BTN_EVENT_PRESS_UP:
    if (system_get_device_type() == SYSTEM_DEVICE_TYPE_GEN_5) {
      brick_breaker_view_set_move_right(brick_breaker.view, false);
    }
    break;
  default:
    break;
  }
}

static void key_left_cb(key_btn_event_t e) {
  key_any_cb(e);
  if (!brick_breaker.view) {
    return;
  }
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    ensure_game_can_continue();
    brick_breaker_view_set_move_left(brick_breaker.view, true);
    break;
  case KEY_BTN_EVENT_PRESS_UP:
    brick_breaker_view_set_move_left(brick_breaker.view, false);
    break;
  default:
    break;
  }
}

static void key_right_cb(key_btn_event_t e) {
  key_any_cb(e);
  if (!brick_breaker.view) {
    return;
  }
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    ensure_game_can_continue();
    brick_breaker_view_set_move_right(brick_breaker.view, true);
    break;
  case KEY_BTN_EVENT_PRESS_UP:
    brick_breaker_view_set_move_right(brick_breaker.view, false);
    break;
  default:
    break;
  }
}

static void key_onoff_cb(key_btn_event_t e) {
  key_any_cb(e);
  if (!brick_breaker.view) {
    return;
  }
  if (brick_breaker_view_is_help_visible(brick_breaker.view)) {
    if (e == KEY_BTN_EVENT_CLICK) {
      brick_breaker_view_hide_help(brick_breaker.view);
    }
    return;
  }
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    if (brick_breaker.view->state == BRICK_BREAKER_STATE_PLAYING) {
      brick_breaker_view_pause_game(brick_breaker.view);
    }
    if (brick_breaker.view->pause_menu_visible) {
      bool exit_game =
          brick_breaker_view_pause_menu_confirm(brick_breaker.view);
      if (exit_game) {
        page_back();
      }
    } else {
      brick_breaker_view_show_pause_menu(brick_breaker.view);
    }
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    break;
  case KEY_BTN_EVENT_LONG_PRESS:
    break;
  default:
    break;
  }
}

static void key_take_cb(key_btn_event_t e) {
  key_any_cb(e);
  if (!brick_breaker.view) {
    return;
  }
  if (brick_breaker_view_is_help_visible(brick_breaker.view)) {
    if (e == KEY_BTN_EVENT_CLICK) {
      brick_breaker_view_hide_help(brick_breaker.view);
    }
    return;
  }
  if (brick_breaker.view->pause_menu_visible) {
    if (e == KEY_BTN_EVENT_CLICK) {
      bool exit_game =
          brick_breaker_view_pause_menu_confirm(brick_breaker.view);
      if (exit_game) {
        page_back();
      }
    }
    return;
  }
  switch (e) {
  case KEY_BTN_EVENT_CLICK: {
    brick_breaker_view_toggle_pause(brick_breaker.view);
    break;
  }
  case KEY_BTN_EVENT_PRESS_DOWN:

    break;
  case KEY_BTN_EVENT_PRESS_UP:
    brick_breaker_view_set_speed_multiplier(brick_breaker.view, 1.0f);
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    break;
  case KEY_BTN_EVENT_LONG_PRESS:
    brick_breaker_view_set_speed_multiplier(brick_breaker.view, 2.0f);
    break;
  default:
    break;
  }
}

static void key_event_init(void) {
  key_cbs.key_up_cb = key_up_cb;
  key_cbs.key_down_cb = key_down_cb;
  key_cbs.key_left_cb = key_left_cb;
  key_cbs.key_right_cb = key_right_cb;
  key_cbs.key_onoff_cb = key_onoff_cb;
  key_cbs.key_take_cb = key_take_cb;
  page_set_key_event_cb_normal(&key_cbs);
}

static void key_event_deinit(void) { page_set_key_event_cb_normal(NULL); }

static void on_custom_attr_config(page_base_t *self) {
  page_set_custom_cache_enable(self, false);
  page_set_custom_load_anim_type(self, LOAD_ANIM_NONE, 0,
                                 lv_anim_path_step);
}

static void on_view_load(page_base_t *self) {
  brick_breaker.view = brick_breaker_view_create(self->root);
  statusbar_appear(false);
  printf("brick_breaker页面，加载:page:%p, view:%p\n", self,
         brick_breaker.view);
}

static void on_view_did_load(page_base_t *self) { (void)self; }

static void on_view_will_appear(page_base_t *self) { (void)self; }

static void on_view_did_appear(page_base_t *self) {
  (void)self;
  key_event_init();
  system_set_ai_chat_state(AI_CHAT_STATE_GAME_MODE);
  if (brick_breaker.view) {
    brick_breaker_view_start_game(brick_breaker.view);
  }
}

static void on_view_will_disappear(page_base_t *self) {
  (void)self;
  key_event_deinit();
  if (brick_breaker.view->high_score >
      system_get_preference_int(BRICK_BREAKER_HIGH_SCORE_KEY, 0)) {
    system_set_preference_int(BRICK_BREAKER_HIGH_SCORE_KEY,
                              brick_breaker.view->high_score);
  }
}

static void on_view_did_disappear(page_base_t *self) {
  (void)self;
  system_set_ai_chat_state(AI_CHAT_STATE_IDLE);
}

static void on_view_did_unload(page_base_t *self) {
  (void)self;
  brick_breaker_view_delete(brick_breaker.view);
  brick_breaker.view = NULL;
  printf("brick_breaker页面，卸载:page:%p\n", self);
}

static page_vtable_t page_param = {
    .on_custom_attr_config = on_custom_attr_config,
    .on_view_load = on_view_load,
    .on_view_did_load = on_view_did_load,
    .on_view_will_appear = on_view_will_appear,
    .on_view_did_appear = on_view_did_appear,
    .on_view_will_disappear = on_view_will_disappear,
    .on_view_did_disappear = on_view_did_disappear,
    .on_view_did_unload = on_view_did_unload,
};

page_vtable_t *brick_breaker_create(const char *name) {
  brick_breaker.page_param = &page_param;
  brick_breaker.name = name;
  return &page_param;
}
