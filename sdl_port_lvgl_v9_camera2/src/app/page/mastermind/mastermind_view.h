#ifndef __MASTERMIND_VIEW_H__
#define __MASTERMIND_VIEW_H__

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl/lvgl.h"
#endif

#include <stdbool.h>
#include <stdint.h>

#define MASTERMIND_CODE_LENGTH 4
#define MASTERMIND_COLOR_COUNT 6
#define MASTERMIND_MAX_ATTEMPTS 8

#define MASTERMIND_TIMER_PERIOD 33

#define MASTERMIND_HIGH_SCORE_KEY_BASE "mstmnd"

typedef enum {
  MASTERMIND_MODE_BEGINNER = 0, // 逐格提示（下划线灯）
  MASTERMIND_MODE_ADVANCED      // 汇总提示（圆点）
} mastermind_mode_t;

typedef enum {
  MASTERMIND_LEVEL_EASY = 0,
  MASTERMIND_LEVEL_NORMAL,
  MASTERMIND_LEVEL_HARD,
  MASTERMIND_LEVEL_COUNT
} mastermind_level_t;

typedef enum {
  MASTERMIND_COLOR_RED = 0,
  MASTERMIND_COLOR_BLUE,
  MASTERMIND_COLOR_GREEN,
  MASTERMIND_COLOR_YELLOW,
  MASTERMIND_COLOR_PURPLE,
  MASTERMIND_COLOR_ORANGE,
} mastermind_color_t;

typedef enum {
  MASTERMIND_GAME_READY,
  MASTERMIND_GAME_PLAYING,
  MASTERMIND_GAME_PAUSED,
  MASTERMIND_GAME_WIN,
  MASTERMIND_GAME_LOSE
} mastermind_game_state_t;

typedef struct {
  mastermind_color_t colors[MASTERMIND_CODE_LENGTH];
} mastermind_code_t;

typedef struct {
  mastermind_color_t colors[MASTERMIND_CODE_LENGTH];
  int exact_matches;
  int color_matches;
  bool is_revealed;
  uint8_t slot_hints[MASTERMIND_CODE_LENGTH]; // 0=无,1=位对色对,2=色对错位,3=不存在
} mastermind_guess_t;

typedef struct {
  lv_obj_t *peg;
  lv_obj_t *peg_slots[MASTERMIND_CODE_LENGTH];
  lv_obj_t *feedback_bg;
  lv_obj_t *feedback_pegs[4];
  lv_obj_t *slot_hint_bars[MASTERMIND_CODE_LENGTH];
} mastermind_guess_ui_t;

typedef struct {
  struct {
    lv_obj_t *cont;
    lv_obj_t *game_area;
    lv_obj_t *status_label;
    lv_obj_t *attempts_label;
    lv_obj_t *secret_display[MASTERMIND_CODE_LENGTH];
    lv_obj_t *current_pegs[MASTERMIND_CODE_LENGTH];
    lv_obj_t *history_panel;
    lv_obj_t *guess_history[MASTERMIND_MAX_ATTEMPTS];
    mastermind_guess_ui_t guess_uis[MASTERMIND_MAX_ATTEMPTS];
    lv_obj_t *submit_hint;
    lv_obj_t *pause_layer;
    lv_obj_t *pause_panel;
    lv_obj_t *pause_continue_btn;
    lv_obj_t *pause_difficulty_btn;
    lv_obj_t *pause_help_btn;
    lv_obj_t *pause_exit_btn;
    lv_obj_t *help_layer;
    lv_obj_t *help_panel;
    lv_obj_t *mode_select_layer;
    lv_obj_t *mode_select_panel;
    lv_obj_t *mode_select_title;
    lv_obj_t *mode_btn_beginner;
    lv_obj_t *mode_btn_advanced;
    lv_obj_t *mode_label_beginner;
    lv_obj_t *mode_label_advanced;
    lv_obj_t *level_btn_easy;
    lv_obj_t *level_btn_normal;
    lv_obj_t *level_btn_hard;
    lv_obj_t *level_label_easy;
    lv_obj_t *level_label_normal;
    lv_obj_t *level_label_hard;
    lv_obj_t *mode_confirm_btn;
    lv_obj_t *mode_cancel_btn;
  } ui;
  lv_timer_t *game_timer;
  lv_timer_t *help_scroll_timer;
  mastermind_game_state_t state;
  mastermind_mode_t mode;
  mastermind_level_t level;
  mastermind_mode_t selected_mode;
  mastermind_level_t selected_level;
  mastermind_code_t secret_code;
  mastermind_code_t current_guess;
  mastermind_guess_t guesses[MASTERMIND_MAX_ATTEMPTS];
  int current_attempt;
  int current_position;
  int attempts_used;
  int high_score_best_attempts;
  int high_scores[2][3];
  int attempt_limit;
  int color_count;
  float time_limit_ms;
  float time_left_ms;
  bool pause_menu_visible;
  int pause_menu_index;
  bool help_visible;
  bool help_scrolling;
  int help_scroll_dir;
  bool first_open;
  bool mode_select_visible;
  int mode_select_index;
  bool pause_menu_was_visible;
  float status_timer;
} mastermind_view_t;

mastermind_view_t *mastermind_view_create(lv_obj_t *root);
void mastermind_view_delete(mastermind_view_t *self);
void mastermind_view_start_game(mastermind_view_t *self);
void mastermind_view_change_color(mastermind_view_t *self, int direction);
void mastermind_view_next_position(mastermind_view_t *self);
void mastermind_view_previous_position(mastermind_view_t *self);
void mastermind_view_submit_guess(mastermind_view_t *self);
void mastermind_view_show_pause_menu(mastermind_view_t *self);
void mastermind_view_hide_pause_menu(mastermind_view_t *self);
void mastermind_view_show_help(mastermind_view_t *self);
void mastermind_view_hide_help(mastermind_view_t *self);
void mastermind_view_scroll_help(mastermind_view_t *self, int dir);
bool mastermind_view_is_help_visible(mastermind_view_t *self);
void mastermind_view_pause_menu_next(mastermind_view_t *self, int dir);
bool mastermind_view_pause_menu_confirm(mastermind_view_t *self);
void mastermind_view_show_mode_select(mastermind_view_t *self);
void mastermind_view_hide_mode_select(mastermind_view_t *self);
void mastermind_view_mode_select_next(mastermind_view_t *self, int dir);
void mastermind_view_mode_select_action(mastermind_view_t *self);
bool mastermind_view_mode_select_confirm(mastermind_view_t *self);

#endif
