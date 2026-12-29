#ifndef __PLANE_SHOOTER_VIEW_H__
#define __PLANE_SHOOTER_VIEW_H__

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl/lvgl.h"
#endif

#include <stdbool.h>
#include <stdint.h>

#define PLANE_SHOOTER_MAX_BULLETS 10
#define PLANE_SHOOTER_MAX_ENEMIES 6
#define PLANE_SHOOTER_MAX_EXPLOSIONS 6
#define PLANE_SHOOTER_MAX_ENEMY_BULLETS 10
#define PLANE_SHOOTER_MAX_STARS 28
#define PLANE_SHOOTER_MAX_LIVES 10
#define PLANE_SHOOTER_MAX_POWERUPS 4
#define PLANE_SHOOTER_MAX_BOSS_TURRETS 3

/* 测试/调试宏（可在编译命令里覆盖） */
#ifndef PLANE_SHOOTER_TEST_FORCE_BOSS
#define PLANE_SHOOTER_TEST_FORCE_BOSS 0
#endif
#ifndef PLANE_SHOOTER_TEST_START_DIFFICULTY
#define PLANE_SHOOTER_TEST_START_DIFFICULTY 0
#endif
#ifndef PLANE_SHOOTER_TEST_DISABLE_NORMAL_ENEMY
#define PLANE_SHOOTER_TEST_DISABLE_NORMAL_ENEMY 0
#endif
#ifndef PLANE_SHOOTER_TEST_DISABLE_MINION
#define PLANE_SHOOTER_TEST_DISABLE_MINION 0
#endif
#ifndef PLANE_SHOOTER_TEST_DISABLE_BOSS_BULLETS
#define PLANE_SHOOTER_TEST_DISABLE_BOSS_BULLETS 0
#endif
#ifndef PLANE_SHOOTER_TEST_DISABLE_MISSILE_ENEMY
#define PLANE_SHOOTER_TEST_DISABLE_MISSILE_ENEMY 0
#endif

#define PLANE_SHOOTER_TIMER_PERIOD 30
#define PLANE_SHOOTER_PLAYER_X 28
#define PLANE_SHOOTER_PLAYER_WIDTH 26
#define PLANE_SHOOTER_PLAYER_HEIGHT 16
#define PLANE_SHOOTER_PLAYER_SPEED 4.5f
#define PLANE_SHOOTER_FIRE_INTERVAL 140.0f
#define PLANE_SHOOTER_BULLET_WIDTH 10
#define PLANE_SHOOTER_BULLET_HEIGHT 4
#define PLANE_SHOOTER_BULLET_SPEED 11.0f
#define PLANE_SHOOTER_ENEMY_WIDTH 26
#define PLANE_SHOOTER_ENEMY_HEIGHT 18
#define PLANE_SHOOTER_ENEMY_MIN_SPEED 2.5f
#define PLANE_SHOOTER_ENEMY_MAX_SPEED 4.5f
#define PLANE_SHOOTER_ENEMY_BIG_WIDTH 36
#define PLANE_SHOOTER_ENEMY_BIG_HEIGHT 26
#define PLANE_SHOOTER_ENEMY_BIG_SPEED 2.2f
#define PLANE_SHOOTER_ENEMY_KAMIKAZE_SPEED 5.2f
#define PLANE_SHOOTER_ENEMY_SHOOT_INTERVAL 800.0f
#define PLANE_SHOOTER_ENEMY_BULLET_SPEED 6.0f
#define PLANE_SHOOTER_ENEMY_BULLET_WIDTH 8
#define PLANE_SHOOTER_ENEMY_BULLET_HEIGHT 4
#define PLANE_SHOOTER_ENEMY_SPAWN_MIN 520.0f
#define PLANE_SHOOTER_ENEMY_SPAWN_MAX 980.0f
#define PLANE_SHOOTER_EXPLOSION_DURATION 320.0f
#define PLANE_SHOOTER_STAR_MIN_SPEED 0.6f
#define PLANE_SHOOTER_STAR_MAX_SPEED 1.6f
#define PLANE_SHOOTER_STAR_MIN_SIZE 2.0f
#define PLANE_SHOOTER_STAR_MAX_SIZE 4.5f
#define PLANE_SHOOTER_POWERUP_SPAWN_MIN 3600.0f
#define PLANE_SHOOTER_POWERUP_SPAWN_MAX 7400.0f
#define PLANE_SHOOTER_SPREAD_DURATION 6500.0f
#define PLANE_SHOOTER_SHIELD_DURATION 5500.0f
#define PLANE_SHOOTER_LASER_DURATION 8000.0f
#define PLANE_SHOOTER_INVINCIBLE_DURATION 5000.0f
#define PLANE_SHOOTER_COMBO_TIMEOUT 3500.0f
#define PLANE_SHOOTER_MAX_COMBO_LEVEL 10
#define PLANE_SHOOTER_DIFFICULTY_STEP_MS 9000.0f
#define PLANE_SHOOTER_DIFFICULTY_MAX_LEVEL 6
#define PLANE_SHOOTER_BOSS_HEALTH 48
#define PLANE_SHOOTER_BOSS_COOLDOWN_MS 5000.0f
#define PLANE_SHOOTER_BASE_ENEMIES_FOR_BOSS 15
#define PLANE_SHOOTER_BOSS_WIDTH 38
#define PLANE_SHOOTER_BOSS_HEIGHT 70
#define PLANE_SHOOTER_BOSS_SPEED 1.8f
#define PLANE_SHOOTER_BOSS_FIRE_INTERVAL 620.0f
#define PLANE_SHOOTER_BOSS_MINION_INTERVAL 1400.0f
#define PLANE_SHOOTER_BOSS_TRIGGER_SCORE 260
#define PLANE_SHOOTER_BOSS_TURRET_HP 6
#define PLANE_SHOOTER_BOSS_TURRET_FIRE_INTERVAL 900.0f
#define PLANE_SHOOTER_BOSS_VERTICAL_RANGE 18.0f

