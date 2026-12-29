#ifndef __TETRIS_VIEW_H__
#define __TETRIS_VIEW_H__

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl/lvgl.h"
#endif

#include <stdbool.h>
#include <stdint.h>

#define TETRIS_BOARD_WIDTH 10
#define TETRIS_BOARD_HEIGHT 17
#define TETRIS_TIMER_PERIOD 33


#define TETRIS_HIGH_SCORE_KEY "tetris_score"

typedef enum {
  TETRIS_SHAPE_I,
  TETRIS_SHAPE_O,
  TETRIS_SHAPE_T,
  TETRIS_SHAPE_S,
  TETRIS_SHAPE_Z,
  TETRIS_SHAPE_J,
  TETRIS_SHAPE_L,
  TETRIS_SHAPE_COUNT
} tetris_shape_t;

typedef enum {
  TETRIS_GAME_READY,
  TETRIS_GAME_PLAYING,
  TETRIS_GAME_PAUSED,
  TETRIS_GAME_OVER
} tetris_game_state_t;

typedef struct {
  int8_t x;
  int8_t y;
} tetris_position_t;

typedef struct {
  tetris_shape_t shape;
  int8_t rotation;
  tetris_position_t blocks[4];
  uint8_t color;
} tetris_piece_t;

typedef struct {
  struct {
    lv_obj_t *cont;
    lv_obj_t *game_area;
    lv_obj_t *board_panel;
    lv_obj_t *score_label;
    lv_obj_t *level_label;
    lv_obj_t *high_score_label;
    lv_obj_t *score_popup;
    lv_obj_t *next_piece_panel;
    lv_obj_t *next_piece_blocks[4];
    lv_obj_t *board_cells[TETRIS_BOARD_HEIGHT][TETRIS_BOARD_WIDTH];
    lv_obj_t *pause_layer;
    lv_obj_t *pause_panel;
    lv_obj_t *pause_continue_btn;
    lv_obj_t *pause_help_btn;
    lv_obj_t *pause_exit_btn;
    lv_obj_t *help_layer;
    lv_obj_t *help_panel;
    lv_obj_t *record_popup;
  } ui;
  lv_timer_t *game_timer;
  lv_timer_t *help_scroll_timer;
  tetris_game_state_t state;
  uint8_t board[TETRIS_BOARD_HEIGHT][TETRIS_BOARD_WIDTH];
  tetris_piece_t current_piece;
  tetris_piece_t next_piece;
  int score;
  int level;
  int lines_cleared;
  int high_score;
  float drop_interval;
  float time_since_last_drop;
  bool pause_menu_visible;
  int pause_menu_index;
  bool help_visible;
  bool help_scrolling;
  int help_scroll_dir;
  bool game_over;
  bool first_open;
  bool pause_menu_was_visible;
  // Animation tracking
  int clearing_lines[TETRIS_BOARD_HEIGHT];
  int clear_animation_frame;
  int clear_animation_total_frames;
  bool clear_animation_active;
  bool record_shown;
  bool record_popup_animating;
  bool score_popup_animating;
  bool take_key_long_pressed;
} tetris_view_t;

tetris_view_t *tetris_view_create(lv_obj_t *root);
void tetris_view_delete(tetris_view_t *self);
void tetris_view_start_game(tetris_view_t *self);
void tetris_view_move_piece(tetris_view_t *self, int dx);
void tetris_view_rotate_piece(tetris_view_t *self);
void tetris_view_soft_drop(tetris_view_t *self);
void tetris_view_hard_drop(tetris_view_t *self);
void tetris_view_show_pause_menu(tetris_view_t *self);
void tetris_view_hide_pause_menu(tetris_view_t *self);
void tetris_view_show_help(tetris_view_t *self);
void tetris_view_hide_help(tetris_view_t *self);
void tetris_view_pause_menu_next(tetris_view_t *self, int dir);
bool tetris_view_pause_menu_confirm(tetris_view_t *self);

#endif
