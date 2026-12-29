#include "brick_breaker_view.h"
#include "../../system.h"
#include "../style_utils.h"
#include <math.h>
#include <src/core/lv_obj_style_gen.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void brick_breaker_timer_cb(lv_timer_t *timer);
static void help_scroll_timer_cb(lv_timer_t *timer);
static void set_status_text(brick_breaker_view_t *view, const char *text,
                            bool temporary);
static void init_brick_grid(brick_breaker_view_t *view);
static void spawn_ball(brick_breaker_view_t *view);
static void update_paddle(brick_breaker_view_t *view);
static void update_balls(brick_breaker_view_t *view);
static void update_ui_labels(brick_breaker_view_t *view);
static void update_powerups(brick_breaker_view_t *view);
static void check_level_completion(brick_breaker_view_t *view);
static void next_level(brick_breaker_view_t *view);
static void update_pause_menu_focus(brick_breaker_view_t *view);
static lv_color_t brick_color(brick_breaker_brick_type_t type);
static bool check_ball_paddle_collision(brick_breaker_view_t *view,
                                        int ball_idx);
static void reflect_ball_from_paddle(brick_breaker_view_t *view, int ball_idx);
static float get_ball_speed_for_level(brick_breaker_view_t *view);
static bool check_ball_brick_collision(brick_breaker_view_t *view, int ball_idx,
                                       int *brick_idx);
static void handle_brick_hit(brick_breaker_view_t *view, int brick_idx);
static void spawn_powerup(brick_breaker_view_t *view, float x, float y);
static void activate_powerup(brick_breaker_view_t *view,
                             brick_breaker_powerup_type_t type);
static lv_color_t powerup_color(brick_breaker_powerup_type_t type);

static float get_paddle_width_for_level(brick_breaker_view_t *view) {
  switch (view->current_level) {
  case 1:
    return BRICK_BREAKER_PADDLE_WIDTH_LVL1;
  case 2:
    return BRICK_BREAKER_PADDLE_WIDTH_LVL2;
  case 3:
    return BRICK_BREAKER_PADDLE_WIDTH_LVL3;
  case 4:
    return BRICK_BREAKER_PADDLE_WIDTH_LVL4;
  case 5:
  default:
    return BRICK_BREAKER_PADDLE_WIDTH_LVL5;
  }
}

static const char *get_control_key_name(void) {
  system_device_type_t device_type = system_get_device_type();
  if (device_type == SYSTEM_DEVICE_TYPE_GEN_5) {
    return "上/下键";
  } else {
    return "左/右键";
  }
}

static const char *get_main_key_name(void) {
  system_device_type_t device_type = system_get_device_type();
  if (device_type == SYSTEM_DEVICE_TYPE_GEN_5) {
    return "主按键";
  } else {
    return "拍照键";
  }
}

static float clampf(float value, float min, float max) {
  if (value < min) {
    return min;
  }
  if (value > max) {
    return max;
  }
  return value;
}

static void ensure_rand_seeded(void) {
  static bool seeded = false;
  if (!seeded) {
    srand(system_get_rand_seed());
    seeded = true;
  }
}