#define PLANE_SHOOTER_HIGH_SCORE_KEY "plnstr_hscr"

typedef enum {
  PLANE_SHOOTER_STATE_READY = 0,
  PLANE_SHOOTER_STATE_PLAYING,
  PLANE_SHOOTER_STATE_PAUSED,
  PLANE_SHOOTER_STATE_GAME_OVER
} plane_shooter_state_t;

typedef enum {
  PLANE_SHOOTER_ENEMY_SMALL = 0,
  PLANE_SHOOTER_ENEMY_BIG,
  PLANE_SHOOTER_ENEMY_SHOOTER,
  PLANE_SHOOTER_ENEMY_KAMIKAZE,
  PLANE_SHOOTER_ENEMY_MISSILE,
} plane_shooter_enemy_type_t;

typedef enum {
  PLANE_SHOOTER_BOSS_TYPE_BASIC = 0,
  PLANE_SHOOTER_BOSS_TYPE_TWIN_TURRET,
  PLANE_SHOOTER_BOSS_TYPE_TRI_TURRET,
} plane_shooter_boss_type_t;

typedef enum {
  PLANE_SHOOTER_POWERUP_SPREAD = 0,
  PLANE_SHOOTER_POWERUP_LIFE,
  PLANE_SHOOTER_POWERUP_SHIELD,
  PLANE_SHOOTER_POWERUP_LASER,
  PLANE_SHOOTER_POWERUP_INVINCIBLE,
} plane_shooter_powerup_type_t;

typedef struct {
  bool active;
  float x;
  float y;
  float speed;
  float width;
  float height;
  bool is_laser;
} plane_shooter_bullet_t;

typedef struct {
  bool active;
  plane_shooter_enemy_type_t type;
  float x;
  float y;
  float speed;
  float width;
  float height;
  int health;
  float shoot_timer;
  float hit_timer;
  bool from_boss;
} plane_shooter_enemy_t;

typedef struct {
  bool active;
  float x;
  float y;
  float life;
} plane_shooter_explosion_t;

typedef struct {
  float x;
  float y;
  float speed;
  float size;
} plane_shooter_star_t;

typedef struct {
  bool active;
  float x;
  float y;
  float speed_x;
  float speed_y;
  bool from_boss;
} plane_shooter_enemy_bullet_t;

typedef struct {
  bool active;
  plane_shooter_powerup_type_t type;
  float x;
  float y;
  float speed;
  float size;
} plane_shooter_powerup_t;

typedef struct {
  bool active;
  int health;
  int max_health;
  float offset_x;
  float offset_y;
  float fire_timer;
} plane_shooter_boss_turret_t;

typedef struct {
  bool active;
  bool entering;
  bool defeated;
  bool pending;
  plane_shooter_boss_type_t type;
  float x;
  float y;
  float width;
  float height;
  int health;
  int max_health;
  float speed;
  float fire_timer;
  float minion_timer;
  plane_shooter_boss_turret_t turrets[PLANE_SHOOTER_MAX_BOSS_TURRETS];
} plane_shooter_boss_t;

