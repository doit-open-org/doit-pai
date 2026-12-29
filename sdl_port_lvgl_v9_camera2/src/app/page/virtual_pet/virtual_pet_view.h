#ifndef __VIRTUAL_PET_VIEW_H__
#define __VIRTUAL_PET_VIEW_H__

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl/lvgl.h"
#endif

#include <stdbool.h>
#include <stdint.h>

// 宠物状态值范围
#define VIRTUAL_PET_MAX_VALUE 100
#define VIRTUAL_PET_MIN_VALUE 0

// 基础状态条数量
#define VIRTUAL_PET_STAT_COUNT 5

// 成就数量
#define VIRTUAL_PET_ACHIEVEMENT_COUNT 6

// 定时器周期（毫秒）
#define VIRTUAL_PET_TIMER_PERIOD 1000
#define VIRTUAL_PET_ANIM_TIMER_PERIOD 140

// 状态衰减周期（秒）
#define VIRTUAL_PET_DECAY_PERIOD 10

// 游戏持续时间（天）
#define VIRTUAL_PET_DURATION_DAYS 30

// 状态变化值
#define VIRTUAL_PET_FEED_VALUE 26
#define VIRTUAL_PET_PLAY_VALUE 20
#define VIRTUAL_PET_CLEAN_VALUE 32
#define VIRTUAL_PET_SLEEP_VALUE 35
#define VIRTUAL_PET_CURE_VALUE 42

// 每日衰减值
#define VIRTUAL_PET_DAILY_HUNGER_DECAY 14
#define VIRTUAL_PET_DAILY_HAPPINESS_DECAY 10
#define VIRTUAL_PET_DAILY_FATIGUE_INCREASE 10
#define VIRTUAL_PET_DAILY_CLEANLINESS_DECAY 9
#define VIRTUAL_PET_DAILY_HEALTH_DECAY_IF_SICK 16

// 补给品价格
#define VIRTUAL_PET_PRICE_FOOD 8
#define VIRTUAL_PET_PRICE_SOAP 10
#define VIRTUAL_PET_PRICE_MEDICINE 18

// 宠物情绪状态
typedef enum {
  VIRTUAL_PET_EMOTION_HAPPY,
  VIRTUAL_PET_EMOTION_SAD,
  VIRTUAL_PET_EMOTION_ANGRY,
  VIRTUAL_PET_EMOTION_SURPRISED,
  VIRTUAL_PET_EMOTION_THINKING,
  VIRTUAL_PET_EMOTION_NEUTRAL,
  VIRTUAL_PET_EMOTION_SHOCKED
} virtual_pet_emotion_t;

// 宠物健康状态
typedef enum {
  VIRTUAL_PET_HEALTH_HEALTHY,
  VIRTUAL_PET_HEALTH_SICK,
  VIRTUAL_PET_HEALTH_CRITICAL,
  VIRTUAL_PET_HEALTH_DEAD
} virtual_pet_health_state_t;

// 外观物种
typedef enum {
  VIRTUAL_PET_SPECIES_CAT,
  VIRTUAL_PET_SPECIES_DOG
} virtual_pet_species_t;

// 成长阶段
typedef enum {
  VIRTUAL_PET_GROWTH_BABY,
  VIRTUAL_PET_GROWTH_TEEN,
  VIRTUAL_PET_GROWTH_ADULT
} virtual_pet_growth_stage_t;

// 操作按钮类型
typedef enum {
  VIRTUAL_PET_ACTION_FEED,
  VIRTUAL_PET_ACTION_PLAY,
  VIRTUAL_PET_ACTION_CLEAN,
  VIRTUAL_PET_ACTION_SLEEP,
  VIRTUAL_PET_ACTION_CURE,
  VIRTUAL_PET_ACTION_STATUS,
  VIRTUAL_PET_ACTION_COUNT
} virtual_pet_action_t;

// 宠物属性结构体
typedef struct {
  int hunger;
  int happiness;
  int fatigue;
  int health;
  int cleanliness;
} virtual_pet_stats_t;

