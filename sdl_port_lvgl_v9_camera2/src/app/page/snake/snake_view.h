#ifndef __SNAKE_VIEW_H__
#define __SNAKE_VIEW_H__

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl/lvgl.h"
#endif

#define SNAKE_GRID_WIDTH 14
#define SNAKE_GRID_HEIGHT 11
#define SNAKE_CELL_SIZE 18

typedef enum {
  SNAKE_DIR_UP,
  SNAKE_DIR_DOWN,
  SNAKE_DIR_LEFT,
  SNAKE_DIR_RIGHT
} snake_direction_t;

typedef enum {
    SNAKE_GAME_RUNNING,
    SNAKE_GAME_PAUSED,
    SNAKE_GAME_OVER
} snake_game_state_t;

typedef struct {
  int x;
  int y;
} snake_point_t;

typedef struct {
  struct {
    lv_obj_t *cont;
    lv_obj_t *game_area;
    lv_obj_t *grid_cont;
    lv_obj_t *grid_cells[SNAKE_GRID_HEIGHT][SNAKE_GRID_WIDTH];
    lv_obj_t *score_label;
    lv_obj_t *status_label;
  } ui;
  lv_timer_t *game_timer;
  snake_point_t snake_body[100];
  int snake_length;
  snake_direction_t direction;
  snake_point_t food;
  int score;
  bool game_over;
  snake_game_state_t game_state; 
  int high_score;
} snake_view_t;

snake_view_t *snake_view_create(lv_obj_t *root);
void snake_view_delete(snake_view_t *self);
void snake_view_start_game(snake_view_t *self);
void snake_view_change_direction(snake_view_t *self, snake_direction_t new_dir);
void snake_view_pause_game(snake_view_t *self);
void snake_view_resume_game(snake_view_t *self);

#endif