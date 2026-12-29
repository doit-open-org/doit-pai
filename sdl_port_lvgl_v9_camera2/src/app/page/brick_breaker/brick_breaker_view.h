#ifndef __BRICK_BREAKER_VIEW_H__
#define __BRICK_BREAKER_VIEW_H__

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl/lvgl.h"
#endif

#include <stdbool.h>
#include <stdint.h>

// Game limits
#define BRICK_BREAKER_MAX_LIVES 5
#define BRICK_BREAKER_MAX_BALLS 10
#define BRICK_BREAKER_MAX_BRICKS 60
#define BRICK_BREAKER_MAX_POWERUPS 4

// Debug configuration (set to 1-5 to start at specific level)
#ifndef BRICK_BREAKER_DEBUG_START_LEVEL
#define BRICK_BREAKER_DEBUG_START_LEVEL 1
#endif

// Timer and framerate
#define BRICK_BREAKER_TIMER_PERIOD 33

// Ball physics
#define BRICK_BREAKER_BALL_RADIUS 4
#define BRICK_BREAKER_BALL_SPEED_BASE 3.0f
#define BRICK_BREAKER_BALL_SPEED_INC 0.3f
#define BRICK_BREAKER_BALL_MAX_SPEED 8.0f

// Grid layout
#define BRICK_BREAKER_GRID_ROWS 6
#define BRICK_BREAKER_GRID_COLS 10
#define BRICK_BREAKER_BRICK_WIDTH 20
#define BRICK_BREAKER_BRICK_HEIGHT 10
#define BRICK_BREAKER_PADDING_X 2
#define BRICK_BREAKER_PADDING_Y 2

// Paddle dimensions
#define BRICK_BREAKER_PADDLE_WIDTH 40
#define BRICK_BREAKER_PADDLE_WIDTH_LVL1 60
#define BRICK_BREAKER_PADDLE_WIDTH_LVL2 50
#define BRICK_BREAKER_PADDLE_WIDTH_LVL3 45
#define BRICK_BREAKER_PADDLE_WIDTH_LVL4 40
#define BRICK_BREAKER_PADDLE_WIDTH_LVL5 35
#define BRICK_BREAKER_PADDLE_HEIGHT 8
#define BRICK_BREAKER_PADDLE_SPEED 5.0f
#define BRICK_BREAKER_PADDLE_WIDE_MULT 1.8f

// Powerup durations (milliseconds)
#define BRICK_BREAKER_WIDE_PADDLE_DURATION 8000.0f
#define BRICK_BREAKER_SLOW_BALL_DURATION 6000.0f
#define BRICK_BREAKER_PIERCING_DURATION 7000.0f

// Multi-ball system
#define BRICK_BREAKER_MULTI_BALL_COUNT 3

// Scoring system (points)
#define BRICK_BREAKER_SCORE_RED 10
#define BRICK_BREAKER_SCORE_YELLOW 20
#define BRICK_BREAKER_SCORE_GREEN 30
#define BRICK_BREAKER_SCORE_BLUE 40
#define BRICK_BREAKER_LEVEL_BONUS 100
#define BRICK_BREAKER_POWERUP_BONUS 50

// Powerup spawn mechanic
#define BRICK_BREAKER_POWERUP_CHANCE 0.10f

// High score key
#define BRICK_BREAKER_HIGH_SCORE_KEY "brkbrk_hscr"

// Game state enum
typedef enum {
  BRICK_BREAKER_STATE_READY = 0,
  BRICK_BREAKER_STATE_PLAYING,
  BRICK_BREAKER_STATE_PAUSED,
  BRICK_BREAKER_STATE_GAME_OVER
} brick_breaker_state_t;

// Powerup type enum
typedef enum {
  BRICK_BREAKER_POWERUP_WIDER_PADDLE = 0,
  BRICK_BREAKER_POWERUP_MULTI_BALL,
  BRICK_BREAKER_POWERUP_SLOW_BALL,
  BRICK_BREAKER_POWERUP_PIERCING_BALL
} brick_breaker_powerup_type_t;

