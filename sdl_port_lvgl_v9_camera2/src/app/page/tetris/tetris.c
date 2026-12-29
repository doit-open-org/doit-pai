#include "tetris.h"
#include "../../system.h"
#include "../page.h"
#include "../statusbar/statusbar.h"
#include "tetris_view.h"
#include <stdio.h>

static tetris_t tetris;
static key_event_cb_t key_cbs;

static void key_any_cb(key_btn_event_t e) { (void)e; }

static bool handle_help_navigation(key_btn_event_t e, int dir) {
  tetris_view_t *view = tetris.view;
  if (!view || !view->help_visible) {
    return false;
  }
  if (e == KEY_BTN_EVENT_PRESS_DOWN) {
    if (view->ui.help_panel) {
      int32_t scroll_y = lv_obj_get_scroll_y(view->ui.help_panel);
      if (scroll_y <= 0 && dir < 0) {
        return false;
      }
      if (lv_obj_get_scroll_bottom(view->ui.help_panel) <= 0 && dir > 0) {
        return false;
      }
      view->help_scroll_dir = dir;
      view->help_scrolling = true;
      if (view->help_scroll_timer) {
        lv_timer_resume(view->help_scroll_timer);
      }
      return true;
    }
  } else if (e == KEY_BTN_EVENT_PRESS_UP) {
    view->help_scrolling = false;
    if (view->help_scroll_timer) {
      lv_timer_pause(view->help_scroll_timer);
    }
    return true;
  }
  return false;
}

static bool handle_pause_menu_navigation(key_btn_event_t e, int dir) {
  tetris_view_t *view = tetris.view;
  if (!view || !view->pause_menu_visible) {
    return false;
  }
  if (e == KEY_BTN_EVENT_PRESS_DOWN || e == KEY_BTN_EVENT_LONG_PRESS) {
    tetris_view_pause_menu_next(view, dir);
    return true;
  }
  return false;
}

static void key_up_cb(key_btn_event_t e) {
  key_any_cb(e);
  tetris_view_t *view = tetris.view;
  if (!view) {
    return;
  }
  if (handle_help_navigation(e, -1)) {
    return;
  }
  if (handle_pause_menu_navigation(e, -1)) {
    return;
  }
  system_device_type_t device_type = system_get_device_type();
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    if (device_type != SYSTEM_DEVICE_TYPE_GEN_5) {
      tetris_view_rotate_piece(view);
    } else {
      tetris_view_move_piece(view, -1);
    }
    break;
  default:
    break;
  }
}

static void key_down_cb(key_btn_event_t e) {
  key_any_cb(e);
  tetris_view_t *view = tetris.view;
  if (!view) {
    return;
  }
  if (handle_help_navigation(e, 1)) {
    return;
  }
  if (handle_pause_menu_navigation(e, 1)) {
    return;
  }
  system_device_type_t device_type = system_get_device_type();
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    if (device_type != SYSTEM_DEVICE_TYPE_GEN_5) {
      tetris_view_soft_drop(view);
    } else {
      tetris_view_move_piece(view, 1);
    }
    break;
  default:
    break;
  }
}

static void key_left_cb(key_btn_event_t e) {
  key_any_cb(e);
  tetris_view_t *view = tetris.view;
  if (!view) {
    return;
  }
  if (handle_pause_menu_navigation(e, -1)) {
    return;
  }
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    tetris_view_move_piece(view, -1);
    break;
  default:
    break;
  }
}

static void key_right_cb(key_btn_event_t e) {
  key_any_cb(e);
  tetris_view_t *view = tetris.view;
  if (!view) {
    return;
  }
  if (handle_pause_menu_navigation(e, 1)) {
    return;
  }
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    tetris_view_move_piece(view, 1);
    break;
  default:
    break;
  }
}

static void key_onoff_cb(key_btn_event_t e) {
  key_any_cb(e);
  tetris_view_t *view = tetris.view;
  if (!view) {
    return;
  }

  if (view->help_visible && e == KEY_BTN_EVENT_CLICK) {
    tetris_view_hide_help(view);
    return;
  }

  if (view->help_visible) {
    return;
  }

  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    if (view->pause_menu_visible == true) {
      bool exit_game = tetris_view_pause_menu_confirm(view);
      if (exit_game) {
        page_back();
      }
    } else if (view->state == TETRIS_GAME_OVER) {
      tetris_view_show_pause_menu(view);
    } else if (view->state == TETRIS_GAME_PLAYING) {
      tetris_view_show_pause_menu(view);
    }
    break;
  default:
    break;
  }
}

static void key_take_cb(key_btn_event_t e) {
  key_any_cb(e);
  tetris_view_t *view = tetris.view;
  if (!view) {
    return;
  }

  if (view->help_visible && e == KEY_BTN_EVENT_CLICK) {
    tetris_view_hide_help(view);
    return;
  }

  if (view->help_visible) {
    return;
  }

  if (view->pause_menu_visible == true) {
    if (e == KEY_BTN_EVENT_CLICK) {
      bool exit_game = tetris_view_pause_menu_confirm(view);
      if (exit_game) {
        page_back();
      }
    }
    return;
  }

  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    // view->take_key_long_pressed = false;
    break;
  case KEY_BTN_EVENT_LONG_PRESS:
    view->take_key_long_pressed = true;
    tetris_view_hard_drop(view);
    break;
  case KEY_BTN_EVENT_PRESS_UP:
    if (!view->take_key_long_pressed) {
      if (view->state == TETRIS_GAME_OVER) {
        tetris_view_start_game(view);
      } else {
        tetris_view_rotate_piece(view);
      }
    }
    view->take_key_long_pressed = false;
    break;
  case KEY_BTN_EVENT_CLICK:
    if (view->state == TETRIS_GAME_OVER) {
      tetris_view_start_game(view);
    }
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
  tetris.view = tetris_view_create(self->root);
  statusbar_appear(false);
  printf("tetris页面，加载:page:%p, view:%p\n", self, tetris.view);
}

static void on_view_did_load(page_base_t *self) { (void)self; }

static void on_view_will_appear(page_base_t *self) { (void)self; }

static void on_view_did_appear(page_base_t *self) {
  (void)self;
  key_event_init();
  system_set_ai_chat_state(AI_CHAT_STATE_GAME_MODE);
  if (tetris.view) {
    tetris_view_start_game(tetris.view);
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
  tetris_view_delete(tetris.view);
  tetris.view = NULL;
  printf("Tetris页面，卸载:page:%p\n", self);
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

page_vtable_t *tetris_create(const char *name) {
  tetris.page_param = &page_param;
  tetris.name = name;
  return &page_param;
}
