// flappy_bird.c
#include "flappy_bird.h"
#include "../../system.h"
#include "../page.h"
#include "../statusbar/statusbar.h"
#include "flappy_bird_view.h"
#include <stdio.h>

static flappy_bird_t flappy_bird;

/* ↓↓↓按键事件回调 */
static key_event_cb_t key_cbs;

static void key_any_cb(key_btn_event_t e) { (void)e; }

static bool handle_pause_menu_navigation(key_btn_event_t e, int dir) {
  flappy_bird_view_t *view = flappy_bird.flappy_bird_view;
  if (!view || !view->pause_menu_visible) {
    return false;
  }
  if (e == KEY_BTN_EVENT_PRESS_DOWN) {
    flappy_bird_view_pause_menu_next(view, dir);
  }
  return true;
}

static void key_up_cb(key_btn_event_t e) {
  key_any_cb(e);
  flappy_bird_view_t *view = flappy_bird.flappy_bird_view;
  if (!view) {
    return;
  }
  if (handle_pause_menu_navigation(e, -1)) {
    return;
  }
  if (e == KEY_BTN_EVENT_PRESS_DOWN) {
    flappy_bird_view_flap(view);
  }
}
static void key_down_cb(key_btn_event_t e) {
  key_any_cb(e);
  flappy_bird_view_t *view = flappy_bird.flappy_bird_view;
  if (!view) {
    return;
  }
  if (handle_pause_menu_navigation(e, 1)) {
    return;
  }
}

static void key_left_cb(key_btn_event_t e) {
  key_any_cb(e);
  flappy_bird_view_t *view = flappy_bird.flappy_bird_view;
  if (!view) {
    return;
  }
  if (handle_pause_menu_navigation(e, -1)) {
    return;
  }
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    break;
  default:
    break;
  }
}

static void key_right_cb(key_btn_event_t e) {
  key_any_cb(e);
  flappy_bird_view_t *view = flappy_bird.flappy_bird_view;
  if (!view) {
    return;
  }
  if (handle_pause_menu_navigation(e, 1)) {
    return;
  }
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    break;
  default:
    break;
  }
}

static void key_onoff_cb(key_btn_event_t e) {
  key_any_cb(e);
  flappy_bird_view_t *view = flappy_bird.flappy_bird_view;
  if (!view) {
    return;
  }
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    if (view->pause_menu_visible == true) {
      bool exit_game = flappy_bird_view_pause_menu_confirm(view);
      if (exit_game) {
        page_back();
      }
    } else {
      flappy_bird_view_show_pause_menu(view);
    }
    break;
  case KEY_BTN_EVENT_PRESS_DOWN:
  
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    // page_back();
    break;
  case KEY_BTN_EVENT_LONG_PRESS:
    // app_floating_menu_open();
    break;
  default:
    break;
  }
}

static void key_take_cb(key_btn_event_t e) {
  key_any_cb(e);
  flappy_bird_view_t *view = flappy_bird.flappy_bird_view;
  if (!view) {
    return;
  }
  if (view->pause_menu_visible) {
    if (e == KEY_BTN_EVENT_CLICK) {
      bool exit_game = flappy_bird_view_pause_menu_confirm(view);
      if (exit_game) {
        page_back();
      }
    }
    return;
  }
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    flappy_bird_view_flap(view);
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    // page_back();
    break;
  case KEY_BTN_EVENT_LONG_PRESS:
    // app_floating_menu_open();
    break;
  default:
    break;
  }
}

static void key_event_init() {
  key_cbs.key_up_cb = key_up_cb;
  key_cbs.key_down_cb = key_down_cb;
  key_cbs.key_left_cb = key_left_cb;
  key_cbs.key_right_cb = key_right_cb;
  key_cbs.key_onoff_cb = key_onoff_cb;
  key_cbs.key_take_cb = key_take_cb;
  page_set_key_event_cb_normal(&key_cbs);
}

static void key_event_deinit() { page_set_key_event_cb_normal(NULL); }

static void on_custom_attr_config(page_base_t *self) {
  page_set_custom_cache_enable(self, false);
  page_set_custom_load_anim_type(self, LOAD_ANIM_NONE, 0,
                                 lv_anim_path_step);
}

/* Page load */
static void on_view_load(page_base_t *self) {
  flappy_bird.flappy_bird_view = flappy_bird_view_create(self->root);
  statusbar_appear(false);
  printf("flappy_bird，加载:page:%p,view%p\n", self,
         flappy_bird.flappy_bird_view);
}

/* Page load complete */
static void on_view_did_load(page_base_t *self) {}

/* Page will be displayed soon  */
static void on_view_will_appear(page_base_t *self) {}

/* The page is displayed  */
static void on_view_did_appear(page_base_t *self) {
  key_event_init();
  system_set_ai_chat_state(AI_CHAT_STATE_GAME_MODE);
  if (flappy_bird.flappy_bird_view) {
    lv_timer_resume(flappy_bird.flappy_bird_view->game_timer);
  }
}

/* Page is about to disappear */
static void on_view_will_disappear(page_base_t *self) { key_event_deinit(); }

/* Page disappeared complete  */
static void on_view_did_disappear(page_base_t *self) {
  system_set_ai_chat_state(AI_CHAT_STATE_IDLE);
  if (flappy_bird.flappy_bird_view->high_score >
      system_get_preference_int(FLAPPY_BIRD_HIGH_SCORE_KEY, 0)) {
    system_set_preference_int(FLAPPY_BIRD_HIGH_SCORE_KEY,
                              flappy_bird.flappy_bird_view->high_score);
  }
}

/* Page uninstall complete  */
static void on_view_did_unload(page_base_t *self) {
  flappy_bird_view_delete(flappy_bird.flappy_bird_view);
  flappy_bird.flappy_bird_view = NULL;
  printf("Flappy Bird页，卸载:page:%p,view%p\n", self,
         flappy_bird.flappy_bird_view);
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

page_vtable_t *flappy_bird_create(const char *name) {
  flappy_bird.page_param = &page_param;
  flappy_bird.name = name;

  return &page_param;
}