typedef struct {
  struct {
    lv_obj_t *cont;
    lv_obj_t *game_area;
    lv_obj_t *star_layer;
    lv_obj_t *player;
    lv_obj_t *score_label;
    lv_obj_t *lives_label;
    lv_obj_t *status_label;
    lv_obj_t *shield;
    lv_obj_t *powerups[PLANE_SHOOTER_MAX_POWERUPS];
    lv_obj_t *bullets[PLANE_SHOOTER_MAX_BULLETS];
    lv_obj_t *enemy_bullets[PLANE_SHOOTER_MAX_ENEMY_BULLETS];
    lv_obj_t *enemies[PLANE_SHOOTER_MAX_ENEMIES];
    lv_obj_t *explosions[PLANE_SHOOTER_MAX_EXPLOSIONS];
    lv_obj_t *stars[PLANE_SHOOTER_MAX_STARS];
    lv_obj_t *pause_layer;
    lv_obj_t *pause_panel;
    lv_obj_t *pause_continue_btn;
    lv_obj_t *pause_help_btn;
    lv_obj_t *pause_exit_btn;
    lv_obj_t *boss;
    lv_obj_t *boss_turrets[PLANE_SHOOTER_MAX_BOSS_TURRETS];
    lv_obj_t *boss_hp_label;
    lv_obj_t *boss_warning;
    lv_obj_t *help_layer;
    lv_obj_t *help_panel;
  } ui;
  lv_timer_t *game_timer;
  lv_timer_t *help_scroll_timer;
  plane_shooter_state_t state;
  float player_x;
  float player_y;
  bool move_up;
  bool move_down;
  bool move_left;
  bool move_right;
  int score;
  int high_score;
  int lives;
  bool firing;
  float fire_cooldown;
  bool spread_active;
  float spread_timer;
  bool laser_active;
  float laser_timer;
  int combo_count;
  float combo_timer;
  bool shield_active;
  float shield_timer;
  int shield_hits;
  bool invincible_active;
  float invincible_timer;
  bool help_scrolling;
  int help_scroll_dir;
  float status_timer;
  float spawn_timer;
  float spawn_interval;
  float difficulty_timer;
  int difficulty_level;
  int boss_count;
  float boss_cooldown_timer;
  int enemies_defeated_for_boss;
  float powerup_spawn_timer;
  float boss_spawn_timer;
  float powerup_spawn_interval;
  bool pause_menu_visible;
  int pause_menu_index;
  plane_shooter_boss_t boss;
  plane_shooter_bullet_t bullets[PLANE_SHOOTER_MAX_BULLETS];
  plane_shooter_enemy_t enemies[PLANE_SHOOTER_MAX_ENEMIES];
  plane_shooter_explosion_t explosions[PLANE_SHOOTER_MAX_EXPLOSIONS];
  plane_shooter_star_t stars[PLANE_SHOOTER_MAX_STARS];
  plane_shooter_powerup_t powerups[PLANE_SHOOTER_MAX_POWERUPS];
  plane_shooter_enemy_bullet_t enemy_bullets[PLANE_SHOOTER_MAX_ENEMY_BULLETS];
} plane_shooter_view_t;

plane_shooter_view_t *plane_shooter_view_create(lv_obj_t *root);
void plane_shooter_view_delete(plane_shooter_view_t *self);
void plane_shooter_view_start_game(plane_shooter_view_t *self);
void plane_shooter_view_pause_game(plane_shooter_view_t *self);
void plane_shooter_view_resume_game(plane_shooter_view_t *self);
void plane_shooter_view_toggle_pause(plane_shooter_view_t *self);
void plane_shooter_view_set_move_up(plane_shooter_view_t *self, bool pressed);
void plane_shooter_view_set_move_down(plane_shooter_view_t *self, bool pressed);
void plane_shooter_view_set_move_left(plane_shooter_view_t *self, bool pressed);
void plane_shooter_view_set_move_right(plane_shooter_view_t *self,
                                       bool pressed);
void plane_shooter_view_fire(plane_shooter_view_t *self);
void plane_shooter_view_set_firing(plane_shooter_view_t *self, bool firing);
void plane_shooter_view_show_pause_menu(plane_shooter_view_t *self);
void plane_shooter_view_hide_pause_menu(plane_shooter_view_t *self);
void plane_shooter_view_show_help(plane_shooter_view_t *self);
void plane_shooter_view_hide_help(plane_shooter_view_t *self);
void plane_shooter_view_scroll_help(plane_shooter_view_t *self, int dir);
bool plane_shooter_view_is_help_visible(plane_shooter_view_t *self);
void plane_shooter_view_pause_menu_next(plane_shooter_view_t *self, int dir);
bool plane_shooter_view_pause_menu_confirm(plane_shooter_view_t *self);
void plane_shooter_view_update_boss_hp(plane_shooter_view_t *self);

#endif
