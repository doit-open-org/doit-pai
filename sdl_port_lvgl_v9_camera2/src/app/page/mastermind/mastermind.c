#include "mastermind.h"
#include "../../system.h"
#include "../page.h"
#include "../statusbar/statusbar.h"
#include "mastermind_view.h"
#include <stdio.h>

static mastermind_t mastermind;
static key_event_cb_t key_cbs;

static void key_any_cb(key_btn_event_t e) { (void)e; }

static bool handle_help_navigation(key_btn_event_t e, int dir) {
  mastermind_view_t *view = mastermind.view;
  if (!view || !view->help_visible) {
    return false;
  }
  if (e == KEY_BTN_EVENT_PRESS_DOWN) {
    if (view->ui.help_panel) {
      int32_t scroll_y = lv_obj_get_scroll_y(view->ui.help_panel);
      if (scroll_y <= 0 && dir < 0) {
        return true;
      }
      if (lv_obj_get_scroll_bottom(view->ui.help_panel) <= 0 && dir > 0) {
        return true;
      }
      view->help_scroll_dir = dir;
      view->help_scrolling = true;
      if (view->help_scroll_timer) {
        lv_timer_resume(view->help_scroll_timer);
      }
    }
  } else if (e == KEY_BTN_EVENT_PRESS_UP) {
    view->help_scrolling = false;
    if (view->help_scroll_timer) {
      lv_timer_pause(view->help_scroll_timer);
    }
  }
  return true;
}

static bool handle_pause_menu_navigation(key_btn_event_t e, int dir) {
  mastermind_view_t *view = mastermind.view;
  if (!view || !view->pause_menu_visible) {
    return false;
  }
  if (e == KEY_BTN_EVENT_PRESS_DOWN || e == KEY_BTN_EVENT_LONG_PRESS) {
    mastermind_view_pause_menu_next(view, dir);
  }
  return true;
}

static bool handle_mode_select_navigation(key_btn_event_t e, int dir) {
  mastermind_view_t *view = mastermind.view;
  if (!view || !view->mode_select_visible) {
    return false;
  }
  if (e == KEY_BTN_EVENT_PRESS_DOWN || e == KEY_BTN_EVENT_LONG_PRESS) {
    mastermind_view_mode_select_next(view, dir);
  }
  return true;
}

static bool handle_mode_select_action(key_btn_event_t e) {
  mastermind_view_t *view = mastermind.view;
  if (!view || !view->mode_select_visible) {
    return false;
  }
  if (e == KEY_BTN_EVENT_CLICK) {
    mastermind_view_mode_select_action(view);
  }
  return true;
}

static void key_up_cb(key_btn_event_t e) {
  key_any_cb(e);
  mastermind_view_t *view = mastermind.view;
  if (!view) {
    return;
  }
  if (handle_help_navigation(e, -1)) {
    return;
  }
  if (handle_pause_menu_navigation(e, -1)) {
    return;
  }
  if (handle_mode_select_navigation(e, -1)) {
    return;
  }
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    mastermind_view_change_color(view, 1);
    break;
  default:
    break;
  }
}

static void key_down_cb(key_btn_event_t e) {
  key_any_cb(e);
  mastermind_view_t *view = mastermind.view;
  if (!view) {
    return;
  }
  if (handle_help_navigation(e, 1)) {
    return;
  }
  if (handle_pause_menu_navigation(e, 1)) {
    return;
  }
  if (handle_mode_select_navigation(e, 1)) {
    return;
  }
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    mastermind_view_change_color(view, -1);
    break;
  default:
    break;
  }
}

static void key_left_cb(key_btn_event_t e) {
  key_any_cb(e);
  mastermind_view_t *view = mastermind.view;
  if (!view) {
    return;
  }
  if (handle_pause_menu_navigation(e, -1)) {
    return;
  }
  if (handle_mode_select_navigation(e, -1)) {
    return;
  }
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    mastermind_view_previous_position(view);
    break;
  default:
    break;
  }
}

static void key_right_cb(key_btn_event_t e) {
  key_any_cb(e);
  mastermind_view_t *view = mastermind.view;
  if (!view) {
    return;
  }
  if (handle_pause_menu_navigation(e, 1)) {
    return;
  }
  if (handle_mode_select_navigation(e, 1)) {
    return;
  }
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    mastermind_view_next_position(view);
    break;
  default:
    break;
  }
}

static void key_onoff_cb(key_btn_event_t e) {
  key_any_cb(e);
  mastermind_view_t *view = mastermind.view;
  if (!view) {
    return;
  }
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    if (view->help_visible == true) {
      view->help_visible = false;
      lv_obj_add_flag(view->ui.help_layer, LV_OBJ_FLAG_HIDDEN);
    } else if (view->mode_select_visible == true) {
      if (handle_mode_select_action(e)) {
        return;
      }
    } else if (view->pause_menu_visible == true) {
      bool exit_game = mastermind_view_pause_menu_confirm(view);
      if (exit_game) {
        page_back();
      }
    } else {
      mastermind_view_show_pause_menu(view);
    }
    break;
  default:
    break;
  }
}

static void key_take_cb(key_btn_event_t e) {
  key_any_cb(e);
  mastermind_view_t *view = mastermind.view;
  if (!view) {
    return;
  }
  if (view->help_visible) {
    if (e == KEY_BTN_EVENT_CLICK) {
      view->help_visible = false;
      lv_obj_add_flag(view->ui.help_layer, LV_OBJ_FLAG_HIDDEN);
    }
    return;
  }
  if (view->mode_select_visible) {
    if (handle_mode_select_action(e)) {
      return;
    }
  }
  if (view->pause_menu_visible) {
    if (e == KEY_BTN_EVENT_CLICK) {
      bool exit_game = mastermind_view_pause_menu_confirm(view);
      if (exit_game) {
        page_back();
      }
    }
    return;
  }
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    if (view->state == MASTERMIND_GAME_WIN ||
        view->state == MASTERMIND_GAME_LOSE) {
      mastermind_view_start_game(view);
    } else {
      mastermind_view_next_position(view);
    }
    break;
  case KEY_BTN_EVENT_LONG_PRESS:
    mastermind_view_submit_guess(view);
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

static void on_view_load(page_base_t *self) {
  mastermind.view = mastermind_view_create(self->root);
  statusbar_appear(false);
  printf("mastermind页面，加载:page:%p, view:%p\n", self, mastermind.view);
}

static void on_view_did_load(page_base_t *self) { (void)self; }

static void on_view_will_appear(page_base_t *self) { (void)self; }

static void on_view_did_appear(page_base_t *self) {
  (void)self;
  key_event_init();
  system_set_ai_chat_state(AI_CHAT_STATE_GAME_MODE);
  if (mastermind.view) {
    mastermind_view_start_game(mastermind.view);
  }
}

static void on_view_will_disappear(page_base_t *self) {
  (void)self;
  key_event_deinit();
}

static void on_view_did_disappear(page_base_t *self) {
  (void)self;
  system_set_ai_chat_state(AI_CHAT_STATE_IDLE);
}

static void on_view_did_unload(page_base_t *self) {
  (void)self;
  mastermind_view_delete(mastermind.view);
  mastermind.view = NULL;
  printf("Mastermind页面，卸载:page:%p\n", self);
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

page_vtable_t *mastermind_create(const char *name) {
  mastermind.page_param = &page_param;
  mastermind.name = name;
  return &page_param;
}
