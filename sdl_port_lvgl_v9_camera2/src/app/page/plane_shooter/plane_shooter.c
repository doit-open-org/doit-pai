#include "plane_shooter.h"
#include "../../system.h"
#include "../page.h"
#include "../statusbar/statusbar.h"
#include "plane_shooter_view.h"
#include <stdio.h>

static plane_shooter_t plane_shooter;
static key_event_cb_t key_cbs;

static void key_any_cb(key_btn_event_t e) { (void)e; }

static void ensure_game_can_continue(void) {
  if (!plane_shooter.view) {
    return;
  }
  if (plane_shooter.view->state == PLANE_SHOOTER_STATE_GAME_OVER ||
      plane_shooter.view->state == PLANE_SHOOTER_STATE_READY) {
    plane_shooter_view_toggle_pause(plane_shooter.view);
  }
}

static void key_up_cb(key_btn_event_t e) {
  key_any_cb(e);
  if (!plane_shooter.view) {
    return;
  }
  if (plane_shooter_view_is_help_visible(plane_shooter.view)) {
    if (e == KEY_BTN_EVENT_PRESS_DOWN) {
      plane_shooter.view->help_scroll_dir = -1;
      plane_shooter.view->help_scrolling = true;
      lv_timer_resume(plane_shooter.view->help_scroll_timer);
    } else if (e == KEY_BTN_EVENT_PRESS_UP) {
      plane_shooter.view->help_scrolling = false;
      lv_timer_pause(plane_shooter.view->help_scroll_timer);
    }
    return;
  }
  if (plane_shooter.view->pause_menu_visible && e == KEY_BTN_EVENT_PRESS_DOWN) {
    plane_shooter_view_pause_menu_next(plane_shooter.view, -1);
    return;
  }
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    ensure_game_can_continue();
    plane_shooter_view_set_move_up(plane_shooter.view, true);
    break;
  case KEY_BTN_EVENT_PRESS_UP:
    plane_shooter_view_set_move_up(plane_shooter.view, false);
    break;
  default:
    break;
  }
}

static void key_down_cb(key_btn_event_t e) {
  key_any_cb(e);
  if (!plane_shooter.view) {
    return;
  }
  if (plane_shooter_view_is_help_visible(plane_shooter.view)) {
    if (e == KEY_BTN_EVENT_PRESS_DOWN) {
      plane_shooter.view->help_scroll_dir = 1;
      plane_shooter.view->help_scrolling = true;
      lv_timer_resume(plane_shooter.view->help_scroll_timer);
    } else if (e == KEY_BTN_EVENT_PRESS_UP) {
      plane_shooter.view->help_scrolling = false;
      lv_timer_pause(plane_shooter.view->help_scroll_timer);
    }
    return;
  }
  if (plane_shooter.view->pause_menu_visible && e == KEY_BTN_EVENT_PRESS_DOWN) {
    plane_shooter_view_pause_menu_next(plane_shooter.view, 1);
    return;
  }
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    ensure_game_can_continue();
    plane_shooter_view_set_move_down(plane_shooter.view, true);
    break;
  case KEY_BTN_EVENT_PRESS_UP:
    plane_shooter_view_set_move_down(plane_shooter.view, false);
    break;
  default:
    break;
  }
}

