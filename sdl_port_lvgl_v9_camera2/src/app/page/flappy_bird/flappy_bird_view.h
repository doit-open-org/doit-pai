// flappy_bird_view.h
#ifndef __FLAPPY_BIRD_VIEW_H__
#define __FLAPPY_BIRD_VIEW_H__

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl/lvgl.h"
#endif

#define FLAPPY_BIRD_SCREEN_WIDTH LV_HOR_RES  // 296
#define FLAPPY_BIRD_SCREEN_HEIGHT LV_VER_RES // 240
#define FLAPPY_BIRD_GROUND_HEIGHT 20
#define FLAPPY_BIRD_BIRD_SIZE 16
#define FLAPPY_BIRD_PIPE_WIDTH 30
#define FLAPPY_BIRD_PIPE_GAP 60
#define FLAPPY_BIRD_BIRD_RADIUS (FLAPPY_BIRD_BIRD_SIZE / 2)
#define FLAPPY_BIRD_PIPE_GAP_MIN 60  // 最小管道间隙
#define FLAPPY_BIRD_PIPE_GAP_MAX 120 // 最大管道间隙
#ifndef FLAPPY_BIRD_SPEED_SCALE
#define FLAPPY_BIRD_SPEED_SCALE 1.1f
#endif
#ifndef FLAPPY_BIRD_SCROLL_BASE
#define FLAPPY_BIRD_SCROLL_BASE 2.6f
#endif
#ifndef FLAPPY_BIRD_DAY_CYCLE_MS
#define FLAPPY_BIRD_DAY_CYCLE_MS 240000.0f
#endif

#define FLAPPY_BIRD_TIMER_PERIOD 33

#define FLAPPY_BIRD_HIGH_SCORE_KEY "flpbrd_hscr"

// 新增管道高度的宏定义
#define FLAPPY_BIRD_PIPE_MIN_HEIGHT 20 // 管道最小高度
#define FLAPPY_BIRD_PIPE_MAX_HEIGHT                                            \
  (FLAPPY_BIRD_SCREEN_HEIGHT - FLAPPY_BIRD_GROUND_HEIGHT -                     \
   FLAPPY_BIRD_PIPE_GAP - 20) // 管道最大高度

#define FLAPPY_BIRD_CLOAD_COUNT 3

typedef enum {
  FLAPPY_BIRD_GAME_READY,
  FLAPPY_BIRD_GAME_RUNNING,
  FLAPPY_BIRD_GAME_PAUSED,
  FLAPPY_BIRD_GAME_OVER
} flappy_bird_game_state_t;

typedef struct {
  float x;
  float y;
  float velocity;
} flappy_bird_bird_t;

typedef struct {
  float x;
  int gap_y;
  int gap_size;
  bool passed;
} flappy_bird_pipe_t;

typedef struct {
  struct {
    lv_obj_t *cont;
    lv_obj_t *game_area;
    lv_obj_t *bird;
    lv_obj_t *wing;
    lv_obj_t *ground;
    lv_obj_t *ground_scroll;
    lv_obj_t *score_label;
    lv_obj_t *status_label;
    lv_obj_t *pipes[20];
    lv_obj_t *cloud_layer;
    lv_obj_t *pause_layer;
    lv_obj_t *pause_panel;
    lv_obj_t *pause_continue_btn;
    lv_obj_t *pause_exit_btn;
  } ui;
  lv_timer_t *game_timer;
  flappy_bird_bird_t bird;
  flappy_bird_pipe_t pipes[5]; // 这里应该是5而不是FLAPPY_BIRD_CLOAD_COUNT
  int score;
  int high_score;
  flappy_bird_game_state_t game_state;
  int frame_count;
  // 云朵对象池管理 - 避免频繁创建销毁
  lv_obj_t **clouds;            // 动态云朵数组（对象池）
  bool *clouds_active;          // 云朵激活状态数组
  float *cloud_x;             // 缓存云朵 x 坐标，避免每帧调用 lv_obj_get_x()
  bool cloud_has_create_init;   // 云朵是否初始化
  int cloud_count;              // 当前激活云朵数量
  int max_clouds;               // 最大云朵数量（对象池大小）
  float cloud_generation_timer; // 云朵生成计时器
  int next_cloud_frame;         // 每隔随机数量的帧生成一朵云，避免扎堆
  float ground_offset;          // 地面偏移量
  float sky_time;
  int sky_update_counter;       // 天空更新计数器（用于降低更新频率）
  bool pause_menu_visible;
  int pause_menu_index;
  float status_timer;
} flappy_bird_view_t;

flappy_bird_view_t *flappy_bird_view_create(lv_obj_t *root);
void flappy_bird_view_delete(flappy_bird_view_t *self);
void flappy_bird_view_start_game(flappy_bird_view_t *self);
void flappy_bird_view_flap(flappy_bird_view_t *self);
void flappy_bird_view_pause_game(flappy_bird_view_t *self);
void flappy_bird_view_resume_game(flappy_bird_view_t *self);
void flappy_bird_view_show_pause_menu(flappy_bird_view_t *self);
void flappy_bird_view_hide_pause_menu(flappy_bird_view_t *self);
void flappy_bird_view_pause_menu_next(flappy_bird_view_t *self, int dir);
bool flappy_bird_view_pause_menu_confirm(flappy_bird_view_t *self);

#endif