typedef struct {
  lv_obj_t *cont;
  lv_obj_t *scene_cont;

  // HUD
  lv_obj_t *hud_panel;
  lv_obj_t *hud_left_label;
  lv_obj_t *hud_center_label;
  lv_obj_t *hud_right_label;

  // 宠物区域
  lv_obj_t *pet_root;
  lv_obj_t *pet_canvas;
  lv_obj_t *pet_body;
  lv_obj_t *pet_head;
  lv_obj_t *pet_ear_left;
  lv_obj_t *pet_ear_left_inner;
  lv_obj_t *pet_ear_right;
  lv_obj_t *pet_ear_right_inner;
  lv_obj_t *pet_eye_left;
  lv_obj_t *pet_eye_right;
  lv_obj_t *pet_pupil_left;
  lv_obj_t *pet_pupil_right;
  lv_obj_t *pet_muzzle;
  lv_obj_t *pet_nose;
  lv_obj_t *pet_mouth;
  lv_obj_t *pet_tail;
  lv_obj_t *pet_tail_tip;
  lv_obj_t *pet_leg_left;
  lv_obj_t *pet_leg_right;
  lv_obj_t *pet_mark;

  // 主界面
  lv_obj_t *status_label;
  lv_obj_t *quick_stats_panel;
  lv_obj_t *quick_stat_labels[VIRTUAL_PET_STAT_COUNT];

  // 操作区
  lv_obj_t *buttons_panel;
  lv_obj_t *action_buttons[VIRTUAL_PET_ACTION_COUNT];
  lv_obj_t *button_labels[VIRTUAL_PET_ACTION_COUNT];

  // 状态页
  lv_obj_t *stats_page;
  lv_obj_t *stats_panel;
  lv_obj_t *stats_name_labels[VIRTUAL_PET_STAT_COUNT];
  lv_obj_t *stats_bars[VIRTUAL_PET_STAT_COUNT];
  lv_obj_t *stats_value_labels[VIRTUAL_PET_STAT_COUNT];
  lv_obj_t *meta_label;
  lv_obj_t *health_state_label;
  lv_obj_t *event_label;
  lv_obj_t *achievement_labels[VIRTUAL_PET_ACHIEVEMENT_COUNT];
  lv_obj_t *stats_nav_label;
  lv_obj_t *stats_tip_label;
} virtual_pet_ui_t;

// 游戏视图结构体
typedef struct {
  virtual_pet_ui_t ui;
  lv_timer_t *game_timer;
  lv_timer_t *anim_timer;

  // 宠物状态
  virtual_pet_stats_t stats;
  virtual_pet_emotion_t emotion;
  virtual_pet_health_state_t health_state;
  virtual_pet_species_t species;
  virtual_pet_growth_stage_t growth_stage;

  // 游戏资源
  int coins;
  int food_stock;
  int soap_stock;
  int medicine_stock;
  int level;
  int experience;
  int care_streak;
  int healed_count;
  int clean_streak_days;

  // 动画状态
  int timer_seconds;
  int anim_tick;
  int blink_ticks;
  int bob_offset;
  int anim_frame_tick;
  int anim_seq_index;
  int anim_seq_kind;
  int action_anim_ticks;
  virtual_pet_action_t action_anim;
  int walk_x;
  int walk_target_x;
  int walk_pause_ticks;
  int walk_dir;
  bool facing_right;

  // 随机与事件
  uint32_t rng_state;
  char last_event[96];
  uint8_t *slime_canvas_buf;

  // 游戏进度
  int current_day;
  int age_days;
  bool is_sleeping;
  bool is_sick;
  bool game_over;
  bool game_won;
  bool achievements[VIRTUAL_PET_ACHIEVEMENT_COUNT];

  // UI状态
  virtual_pet_action_t selected_action;
  int notebook_cursor;
  int scene_override;
  bool show_status_page;
} virtual_pet_view_t;

// 创建和删除视图
virtual_pet_view_t *virtual_pet_view_create(lv_obj_t *root);
void virtual_pet_view_delete(virtual_pet_view_t *self);

// 游戏控制
void virtual_pet_view_start_game(virtual_pet_view_t *self);
void virtual_pet_view_pause_game(virtual_pet_view_t *self);
void virtual_pet_view_resume_game(virtual_pet_view_t *self);

// 动作执行
void virtual_pet_view_execute_action(virtual_pet_view_t *self,
                                     virtual_pet_action_t action);

// 导航
void virtual_pet_view_next_action(virtual_pet_view_t *self, int dir);
void virtual_pet_view_toggle_status_page(virtual_pet_view_t *self);

// 更新函数
void virtual_pet_view_update_display(virtual_pet_view_t *self);
void virtual_pet_view_update_pet_emotion(virtual_pet_view_t *self);

#endif