static void key_onoff_cb(key_btn_event_t e) {
  key_any_cb(e);
  if (!plane_shooter.view) {
    return;
  }
  if (plane_shooter_view_is_help_visible(plane_shooter.view)) {
    if (e == KEY_BTN_EVENT_CLICK) {
      plane_shooter_view_hide_help(plane_shooter.view);
    }
    return;
  }
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    if (plane_shooter.view->state == PLANE_SHOOTER_STATE_PLAYING) {
      plane_shooter_view_pause_game(plane_shooter.view);
    }
    if (plane_shooter.view->pause_menu_visible == true) {
      bool exit_game =
          plane_shooter_view_pause_menu_confirm(plane_shooter.view);
      if (exit_game) {
        page_back();
      }
    } else {
      plane_shooter_view_show_pause_menu(plane_shooter.view);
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
  if (!plane_shooter.view) {
    return;
  }
  if (plane_shooter_view_is_help_visible(plane_shooter.view)) {
    if (e == KEY_BTN_EVENT_CLICK) {
      plane_shooter_view_hide_help(plane_shooter.view);
    }
    return;
  }
  if (plane_shooter.view->pause_menu_visible) {
    if (e == KEY_BTN_EVENT_CLICK) {
      bool exit_game =
          plane_shooter_view_pause_menu_confirm(plane_shooter.view);
      if (exit_game) {
        page_back();
      }
    }
    return;
  }
  switch (e) {
  case KEY_BTN_EVENT_CLICK: {
    plane_shooter_view_toggle_pause(plane_shooter.view);
    break;
  }
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    break;
  case KEY_BTN_EVENT_LONG_PRESS:
    break;
  default:
    break;
  }
}

static void key_left_cb(key_btn_event_t e) {
  key_any_cb(e);
  if (!plane_shooter.view) {
    return;
  }

  if (plane_shooter.view->pause_menu_visible && e == KEY_BTN_EVENT_PRESS_DOWN) {
    plane_shooter_view_pause_menu_next(plane_shooter.view, -1);
    return;
  }
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    ensure_game_can_continue();
    plane_shooter_view_set_move_left(plane_shooter.view, true);
    break;
  case KEY_BTN_EVENT_PRESS_UP:
    plane_shooter_view_set_move_left(plane_shooter.view, false);
    break;
  default:
    break;
  }
}

static void key_right_cb(key_btn_event_t e) {
  key_any_cb(e);
  if (!plane_shooter.view) {
    return;
  }
  if (plane_shooter.view->pause_menu_visible && e == KEY_BTN_EVENT_PRESS_DOWN) {
    plane_shooter_view_pause_menu_next(plane_shooter.view, 1);
    return;
  }
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    ensure_game_can_continue();
    plane_shooter_view_set_move_right(plane_shooter.view, true);
    break;
  case KEY_BTN_EVENT_PRESS_UP:
    plane_shooter_view_set_move_right(plane_shooter.view, false);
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
  plane_shooter.view = plane_shooter_view_create(self->root);
  statusbar_appear(false);
  printf("plane_shooter页面，加载:page:%p, view:%p\n", self,
         plane_shooter.view);
}

static void on_view_did_load(page_base_t *self) { (void)self; }

static void on_view_will_appear(page_base_t *self) { (void)self; }

static void on_view_did_appear(page_base_t *self) {
  (void)self;
  key_event_init();
  system_set_ai_chat_state(AI_CHAT_STATE_GAME_MODE);
  if (plane_shooter.view) {
    plane_shooter_view_start_game(plane_shooter.view);
  }
}

static void on_view_will_disappear(page_base_t *self) {
  (void)self;
  key_event_deinit();
  if (plane_shooter.view->high_score >
      system_get_preference_int(PLANE_SHOOTER_HIGH_SCORE_KEY, 0)) {
    system_set_preference_int(PLANE_SHOOTER_HIGH_SCORE_KEY,
                              plane_shooter.view->high_score);
  }
}

static void on_view_did_disappear(page_base_t *self) {
  (void)self;
  system_set_ai_chat_state(AI_CHAT_STATE_IDLE);
}

static void on_view_did_unload(page_base_t *self) {
  (void)self;
  plane_shooter_view_delete(plane_shooter.view);
  plane_shooter.view = NULL;
  printf("plane_shooter页面，卸载:page:%p\n", self);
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

page_vtable_t *plane_shooter_create(const char *name) {
  plane_shooter.page_param = &page_param;
  plane_shooter.name = name;
  return &page_param;
}
