#include "snake.h"
#include "../page.h"
#include "../statusbar/statusbar.h"
#include "snake_view.h"
#include <stdio.h>

static snake_t snake;

/* ↓↓↓按键事件回调 */
static key_event_cb_t key_cbs;

static void key_any_cb(key_btn_event_t e) {}

static void key_up_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    // if (snake.snake_view) {
    //   snake_view_change_direction(snake.snake_view, SNAKE_DIR_UP);
    // }
    if (snake.snake_view) {
      snake_direction_t dir = snake.snake_view->direction;
      if (dir == SNAKE_DIR_LEFT) {
        dir = SNAKE_DIR_DOWN;
      } else if (dir == SNAKE_DIR_UP) {
        dir = SNAKE_DIR_LEFT;
      } else if (dir == SNAKE_DIR_RIGHT) {
        dir = SNAKE_DIR_UP;
      } else if (dir == SNAKE_DIR_DOWN) {
        dir = SNAKE_DIR_RIGHT;
      }
      snake_view_change_direction(snake.snake_view, dir);
    }
    break;

  default:
    break;
  }
}

static void key_down_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    // if (snake.snake_view) {
    //   snake_view_change_direction(snake.snake_view, SNAKE_DIR_DOWN);
    // }
    if (snake.snake_view) {
      snake_direction_t dir = snake.snake_view->direction;
      if (dir == SNAKE_DIR_LEFT) {
        dir = SNAKE_DIR_UP;
      } else if (dir == SNAKE_DIR_UP) {
        dir = SNAKE_DIR_RIGHT;
      } else if (dir == SNAKE_DIR_RIGHT) {
        dir = SNAKE_DIR_DOWN;
      } else if (dir == SNAKE_DIR_DOWN) {
        dir = SNAKE_DIR_LEFT;
      }
      snake_view_change_direction(snake.snake_view, dir);
    }
    break;
  default:
    break;
  }
}

static void key_left_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    // if (snake.snake_view) {
    //   snake_view_change_direction(snake.snake_view, SNAKE_DIR_LEFT);
    // }

    break;
  default:
    break;
  }
}

static void key_right_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    // if (snake.snake_view) {
    //   snake_view_change_direction(snake.snake_view, SNAKE_DIR_RIGHT);
    // }
    break;
  default:
    break;
  }
}

static void key_onoff_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    if (snake.snake_view) {
      if (snake.snake_view->game_state == SNAKE_GAME_RUNNING) {
        snake_view_pause_game(snake.snake_view);
      } else if (snake.snake_view->game_state == SNAKE_GAME_PAUSED) {
        snake_view_resume_game(snake.snake_view);
      }
    }
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    page_back();
    break;
  default:
    break;
  }
}

static void key_take_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    if (snake.snake_view) {
      snake_view_start_game(snake.snake_view);
    }
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    page_back();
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
/* ↑↑↑按键事件回调 */

static void on_custom_attr_config(page_base_t *self) {
  page_set_custom_cache_enable(self, false);
  page_set_custom_load_anim_type(self, LOAD_ANIM_NONE, 0,
                                 lv_anim_path_step);
}

/* Page load */
static void on_view_load(page_base_t *self) {
  snake.snake_view = snake_view_create(self->root);
  statusbar_appear(false);
  printf("snake，加载:page:%p,view%p\n", self, snake.snake_view);
}

/* Page load complete */
static void on_view_did_load(page_base_t *self) {}

/* Page will be displayed soon  */
static void on_view_will_appear(page_base_t *self) {}

/* The page is displayed  */
static void on_view_did_appear(page_base_t *self) {
  key_event_init();
  if (snake.snake_view) {
    snake_view_start_game(snake.snake_view);
  }
}

/* Page is about to disappear */
static void on_view_will_disappear(page_base_t *self) { key_event_deinit(); }

/* Page disappeared complete  */
static void on_view_did_disappear(page_base_t *self) {}

/* Page uninstall complete  */
static void on_view_did_unload(page_base_t *self) {
  snake_view_delete(snake.snake_view);
  snake.snake_view = NULL;
  printf("贪吃蛇页，卸载:page:%p,view%p\n", self, snake.snake_view);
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

page_vtable_t *snake_create(const char *name) {
  snake.page_param = &page_param;
  snake.name = name;

  return &page_param;
}