brick_breaker_view_t *brick_breaker_view_create(lv_obj_t *root) {
  style_utils_set_root_style(root);
  brick_breaker_view_t *view =
      (brick_breaker_view_t *)calloc(1, sizeof(brick_breaker_view_t));
  LV_ASSERT_MALLOC(view);

  // lv_obj_t *cont = lv_obj_create(root);
  // style_utils_set_main_cont_style(cont);
  // lv_obj_set_size(cont, LV_HOR_RES, LV_VER_RES);
  // lv_obj_set_style_pad_all(cont, 0, 0);
  // lv_obj_set_style_border_width(cont, 0, 0);
  // lv_obj_set_style_radius(cont, 0, 0);
  // lv_obj_clear_flag(cont, LV_OBJ_FLAG_SCROLLABLE);
  // lv_obj_set_style_bg_color(cont, lv_color_hex(0x061428), 0);
  // view->ui.cont = cont;

  lv_obj_t *game_area = lv_obj_create(root);
  lv_obj_set_size(game_area, LV_HOR_RES, LV_VER_RES);
  lv_obj_clear_flag(game_area, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_border_width(game_area, 0, 0);
  lv_obj_set_style_bg_color(game_area, lv_color_hex(0x0F1E3D), 0);
  lv_obj_set_style_pad_all(game_area, 0, 0);
  lv_obj_set_style_radius(game_area, 0, 0);
  view->ui.game_area = game_area;

  lv_obj_t *paddle = lv_obj_create(game_area);
  lv_obj_set_size(paddle, BRICK_BREAKER_PADDLE_WIDTH_LVL1,
                  BRICK_BREAKER_PADDLE_HEIGHT);
  lv_obj_set_style_bg_color(paddle, lv_color_hex(0x4FC3F7), 0);
  lv_obj_set_style_radius(paddle, 4, 0);
  lv_obj_set_style_border_width(paddle, 0, 0);
  lv_obj_clear_flag(paddle, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.paddle = paddle;

  for (int i = 0; i < BRICK_BREAKER_MAX_BALLS; ++i) {
    lv_obj_t *ball = lv_obj_create(game_area);
    lv_obj_set_style_bg_color(ball, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_border_width(ball, 0, 0);
    lv_obj_set_size(ball, BRICK_BREAKER_BALL_RADIUS * 2,
                    BRICK_BREAKER_BALL_RADIUS * 2);
    lv_obj_set_style_radius(ball, LV_RADIUS_CIRCLE, 0);
    lv_obj_add_flag(ball, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(ball, LV_OBJ_FLAG_SCROLLABLE);
    view->ui.balls[i] = ball;
  }

  for (int i = 0; i < BRICK_BREAKER_MAX_BRICKS; ++i) {
    lv_obj_t *brick = lv_obj_create(game_area);
    lv_obj_set_style_border_width(brick, 0, 0);
    lv_obj_set_size(brick, BRICK_BREAKER_BRICK_WIDTH,
                    BRICK_BREAKER_BRICK_HEIGHT);
    lv_obj_add_flag(brick, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(brick, LV_OBJ_FLAG_SCROLLABLE);
    view->ui.bricks[i] = brick;
  }

  for (int i = 0; i < BRICK_BREAKER_MAX_POWERUPS; ++i) {
    lv_obj_t *powerup = lv_obj_create(game_area);
    lv_obj_set_style_border_width(powerup, 0, 0);
    lv_obj_set_size(powerup, 12, 12);
    lv_obj_set_style_radius(powerup, LV_RADIUS_CIRCLE, 0);
    lv_obj_add_flag(powerup, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(powerup, LV_OBJ_FLAG_SCROLLABLE);
    view->ui.powerups[i] = powerup;
  }

  lv_obj_t *score_label = lv_label_create(game_area);
  lv_label_set_text(score_label, "分数 0 | 最高 0");
  lv_obj_set_style_text_color(score_label, lv_color_hex(0xFFFFFF), 0);
  lv_obj_set_style_bg_opa(score_label, LV_OPA_60, 0);
  lv_obj_set_style_bg_color(score_label, lv_color_hex(0x000000), 0);
  lv_obj_set_style_radius(score_label, 8, 0);
  lv_obj_set_style_pad_hor(score_label, 10, 0);
  lv_obj_set_style_pad_ver(score_label, 6, 0);
  lv_obj_set_pos(score_label, 10, 10);
  view->ui.score_label = score_label;

  lv_obj_t *lives_label = lv_label_create(game_area);
  lv_label_set_text(lives_label, "生命 5");
  lv_obj_set_style_text_color(lives_label, lv_color_hex(0xFFFFFF), 0);
  lv_obj_set_style_bg_opa(lives_label, LV_OPA_60, 0);
  lv_obj_set_style_bg_color(lives_label, lv_color_hex(0x1B5E20), 0);
  lv_obj_set_style_radius(lives_label, 8, 0);
  lv_obj_set_style_pad_hor(lives_label, 10, 0);
  lv_obj_set_style_pad_ver(lives_label, 6, 0);
  lv_obj_align(lives_label, LV_ALIGN_TOP_RIGHT, -8, 8);
  view->ui.lives_label = lives_label;

  lv_obj_t *status_label = lv_label_create(game_area);
  lv_label_set_text(status_label, "");
  lv_obj_set_style_text_font(status_label, system_get_text_font(), 0);
  lv_obj_set_style_bg_opa(status_label, LV_OPA_70, 0);
  lv_obj_set_style_bg_color(status_label, lv_color_hex(0x000000), 0);
  lv_obj_set_style_text_color(status_label, lv_color_hex(0xFFFFFF), 0);
  lv_obj_set_style_radius(status_label, 10, 0);
  lv_obj_set_style_pad_hor(status_label, 14, 0);
  lv_obj_set_style_pad_ver(status_label, 8, 0);
  lv_obj_align(status_label, LV_ALIGN_BOTTOM_MID, 0, -16);
  lv_obj_add_flag(status_label, LV_OBJ_FLAG_HIDDEN);
  view->ui.status_label = status_label;

  lv_obj_t *pause_layer = lv_obj_create(game_area);
  lv_obj_set_size(pause_layer, LV_HOR_RES, LV_VER_RES);
  lv_obj_set_style_bg_opa(pause_layer, LV_OPA_70, 0);
  lv_obj_set_style_bg_color(pause_layer, lv_color_hex(0x000000), 0);
  lv_obj_set_style_border_width(pause_layer, 0, 0);
  lv_obj_add_flag(pause_layer, LV_OBJ_FLAG_HIDDEN);
  view->ui.pause_layer = pause_layer;

  lv_obj_t *pause_panel = lv_obj_create(pause_layer);
  lv_obj_set_size(pause_panel, 220, 210);
  lv_obj_center(pause_panel);
  lv_obj_set_style_radius(pause_panel, 12, 0);
  lv_obj_set_style_pad_all(pause_panel, 12, 0);
  lv_obj_set_style_pad_column(pause_panel, 8, 0);
  lv_obj_set_style_border_width(pause_panel, 1, 0);
  lv_obj_set_style_border_color(pause_panel, lv_color_hex(0x1F2937), 0);
  lv_obj_set_style_bg_color(pause_panel, lv_color_hex(0x111827), 0);
  lv_obj_set_style_bg_opa(pause_panel, LV_OPA_COVER, 0);
  lv_obj_set_flex_flow(pause_panel, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(pause_panel, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER);
  lv_obj_clear_flag(pause_panel, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.pause_panel = pause_panel;

  lv_obj_t *pause_title = lv_label_create(pause_panel);
  lv_label_set_text(pause_title, "暂停");
  lv_obj_set_style_text_color(pause_title, lv_color_hex(0xE5E7EB), 0);

  lv_obj_t *continue_btn = lv_btn_create(pause_panel);
  lv_obj_set_size(continue_btn, 180, 30);
  lv_obj_t *continue_label = lv_label_create(continue_btn);
  lv_label_set_text(continue_label, "继续游戏");
  lv_obj_center(continue_label);
  view->ui.pause_continue_btn = continue_btn;

  lv_obj_t *help_btn = lv_btn_create(pause_panel);
  lv_obj_set_size(help_btn, 180, 30);
  lv_obj_t *pause_help_label = lv_label_create(help_btn);
  lv_label_set_text(pause_help_label, "游戏帮助");
  lv_obj_center(pause_help_label);
  view->ui.pause_help_btn = help_btn;

  lv_obj_t *exit_btn = lv_btn_create(pause_panel);
  lv_obj_set_size(exit_btn, 180, 30);
  lv_obj_t *exit_label = lv_label_create(exit_btn);
  lv_label_set_text(exit_label, "退出游戏");
  lv_obj_center(exit_label);
  view->ui.pause_exit_btn = exit_btn;

  lv_obj_t *help_layer = lv_obj_create(game_area);
  lv_obj_set_size(help_layer, LV_HOR_RES, LV_VER_RES);
  lv_obj_set_style_bg_opa(help_layer, LV_OPA_90, 0);
  lv_obj_set_style_bg_color(help_layer, lv_color_hex(0x000000), 0);
  lv_obj_add_flag(help_layer, LV_OBJ_FLAG_HIDDEN);
  lv_obj_set_style_border_width(help_layer, 0, 0);
  view->ui.help_layer = help_layer;

  lv_obj_t *help_panel = lv_obj_create(help_layer);
  lv_obj_set_size(help_panel, 240, 200);
  lv_obj_center(help_panel);
  lv_obj_set_style_radius(help_panel, 12, 0);
  lv_obj_set_style_pad_all(help_panel, 12, 0);
  lv_obj_set_style_border_width(help_panel, 1, 0);
  lv_obj_set_style_border_color(help_panel, lv_color_hex(0x1F2937), 0);
  lv_obj_set_style_bg_color(help_panel, lv_color_hex(0x111827), 0);
  lv_obj_set_style_bg_opa(help_panel, LV_OPA_COVER, 0);
  lv_obj_set_flex_flow(help_panel, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(help_panel, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START,
                        LV_FLEX_ALIGN_CENTER);
  lv_obj_set_scroll_dir(help_panel, LV_DIR_VER);
  view->ui.help_panel = help_panel;

  lv_obj_t *help_title = lv_label_create(help_panel);
  lv_label_set_text(help_title, "游戏帮助");
  lv_obj_set_style_text_color(help_title, lv_color_hex(0xE5E7EB), 0);

  lv_obj_t *help_label = lv_label_create(help_panel);
  lv_obj_set_style_text_color(help_label, lv_color_hex(0xE5E7EB), 0);

  const char *control_keys = get_control_key_name();
  const char *main_key = get_main_key_name();
  char help_text[896];
  snprintf(help_text, sizeof(help_text),
           "【打砖块游戏】\n\n"
           "【操作说明】\n\n"
           "- %s: 控制挡板移动\n"
           "- %s: 短按暂停/恢复\n"
           "  长按2倍速\n"
           "- 开关键：打开暂停菜单\n\n"
           "【道具说明】\n\n"
           "- 紫色: 变宽挡板(8秒)\n"
           "- 橙色: 多球模式(+3球)\n"
           "- 蓝色: 慢球效果(6秒)\n"
           "- 金色: 穿透球(7秒)\n\n"
           "【砖块说明】\n\n"
           "- 红色: 1血(10分)\n"
           "- 黄色: 2血(20分)\n"
           "- 绿色: 3血(30分)\n"
           "- 蓝色: 4血(40分)\n\n"
            "【玩法提示】\n\n"
            "• 共5关, 每关布局不同\n"
            "• 第5关后无限循环\n"
            "• 关卡越高球速越快\n"
            "• 关卡越高挡板越窄\n"
            "• 击中挡板不同位置\n"
            "  可改变反弹角度\n"
            "• 挡板移动时击球\n"
            "  会给球加速\n"
            "• 长按加速可快速过关\n"
            "• 消耗5条命结束\n\n"
            "冲击最高分！",
           control_keys, main_key);
  lv_label_set_text(help_label, help_text);

  view->state = BRICK_BREAKER_STATE_READY;
  view->paddle_x = LV_HOR_RES / 2.0f - BRICK_BREAKER_PADDLE_WIDTH_LVL1 / 2.0f;
  view->paddle_y = LV_VER_RES - 40.0f;
  view->paddle_vx = 0.0f;
  view->score = 0;
  view->high_score = system_get_preference_int(BRICK_BREAKER_HIGH_SCORE_KEY, 0);
  view->lives = BRICK_BREAKER_MAX_LIVES;
  view->current_level = BRICK_BREAKER_DEBUG_START_LEVEL;
  view->move_up = false;
  view->move_down = false;
  view->move_left = false;
  view->move_right = false;
  view->pause_menu_visible = false;
  view->pause_menu_index = 0;
  view->game_speed_mult = 1.0f;
  view->help_scrolling = false;
  view->help_scroll_dir = 0;
  view->status_timer = 0;

  view->help_scroll_timer = lv_timer_create(help_scroll_timer_cb, 50, view);
  lv_timer_pause(view->help_scroll_timer);

  lv_obj_set_pos(view->ui.paddle, (lv_coord_t)view->paddle_x,
                 (lv_coord_t)view->paddle_y);

  return view;
}

void brick_breaker_view_delete(brick_breaker_view_t *self) {
  if (!self) {
    return;
  }

  if (self->game_timer) {
    lv_timer_delete(self->game_timer);
    self->game_timer = NULL;
  }

  if (self->help_scroll_timer) {
    lv_timer_delete(self->help_scroll_timer);
    self->help_scroll_timer = NULL;
  }

  // if (self->ui.cont) {
  //   lv_obj_delete(self->ui.cont);
  // }

  free(self);
}

void brick_breaker_view_start_game(brick_breaker_view_t *self) {
  if (!self) {
    return;
  }

  self->state = BRICK_BREAKER_STATE_PLAYING;
  self->score = 0;
  self->lives = BRICK_BREAKER_MAX_LIVES;
  self->current_level = BRICK_BREAKER_DEBUG_START_LEVEL;

  self->wide_paddle_active = false;
  self->wide_paddle_timer = 0;
  self->slow_ball_active = false;
  self->slow_ball_timer = 0;
  self->piercing_active = false;
  self->piercing_timer = 0;

  init_brick_grid(self);
  spawn_ball(self);

  if (!self->game_timer) {
    self->game_timer = lv_timer_create(brick_breaker_timer_cb,
                                       BRICK_BREAKER_TIMER_PERIOD, self);
  } else {
    lv_timer_resume(self->game_timer);
  }

  char level_msg[64];
  snprintf(level_msg, sizeof(level_msg), "第%d关开始!", self->current_level);
  set_status_text(self, level_msg, true);
}

void brick_breaker_view_pause_game(brick_breaker_view_t *self) {
  if (!self) {
    return;
  }
  self->state = BRICK_BREAKER_STATE_PAUSED;
}

void brick_breaker_view_resume_game(brick_breaker_view_t *self) {
  if (!self) {
    return;
  }
  self->state = BRICK_BREAKER_STATE_PLAYING;
  lv_obj_add_flag(self->ui.status_label, LV_OBJ_FLAG_HIDDEN);
}

void brick_breaker_view_toggle_pause(brick_breaker_view_t *self) {
  if (!self) {
    return;
  }
  if (self->state == BRICK_BREAKER_STATE_PLAYING) {
    self->state = BRICK_BREAKER_STATE_PAUSED;
    set_status_text(self, "游戏暂停", false);
  } else if (self->state == BRICK_BREAKER_STATE_PAUSED ||
             self->state == BRICK_BREAKER_STATE_READY) {
    self->state = BRICK_BREAKER_STATE_PLAYING;
    lv_obj_add_flag(self->ui.status_label, LV_OBJ_FLAG_HIDDEN);
  }
}

void brick_breaker_view_set_move_up(brick_breaker_view_t *self, bool pressed) {
  if (!self) {
    return;
  }
  self->move_up = pressed;
}

void brick_breaker_view_set_move_down(brick_breaker_view_t *self,
                                      bool pressed) {
  if (!self) {
    return;
  }
  self->move_down = pressed;
}

void brick_breaker_view_set_move_left(brick_breaker_view_t *self,
                                      bool pressed) {
  if (!self) {
    return;
  }
  self->move_left = pressed;
}

void brick_breaker_view_set_move_right(brick_breaker_view_t *self,
                                       bool pressed) {
  if (!self) {
    return;
  }
  self->move_right = pressed;
}

void brick_breaker_view_show_pause_menu(brick_breaker_view_t *self) {
  if (!self) {
    return;
  }
  self->pause_menu_visible = true;
  self->pause_menu_index = 0;
  lv_obj_clear_flag(self->ui.pause_layer, LV_OBJ_FLAG_HIDDEN);
  update_pause_menu_focus(self);
}

void brick_breaker_view_hide_pause_menu(brick_breaker_view_t *self) {
  if (!self) {
    return;
  }
  self->pause_menu_visible = false;
  lv_obj_add_flag(self->ui.pause_layer, LV_OBJ_FLAG_HIDDEN);
}

bool brick_breaker_view_pause_menu_confirm(brick_breaker_view_t *self) {
  if (!self) {
    return false;
  }

  switch (self->pause_menu_index) {
  case 0:
    brick_breaker_view_hide_pause_menu(self);
    brick_breaker_view_resume_game(self);
    return false;
  case 1:
    brick_breaker_view_show_help(self);
    return false;
  case 2:
    return true;
  default:
    return false;
  }
}

void brick_breaker_view_pause_menu_next(brick_breaker_view_t *self, int dir) {
  if (!self) {
    return;
  }
  self->pause_menu_index += dir;
  if (self->pause_menu_index < 0) {
    self->pause_menu_index = 2;
  } else if (self->pause_menu_index > 2) {
    self->pause_menu_index = 0;
  }
  update_pause_menu_focus(self);
}

void brick_breaker_view_show_help(brick_breaker_view_t *self) {
  if (!self) {
    return;
  }
  lv_obj_clear_flag(self->ui.help_layer, LV_OBJ_FLAG_HIDDEN);
}

void brick_breaker_view_hide_help(brick_breaker_view_t *self) {
  if (!self) {
    return;
  }
  lv_obj_add_flag(self->ui.help_layer, LV_OBJ_FLAG_HIDDEN);
}

bool brick_breaker_view_is_help_visible(brick_breaker_view_t *self) {
  if (!self) {
    return false;
  }
  return !lv_obj_has_flag(self->ui.help_layer, LV_OBJ_FLAG_HIDDEN);
}

void brick_breaker_view_set_speed_multiplier(brick_breaker_view_t *self, float mult) {
  if (!self) {
    return;
  }
  self->game_speed_mult = mult;

  if (mult >= 2.0f) {
    set_status_text(self, "2倍速!", false);
  } else {
    lv_obj_add_flag(self->ui.status_label, LV_OBJ_FLAG_HIDDEN);
  }
}

static void brick_breaker_timer_cb(lv_timer_t *timer) {
  brick_breaker_view_t *view =
      (brick_breaker_view_t *)lv_timer_get_user_data(timer);

  if (view->state != BRICK_BREAKER_STATE_PLAYING) {
    return;
  }

  update_paddle(view);
  update_balls(view);
  update_powerups(view);
  check_level_completion(view);

  if (view->status_timer > 0) {
    view->status_timer -= BRICK_BREAKER_TIMER_PERIOD;
    if (view->status_timer <= 0) {
      lv_obj_add_flag(view->ui.status_label, LV_OBJ_FLAG_HIDDEN);
      view->status_timer = 0;
    }
  }

  if (view->wide_paddle_active) {
    view->wide_paddle_timer -= BRICK_BREAKER_TIMER_PERIOD;
    if (view->wide_paddle_timer <= 0) {
      view->wide_paddle_active = false;
    }
  }

  if (view->slow_ball_active) {
    view->slow_ball_timer -= BRICK_BREAKER_TIMER_PERIOD;
    if (view->slow_ball_timer <= 0) {
      view->slow_ball_active = false;
    }
  }

  if (view->piercing_active) {
    view->piercing_timer -= BRICK_BREAKER_TIMER_PERIOD;
    if (view->piercing_timer <= 0) {
      view->piercing_active = false;
      for (int i = 0; i < BRICK_BREAKER_MAX_BALLS; ++i) {
        if (view->balls[i].active) {
          view->balls[i].piercing = false;
        }
      }
    }
  }

  update_ui_labels(view);
}

static lv_color_t brick_color(brick_breaker_brick_type_t type) {
  switch (type) {
  case BRICK_BREAKER_BRICK_RED:
    return lv_color_hex(0xE57373);
  case BRICK_BREAKER_BRICK_YELLOW:
    return lv_color_hex(0xFFF176);
  case BRICK_BREAKER_BRICK_GREEN:
    return lv_color_hex(0x81C784);
  case BRICK_BREAKER_BRICK_BLUE:
    return lv_color_hex(0x64B5F6);
  default:
    return lv_color_hex(0xFFFFFF);
  }
}

static void init_brick_grid(brick_breaker_view_t *view) {
  for (int i = 0; i < BRICK_BREAKER_MAX_BRICKS; ++i) {
    view->bricks[i].active = false;
    lv_obj_add_flag(view->ui.bricks[i], LV_OBJ_FLAG_HIDDEN);
  }

  int rows = BRICK_BREAKER_GRID_ROWS;
  int cols = BRICK_BREAKER_GRID_COLS;

  float grid_width =
      cols * BRICK_BREAKER_BRICK_WIDTH + (cols - 1) * BRICK_BREAKER_PADDING_X;
  float start_x = (LV_HOR_RES - grid_width) / 2.0f;

  for (int row = 0; row < rows; ++row) {
    for (int col = 0; col < cols; ++col) {
      int index = row * cols + col;
      if (index >= BRICK_BREAKER_MAX_BRICKS) {
        break;
      }

      bool should_create = false;
      brick_breaker_brick_type_t type;

      switch (view->current_level) {
      case 1:
        should_create = true;
        if (row < 1) {
          type = BRICK_BREAKER_BRICK_BLUE;
        } else if (row < 2) {
          type = BRICK_BREAKER_BRICK_GREEN;
        } else if (row < 4) {
          type = BRICK_BREAKER_BRICK_YELLOW;
        } else {
          type = BRICK_BREAKER_BRICK_RED;
        }
        break;

      case 2:
        should_create = (col + row) % 2 == 0;
        if (row < 2) {
          type = BRICK_BREAKER_BRICK_BLUE;
        } else if (row < 4) {
          type = BRICK_BREAKER_BRICK_GREEN;
        } else {
          type = BRICK_BREAKER_BRICK_YELLOW;
        }
        break;

      case 3: {
        int center_col = cols / 2;
        int dist_from_center = abs(col - center_col);
        should_create = row >= dist_from_center;
        if (row < 1) {
          type = BRICK_BREAKER_BRICK_BLUE;
        } else if (row < 3) {
          type = BRICK_BREAKER_BRICK_GREEN;
        } else if (row < 5) {
          type = BRICK_BREAKER_BRICK_YELLOW;
        } else {
          type = BRICK_BREAKER_BRICK_RED;
        }
        break;
      }

      case 4: {
        int center_col = cols / 2;
        int center_row = rows / 2;
        int dist = abs(col - center_col) + abs(row - center_row);
        should_create = dist <= 4;
        if (dist <= 1) {
          type = BRICK_BREAKER_BRICK_BLUE;
        } else if (dist <= 2) {
          type = BRICK_BREAKER_BRICK_GREEN;
        } else if (dist <= 3) {
          type = BRICK_BREAKER_BRICK_YELLOW;
        } else {
          type = BRICK_BREAKER_BRICK_RED;
        }
        break;
      }

      case 5:
        ensure_rand_seeded();
        should_create = (rand() % 3) > 0;
        if (row < 2) {
          type = BRICK_BREAKER_BRICK_BLUE;
        } else if (row < 4) {
          type = BRICK_BREAKER_BRICK_GREEN;
        } else {
          type = (rand() % 2) == 0 ? BRICK_BREAKER_BRICK_YELLOW
                                   : BRICK_BREAKER_BRICK_RED;
        }
        break;

      default:
        should_create = true;
        type = BRICK_BREAKER_BRICK_RED;
        break;
      }

      if (!should_create) {
        continue;
      }

      int health = (int)type + 1;

      view->bricks[index].active = true;
      view->bricks[index].type = type;
      view->bricks[index].health = health;

      float x =
          start_x + col * (BRICK_BREAKER_BRICK_WIDTH + BRICK_BREAKER_PADDING_X);
      float y = BRICK_BREAKER_PADDING_Y + 50 +
                row * (BRICK_BREAKER_BRICK_HEIGHT + BRICK_BREAKER_PADDING_Y);

      view->bricks[index].x = x;
      view->bricks[index].y = y;

      lv_obj_set_pos(view->ui.bricks[index], (lv_coord_t)x, (lv_coord_t)y);
      lv_obj_set_style_bg_color(view->ui.bricks[index], brick_color(type), 0);
      lv_obj_clear_flag(view->ui.bricks[index], LV_OBJ_FLAG_HIDDEN);
    }
  }

  lv_color_t bg_colors[5] = {lv_color_hex(0x0F1E3D), lv_color_hex(0x1A1F2D),
                             lv_color_hex(0x0F1F3D), lv_color_hex(0x1A0F3D),
                             lv_color_hex(0x2D0F1F)};
  int bg_index = (view->current_level - 1) % 5;
  lv_obj_set_style_bg_color(view->ui.game_area, bg_colors[bg_index], 0);
}

static float get_ball_speed_for_level(brick_breaker_view_t *view) {
  float speed = BRICK_BREAKER_BALL_SPEED_BASE +
                (float)(view->current_level - 1) * BRICK_BREAKER_BALL_SPEED_INC;
  speed = clampf(speed, BRICK_BREAKER_BALL_SPEED_BASE,
                 BRICK_BREAKER_BALL_MAX_SPEED);

  if (view->slow_ball_active) {
    speed *= 0.6f;
  }

  return speed;
}

static void spawn_ball(brick_breaker_view_t *view) {
  for (int i = 0; i < BRICK_BREAKER_MAX_BALLS; ++i) {
    if (!view->balls[i].active) {
      view->balls[i].active = true;
      float paddle_width = get_paddle_width_for_level(view);
      view->balls[i].x = view->paddle_x + paddle_width / 2.0f;
      view->balls[i].y = view->paddle_y - BRICK_BREAKER_BALL_RADIUS - 2.0f;

      float speed = get_ball_speed_for_level(view);

      ensure_rand_seeded();
      float angle = -M_PI_2 + (float)(rand() % 40 - 20) * M_PI / 180.0f;
      view->balls[i].vx = cosf(angle) * speed;
      view->balls[i].vy = sinf(angle) * speed;
      view->balls[i].piercing = view->piercing_active;

      lv_obj_clear_flag(view->ui.balls[i], LV_OBJ_FLAG_HIDDEN);
      return;
    }
  }
}

static void update_paddle(brick_breaker_view_t *self) {
  if (!self) {
    return;
  }

  float speed = BRICK_BREAKER_PADDLE_SPEED;
  float paddle_width = get_paddle_width_for_level(self);
  if (self->wide_paddle_active) {
    paddle_width *= BRICK_BREAKER_PADDLE_WIDE_MULT;
  }

  self->paddle_vx = 0.0f;
  if (self->move_left) {
    self->paddle_x -= speed;
    self->paddle_vx = -speed;
  }
  if (self->move_right) {
    self->paddle_x += speed;
    self->paddle_vx = speed;
  }

  self->paddle_x = clampf(self->paddle_x, 0, LV_HOR_RES - paddle_width);

  lv_obj_set_size(self->ui.paddle, (lv_coord_t)paddle_width,
                  BRICK_BREAKER_PADDLE_HEIGHT);
  lv_obj_set_pos(self->ui.paddle, (lv_coord_t)self->paddle_x,
                 (lv_coord_t)self->paddle_y);
}

static void update_balls(brick_breaker_view_t *view) {
  if (!view) {
    return;
  }

  int active_count = 0;

  for (int i = 0; i < BRICK_BREAKER_MAX_BALLS; ++i) {
    if (!view->balls[i].active) {
      continue;
    }

    active_count++;

    view->balls[i].x += view->balls[i].vx * view->game_speed_mult;
    view->balls[i].y += view->balls[i].vy * view->game_speed_mult;

    lv_obj_set_pos(view->ui.balls[i],
                   (lv_coord_t)(view->balls[i].x - BRICK_BREAKER_BALL_RADIUS),
                   (lv_coord_t)(view->balls[i].y - BRICK_BREAKER_BALL_RADIUS));

    if (check_ball_paddle_collision(view, i)) {
      reflect_ball_from_paddle(view, i);
    }

    int brick_idx = -1;
    if (check_ball_brick_collision(view, i, &brick_idx)) {
      handle_brick_hit(view, brick_idx);
      if (!view->balls[i].piercing) {
        view->balls[i].vy = -view->balls[i].vy;
      }
    }

    if (view->balls[i].x <= BRICK_BREAKER_BALL_RADIUS) {
      view->balls[i].x = BRICK_BREAKER_BALL_RADIUS;
      view->balls[i].vx = -view->balls[i].vx;
    }
    if (view->balls[i].x >= LV_HOR_RES - BRICK_BREAKER_BALL_RADIUS) {
      view->balls[i].x = LV_HOR_RES - BRICK_BREAKER_BALL_RADIUS;
      view->balls[i].vx = -view->balls[i].vx;
    }
    if (view->balls[i].y <= BRICK_BREAKER_BALL_RADIUS) {
      view->balls[i].y = BRICK_BREAKER_BALL_RADIUS;
      view->balls[i].vy = -view->balls[i].vy;
    }

    if (view->balls[i].y > LV_VER_RES) {
      view->balls[i].active = false;
      lv_obj_add_flag(view->ui.balls[i], LV_OBJ_FLAG_HIDDEN);
    }
  }

  if (active_count == 0 && view->state == BRICK_BREAKER_STATE_PLAYING) {
    view->lives--;
    if (view->lives <= 0) {
      view->state = BRICK_BREAKER_STATE_GAME_OVER;
      if (view->score > view->high_score) {
        view->high_score = view->score;
        system_set_preference_int(BRICK_BREAKER_HIGH_SCORE_KEY,
                                  view->high_score);
      }
    } else {
      spawn_ball(view);
    }
  }
}

static void update_ui_labels(brick_breaker_view_t *view) {
  if (!view) {
    return;
  }

  char score_buf[64];
  snprintf(score_buf, sizeof(score_buf), "分数 %d | 最高 %d", view->score,
           view->high_score);
  lv_label_set_text(view->ui.score_label, score_buf);

  char lives_buf[32];
  snprintf(lives_buf, sizeof(lives_buf), "生命 %d", view->lives);
  lv_label_set_text(view->ui.lives_label, lives_buf);
}

static void update_pause_menu_focus(brick_breaker_view_t *view) {
  if (!view) {
    return;
  }
  lv_obj_t *btns[3] = {view->ui.pause_continue_btn, view->ui.pause_help_btn,
                       view->ui.pause_exit_btn};
  for (int i = 0; i < 3; ++i) {
    if (!btns[i]) {
      continue;
    }
    lv_color_t base = (i == view->pause_menu_index) ? lv_color_hex(0x2F80ED)
                                                    : lv_color_hex(0x263042);
    lv_obj_set_style_bg_color(btns[i], base, 0);
    lv_obj_set_style_border_width(btns[i], 0, 0);
    lv_obj_set_style_radius(btns[i], 12, 0);
    lv_obj_set_style_text_color(btns[i], lv_color_hex(0xFFFFFF), 0);
  }
}

static bool check_ball_paddle_collision(brick_breaker_view_t *view,
                                        int ball_idx) {
  if (!view || ball_idx < 0 || ball_idx >= BRICK_BREAKER_MAX_BALLS) {
    return false;
  }

  brick_breaker_ball_t *ball = &view->balls[ball_idx];
  if (!ball->active) {
    return false;
  }

  float paddle_width = get_paddle_width_for_level(view);
  if (view->wide_paddle_active) {
    paddle_width *= BRICK_BREAKER_PADDLE_WIDE_MULT;
  }

  float paddle_left = view->paddle_x;
  float paddle_right = view->paddle_x + paddle_width;
  float paddle_top = view->paddle_y;
  float paddle_bottom = view->paddle_y + BRICK_BREAKER_PADDLE_HEIGHT;

  bool ball_above_paddle = ball->y >= paddle_top - BRICK_BREAKER_BALL_RADIUS &&
                           ball->y <= paddle_bottom;
  bool ball_within_paddle_x = ball->x >= paddle_left && ball->x <= paddle_right;

  bool ball_moving_down = ball->vy > 0;

  return ball_above_paddle && ball_within_paddle_x && ball_moving_down;
}

static void reflect_ball_from_paddle(brick_breaker_view_t *view, int ball_idx) {
  if (!view || ball_idx < 0 || ball_idx >= BRICK_BREAKER_MAX_BALLS) {
    return;
  }

  brick_breaker_ball_t *ball = &view->balls[ball_idx];

  float paddle_width = get_paddle_width_for_level(view);
  if (view->wide_paddle_active) {
    paddle_width *= BRICK_BREAKER_PADDLE_WIDE_MULT;
  }

  float hit_pos = (ball->x - view->paddle_x) / paddle_width;
  hit_pos = clampf(hit_pos, 0.0f, 1.0f);

  float speed = sqrtf(ball->vx * ball->vx + ball->vy * ball->vy);
  if (speed < 0.1f) {
    speed = get_ball_speed_for_level(view);
  }

  bool coming_from_right = ball->vx > 0;
  float angle;

  if (coming_from_right) {
    angle = M_PI / 6.0f + hit_pos * (M_PI_2 - M_PI / 6.0f);
    angle = clampf(angle, M_PI / 6.0f, M_PI_2);
  } else {
    angle = M_PI_2 + hit_pos * (5.0f * M_PI / 6.0f - M_PI_2);
    angle = clampf(angle, M_PI_2, 5.0f * M_PI / 6.0f);
  }

  ball->vx = cosf(angle) * speed;
  ball->vy = -fabsf(sinf(angle) * speed);

  ball->vx += view->paddle_vx * 0.5f;

  ball->y = view->paddle_y - BRICK_BREAKER_BALL_RADIUS - 1.0f;
}

static bool check_ball_brick_collision(brick_breaker_view_t *view, int ball_idx,
                                       int *brick_idx) {
  if (!view || ball_idx < 0 || ball_idx >= BRICK_BREAKER_MAX_BALLS ||
      !brick_idx) {
    return false;
  }

  brick_breaker_ball_t *ball = &view->balls[ball_idx];
  if (!ball->active) {
    return false;
  }

  for (int i = 0; i < BRICK_BREAKER_MAX_BRICKS; ++i) {
    if (!view->bricks[i].active) {
      continue;
    }

    float brick_left = view->bricks[i].x;
    float brick_right = brick_left + BRICK_BREAKER_BRICK_WIDTH;
    float brick_top = view->bricks[i].y;
    float brick_bottom = brick_top + BRICK_BREAKER_BRICK_HEIGHT;

    bool collision = ball->x + BRICK_BREAKER_BALL_RADIUS > brick_left &&
                     ball->x - BRICK_BREAKER_BALL_RADIUS < brick_right &&
                     ball->y + BRICK_BREAKER_BALL_RADIUS > brick_top &&
                     ball->y - BRICK_BREAKER_BALL_RADIUS < brick_bottom;

    if (collision) {
      *brick_idx = i;
      return true;
    }
  }

  return false;
}

static void handle_brick_hit(brick_breaker_view_t *view, int brick_idx) {
  if (!view || brick_idx < 0 || brick_idx >= BRICK_BREAKER_MAX_BRICKS) {
    return;
  }

  if (!view->bricks[brick_idx].active) {
    return;
  }

  view->bricks[brick_idx].health--;

  if (view->bricks[brick_idx].health <= 0) {
    view->bricks[brick_idx].active = false;
    lv_obj_add_flag(view->ui.bricks[brick_idx], LV_OBJ_FLAG_HIDDEN);

    int score = 0;
    switch (view->bricks[brick_idx].type) {
    case BRICK_BREAKER_BRICK_RED:
      score = BRICK_BREAKER_SCORE_RED;
      break;
    case BRICK_BREAKER_BRICK_YELLOW:
      score = BRICK_BREAKER_SCORE_YELLOW;
      break;
    case BRICK_BREAKER_BRICK_GREEN:
      score = BRICK_BREAKER_SCORE_GREEN;
      break;
    case BRICK_BREAKER_BRICK_BLUE:
      score = BRICK_BREAKER_SCORE_BLUE;
      break;
    default:
      score = 10;
      break;
    }

    view->score += score;

    ensure_rand_seeded();
    float rand_val = (float)rand() / (float)RAND_MAX;
    if (rand_val < BRICK_BREAKER_POWERUP_CHANCE) {
      float powerup_x =
          view->bricks[brick_idx].x + BRICK_BREAKER_BRICK_WIDTH / 2.0f;
      float powerup_y = view->bricks[brick_idx].y;
      spawn_powerup(view, powerup_x, powerup_y);
    }
  }
}

static void update_powerups(brick_breaker_view_t *view) {
  if (!view) {
    return;
  }

  for (int i = 0; i < BRICK_BREAKER_MAX_POWERUPS; ++i) {
    if (!view->powerups[i].active) {
      continue;
    }

    view->powerups[i].y += view->powerups[i].speed * view->game_speed_mult;

    lv_obj_set_pos(view->ui.powerups[i],
                   (lv_coord_t)(view->powerups[i].x - 6.0f),
                   (lv_coord_t)(view->powerups[i].y - 6.0f));

    float paddle_width = get_paddle_width_for_level(view);
    if (view->wide_paddle_active) {
      paddle_width *= BRICK_BREAKER_PADDLE_WIDE_MULT;
    }

    bool paddle_collision =
        view->powerups[i].y >= view->paddle_y &&
        view->powerups[i].x >= view->paddle_x &&
        view->powerups[i].x <= view->paddle_x + paddle_width;

    if (paddle_collision) {
      activate_powerup(view, view->powerups[i].type);
      view->powerups[i].active = false;
      lv_obj_add_flag(view->ui.powerups[i], LV_OBJ_FLAG_HIDDEN);
      view->score += BRICK_BREAKER_POWERUP_BONUS;
    } else if (view->powerups[i].y > LV_VER_RES) {
      view->powerups[i].active = false;
      lv_obj_add_flag(view->ui.powerups[i], LV_OBJ_FLAG_HIDDEN);
    }
  }
}

static void spawn_powerup(brick_breaker_view_t *view, float x, float y) {
  if (!view) {
    return;
  }

  for (int i = 0; i < BRICK_BREAKER_MAX_POWERUPS; ++i) {
    if (!view->powerups[i].active) {
      ensure_rand_seeded();
      int type_idx = rand() % 4;

      brick_breaker_powerup_type_t type;
      switch (type_idx) {
      case 0:
        type = BRICK_BREAKER_POWERUP_WIDER_PADDLE;
        break;
      case 1:
        type = BRICK_BREAKER_POWERUP_MULTI_BALL;
        break;
      case 2:
        type = BRICK_BREAKER_POWERUP_SLOW_BALL;
        break;
      case 3:
        type = BRICK_BREAKER_POWERUP_PIERCING_BALL;
        break;
      default:
        type = BRICK_BREAKER_POWERUP_WIDER_PADDLE;
        break;
      }

      view->powerups[i].active = true;
      view->powerups[i].type = type;
      view->powerups[i].x = x;
      view->powerups[i].y = y;
      view->powerups[i].speed = 2.0f;

      lv_obj_set_style_bg_color(view->ui.powerups[i], powerup_color(type), 0);
      lv_obj_clear_flag(view->ui.powerups[i], LV_OBJ_FLAG_HIDDEN);
      return;
    }
  }
}

static void activate_powerup(brick_breaker_view_t *view,
                             brick_breaker_powerup_type_t type) {
  if (!view) {
    return;
  }

  switch (type) {
  case BRICK_BREAKER_POWERUP_WIDER_PADDLE:
    view->wide_paddle_active = true;
    view->wide_paddle_timer = BRICK_BREAKER_WIDE_PADDLE_DURATION;
    set_status_text(view, "变宽挡板!", true);
    break;
  case BRICK_BREAKER_POWERUP_MULTI_BALL:
    for (int i = 0; i < BRICK_BREAKER_MULTI_BALL_COUNT; ++i) {
      spawn_ball(view);
    }
    set_status_text(view, "多球!", true);
    break;
  case BRICK_BREAKER_POWERUP_SLOW_BALL:
    view->slow_ball_active = true;
    view->slow_ball_timer = BRICK_BREAKER_SLOW_BALL_DURATION;
    set_status_text(view, "慢球!", true);
    break;
  case BRICK_BREAKER_POWERUP_PIERCING_BALL:
    view->piercing_active = true;
    view->piercing_timer = BRICK_BREAKER_PIERCING_DURATION;
    for (int i = 0; i < BRICK_BREAKER_MAX_BALLS; ++i) {
      if (view->balls[i].active) {
        view->balls[i].piercing = true;
      }
    }
    set_status_text(view, "穿透球!", true);
    break;
  default:
    break;
  }
}

static lv_color_t powerup_color(brick_breaker_powerup_type_t type) {
  switch (type) {
  case BRICK_BREAKER_POWERUP_WIDER_PADDLE:
    return lv_color_hex(0x7E57C2);
  case BRICK_BREAKER_POWERUP_MULTI_BALL:
    return lv_color_hex(0xFF5722);
  case BRICK_BREAKER_POWERUP_SLOW_BALL:
    return lv_color_hex(0x29B6F6);
  case BRICK_BREAKER_POWERUP_PIERCING_BALL:
    return lv_color_hex(0xFFD700);
  default:
    return lv_color_hex(0xFFFFFF);
  }
}

static void check_level_completion(brick_breaker_view_t *view) {
  if (!view || view->state != BRICK_BREAKER_STATE_PLAYING) {
    return;
  }

  bool all_bricks_destroyed = true;
  for (int i = 0; i < BRICK_BREAKER_MAX_BRICKS; ++i) {
    if (view->bricks[i].active) {
      all_bricks_destroyed = false;
      break;
    }
  }

  if (all_bricks_destroyed) {
    next_level(view);
  }
}

static void next_level(brick_breaker_view_t *view) {
  if (!view) {
    return;
  }

  if (view->current_level < 5) {
    view->current_level++;
  }

  char level_msg[64];
  snprintf(level_msg, sizeof(level_msg), "第%d关开始!", view->current_level);
  set_status_text(view, level_msg, true);

  view->score += BRICK_BREAKER_LEVEL_BONUS;

  for (int i = 0; i < BRICK_BREAKER_MAX_BALLS; ++i) {
    view->balls[i].active = false;
    lv_obj_add_flag(view->ui.balls[i], LV_OBJ_FLAG_HIDDEN);
  }

  for (int i = 0; i < BRICK_BREAKER_MAX_POWERUPS; ++i) {
    view->powerups[i].active = false;
    lv_obj_add_flag(view->ui.powerups[i], LV_OBJ_FLAG_HIDDEN);
  }

  view->wide_paddle_active = false;
  view->wide_paddle_timer = 0;
  view->slow_ball_active = false;
  view->slow_ball_timer = 0;
  view->piercing_active = false;
  view->piercing_timer = 0;

  init_brick_grid(view);
  spawn_ball(view);
}

static void help_scroll_timer_cb(lv_timer_t *timer) {
  brick_breaker_view_t *view =
      (brick_breaker_view_t *)lv_timer_get_user_data(timer);
  if (!view || !view->help_scrolling) {
    return;
  }

  lv_coord_t scroll_y = lv_obj_get_scroll_y(view->ui.help_panel);
  lv_coord_t new_scroll_y = scroll_y + view->help_scroll_dir * 10;
  lv_obj_scroll_to_y(view->ui.help_panel, new_scroll_y, LV_ANIM_OFF);
}

static void set_status_text(brick_breaker_view_t *view, const char *text,
                            bool temporary) {
  if (!view || !view->ui.status_label) {
    return;
  }

  lv_label_set_text(view->ui.status_label, text);
  lv_obj_clear_flag(view->ui.status_label, LV_OBJ_FLAG_HIDDEN);

  if (temporary) {
    view->status_timer = 2000.0f;
  } else {
    view->status_timer = 0;
  }
}
