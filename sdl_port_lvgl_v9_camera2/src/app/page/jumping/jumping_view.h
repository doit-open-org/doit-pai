#ifndef __JUMPING_VIEW_H__
#define __JUMPING_VIEW_H__

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl/lvgl.h"
#endif

#include <stdbool.h>

#define JUMPING_MAX_PLATFORMS 5
#define JUMPING_PLAYER_SIZE 28
#define JUMPING_PLATFORM_HEIGHT 18
#define JUMPING_PLATFORM_TOP (LV_VER_RES - 110)
#define JUMPING_BASE_CENTER (LV_HOR_RES / 3)
#define JUMPING_MIN_DISTANCE 10
#define JUMPING_MAX_DISTANCE 180
#define JUMPING_MIN_PLATFORM_WIDTH 42
#define JUMPING_MAX_PLATFORM_WIDTH 92
#define JUMPING_MAX_JUMP_HEIGHT 70

#define JUMPING_TIMER_PERIOD 33
#define JUMPING_CHARGE_SPEED 0.02f
#define JUMPING_MIN_JUMP_DURATION 280.0f
#define JUMPING_MAX_JUMP_DURATION 650.0f
#define JUMPING_BASE_PLATFORM_WIDTH 74.0f
#define JUMPING_FALL_DURATION 460.0f
#define JUMPING_FALL_DEPTH 160.0f
#define JUMPING_PLATFORM_MIN_EDGE_GAP 6.0f
#define JUMPING_PLAYER_ZOOM_BASE 256
#define JUMPING_SCORE_ZOOM_STEP 3
#define JUMPING_SCORE_ZOOM_MAX 50

#define JUMPING_HIGH_SCORE_KEY "jping_hscr"

typedef enum {
  JUMPING_GAME_READY,
  JUMPING_GAME_CHARGING,
  JUMPING_GAME_JUMPING,
  JUMPING_GAME_FALLING,
  JUMPING_GAME_PAUSED,
  JUMPING_GAME_OVER
} jumping_game_state_t;

typedef struct {
  float center_x;
  float width;
  bool active;
  lv_color_t color;
} jumping_platform_t;

typedef struct {
  struct {
    lv_obj_t *cont;
    lv_obj_t *game_area;
    lv_obj_t *platform_layer;
    lv_obj_t *score_label;
    lv_obj_t *status_label;
    lv_obj_t *player;
    lv_obj_t *player_shadow;
    lv_obj_t *jump_trails[3];
    lv_obj_t *pause_layer;
    lv_obj_t *pause_panel;
    lv_obj_t *pause_continue_btn;
    lv_obj_t *pause_exit_btn;
    lv_obj_t *platforms[JUMPING_MAX_PLATFORMS];
  } ui;
  lv_timer_t *game_timer;
  jumping_platform_t platforms[JUMPING_MAX_PLATFORMS];
  float player_x;
  float player_y;
  float player_base_y;
  float player_height;
  float player_squash;
  float player_rotation;
  float charge_power;
  float jump_start_x;
  float jump_elapsed;
  float jump_duration;
  float jump_target_x;
  float jump_peak_height;
  jumping_game_state_t state;
  int score;
  int high_score;
  int pause_menu_index;
  bool pause_menu_visible;
  char pending_game_over_msg[64];
} jumping_view_t;

jumping_view_t *jumping_view_create(lv_obj_t *root);
void jumping_view_delete(jumping_view_t *self);
void jumping_view_start_game(jumping_view_t *self);
void jumping_view_begin_charge(jumping_view_t *self);
void jumping_view_release_jump(jumping_view_t *self);
void jumping_view_cancel_jump(jumping_view_t *self);
void jumping_view_pause_game(jumping_view_t *self);
void jumping_view_resume_game(jumping_view_t *self);
void jumping_view_show_pause_menu(jumping_view_t *self);
void jumping_view_hide_pause_menu(jumping_view_t *self);
void jumping_view_pause_menu_next(jumping_view_t *self, int dir);
bool jumping_view_pause_menu_confirm(jumping_view_t *self);

#endif