// Brick type enum (by health)
typedef enum {
  BRICK_BREAKER_BRICK_RED = 0,    // 1 HP
  BRICK_BREAKER_BRICK_YELLOW,     // 2 HP
  BRICK_BREAKER_BRICK_GREEN,      // 3 HP
  BRICK_BREAKER_BRICK_BLUE        // 4 HP
} brick_breaker_brick_type_t;

typedef struct {
  bool active;
  float x;
  float y;
  float vx;
  float vy;
  bool piercing;
} brick_breaker_ball_t;

typedef struct {
  bool active;
  int health;
  brick_breaker_brick_type_t type;
  float x;
  float y;
} brick_breaker_brick_t;

typedef struct {
  bool active;
  brick_breaker_powerup_type_t type;
  float x;
  float y;
  float speed;
} brick_breaker_powerup_t;

typedef struct {
  struct {
    // lv_obj_t *cont;
    lv_obj_t *game_area;
    lv_obj_t *paddle;
    lv_obj_t *balls[BRICK_BREAKER_MAX_BALLS];
    lv_obj_t *bricks[BRICK_BREAKER_MAX_BRICKS];
    lv_obj_t *powerups[BRICK_BREAKER_MAX_POWERUPS];
    lv_obj_t *score_label;
    lv_obj_t *lives_label;
    lv_obj_t *status_label;
    lv_obj_t *pause_layer;
    lv_obj_t *pause_panel;
    lv_obj_t *pause_continue_btn;
    lv_obj_t *pause_help_btn;
    lv_obj_t *pause_exit_btn;
    lv_obj_t *help_layer;
    lv_obj_t *help_panel;
  } ui;

  lv_timer_t *game_timer;
  lv_timer_t *help_scroll_timer;

  brick_breaker_state_t state;

  float paddle_x;
  float paddle_y;
  float paddle_vx;
  bool move_up;
  bool move_down;
  bool move_left;
  bool move_right;

  int score;
  int high_score;
  int lives;
  int current_level;

  bool help_scrolling;
  int help_scroll_dir;
  float status_timer;

  bool pause_menu_visible;
  int pause_menu_index;

  float game_speed_mult;

  brick_breaker_ball_t balls[BRICK_BREAKER_MAX_BALLS];
  brick_breaker_brick_t bricks[BRICK_BREAKER_MAX_BRICKS];
  brick_breaker_powerup_t powerups[BRICK_BREAKER_MAX_POWERUPS];

  bool wide_paddle_active;
  float wide_paddle_timer;
  bool slow_ball_active;
  float slow_ball_timer;
  bool piercing_active;
  float piercing_timer;
} brick_breaker_view_t;

// View creation/deletion
brick_breaker_view_t *brick_breaker_view_create(lv_obj_t *root);
void brick_breaker_view_delete(brick_breaker_view_t *self);

// Game control
void brick_breaker_view_start_game(brick_breaker_view_t *self);
void brick_breaker_view_pause_game(brick_breaker_view_t *self);
void brick_breaker_view_resume_game(brick_breaker_view_t *self);
void brick_breaker_view_toggle_pause(brick_breaker_view_t *self);

// Paddle control
void brick_breaker_view_set_move_up(brick_breaker_view_t *self, bool pressed);
void brick_breaker_view_set_move_down(brick_breaker_view_t *self, bool pressed);
void brick_breaker_view_set_move_left(brick_breaker_view_t *self, bool pressed);
void brick_breaker_view_set_move_right(brick_breaker_view_t *self, bool pressed);

// Speed control
void brick_breaker_view_set_speed_multiplier(brick_breaker_view_t *self, float mult);

// Pause menu
void brick_breaker_view_show_pause_menu(brick_breaker_view_t *self);
void brick_breaker_view_hide_pause_menu(brick_breaker_view_t *self);
bool brick_breaker_view_pause_menu_confirm(brick_breaker_view_t *self);
void brick_breaker_view_pause_menu_next(brick_breaker_view_t *self, int dir);

// Help screen
void brick_breaker_view_show_help(brick_breaker_view_t *self);
void brick_breaker_view_hide_help(brick_breaker_view_t *self);
bool brick_breaker_view_is_help_visible(brick_breaker_view_t *self);

#endif
