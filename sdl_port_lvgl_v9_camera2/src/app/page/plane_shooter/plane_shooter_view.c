#include "plane_shooter_view.h"
#include "../../system.h"
#include "../style_utils.h"
#include <math.h>
#include <src/core/lv_obj_style_gen.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void plane_shooter_timer_cb(lv_timer_t *timer);
static void update_starfield(plane_shooter_view_t *view, float elapsed);

static const char *get_main_key_name(void) {
  system_device_type_t device_type = system_get_device_type();
  if (device_type == SYSTEM_DEVICE_TYPE_GEN_5) {
    return "主按键";
  } else {
    return "拍照键";
  }
}
static void init_starfield(plane_shooter_view_t *view);
static void reset_star(plane_shooter_view_t *view, int index, bool random_x);
static void update_powerups(plane_shooter_view_t *view, float elapsed);
static void spawn_powerup(plane_shooter_view_t *view);
static void handle_auto_fire(plane_shooter_view_t *view, float elapsed);
static void update_enemy_bullets(plane_shooter_view_t *view, float elapsed);
static void maybe_enemy_shoot(plane_shooter_view_t *view,
                              plane_shooter_enemy_t *enemy);
static void update_difficulty(plane_shooter_view_t *view, float elapsed);
static void update_status_timer(plane_shooter_view_t *view, float elapsed);
static void update_pause_menu_focus(plane_shooter_view_t *view);
static void update_boss(plane_shooter_view_t *view, float elapsed);
static void boss_take_hit(plane_shooter_view_t *view, int damage);
static bool boss_should_spawn(plane_shooter_view_t *view);
static bool no_active_enemies(plane_shooter_view_t *view);
static bool no_active_enemy_bullets(plane_shooter_view_t *view);
static void start_boss_entry(plane_shooter_view_t *view);
static void setup_boss_type(plane_shooter_view_t *view);
static void setup_boss_turrets(plane_shooter_view_t *view);
static void update_boss_turrets(plane_shooter_view_t *view, float elapsed);
static bool boss_turret_take_hit(plane_shooter_view_t *view, int index,
                                 int damage);
static void help_scroll_timer_cb(lv_timer_t *timer);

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

static float rand_range(float min, float max) {
  ensure_rand_seeded();
  float t = (float)rand() / (float)RAND_MAX;
  return min + (max - min) * t;
}

static float spawn_interval_min(plane_shooter_view_t *view) {
  float base =
      PLANE_SHOOTER_ENEMY_SPAWN_MIN - (float)view->difficulty_level * 60.0f;
  return clampf(base, 320.0f, PLANE_SHOOTER_ENEMY_SPAWN_MAX - 100.0f);
}

static float spawn_interval_max(plane_shooter_view_t *view) {
  float base =
      PLANE_SHOOTER_ENEMY_SPAWN_MAX - (float)view->difficulty_level * 90.0f;
  float min_val = spawn_interval_min(view) + 120.0f;
  return clampf(base, min_val, PLANE_SHOOTER_ENEMY_SPAWN_MAX);
}

static float boss_spawn_interval(plane_shooter_view_t *view) {
  // 方案C：时间递进机制
  // 初始40秒，每击败一个boss间隔减少4秒，最少20秒
  float base = 40000.0f - (float)view->boss_count * 4000.0f;
  return clampf(base, 20000.0f, 40000.0f);
}

static lv_color_t powerup_color(plane_shooter_powerup_type_t type) {
  switch (type) {
  case PLANE_SHOOTER_POWERUP_SPREAD:
    return lv_color_hex(0x7E57C2);
  case PLANE_SHOOTER_POWERUP_LIFE:
    return lv_color_hex(0x43A047);
  case PLANE_SHOOTER_POWERUP_SHIELD:
    return lv_color_hex(0x29B6F6);
  case PLANE_SHOOTER_POWERUP_LASER:
    return lv_color_hex(0xFF5722);
  case PLANE_SHOOTER_POWERUP_INVINCIBLE:
    return lv_color_hex(0xFFD700);
  default:
    return lv_color_hex(0xFFFFFF);
  }
}

static void set_status_text(plane_shooter_view_t *view, const char *text,
                            bool hidden) {
  if (!view || !view->ui.status_label) {
    return;
  }
  if (text) {
    lv_label_set_text(view->ui.status_label, text);
  }
  if (hidden) {
    lv_obj_add_flag(view->ui.status_label, LV_OBJ_FLAG_HIDDEN);
    view->status_timer = 0.0f;
  } else {
    lv_obj_clear_flag(view->ui.status_label, LV_OBJ_FLAG_HIDDEN);
    view->status_timer = 3200.0f;
  }
}

static void update_player_visual(plane_shooter_view_t *view, float direction) {
  if (!view || !view->ui.player) {
    return;
  }
  lv_coord_t top =
      (lv_coord_t)(view->player_y - (PLANE_SHOOTER_PLAYER_HEIGHT / 2));
  lv_obj_set_pos(view->ui.player, (lv_coord_t)view->player_x, top);
  int16_t angle = (int16_t)(direction * -120);
  lv_obj_set_style_transform_angle(view->ui.player, angle, 0);

  if (view->invincible_active) {
    if ((int)(lv_tick_get() / 100) % 2 == 0) {
      lv_obj_set_style_bg_color(view->ui.player, lv_color_hex(0xFFD700), 0);
      lv_obj_set_style_shadow_color(view->ui.player, lv_color_hex(0xFFD700), 0);
      lv_obj_set_style_shadow_width(view->ui.player, 8, 0);
      lv_obj_set_style_shadow_spread(view->ui.player, 6, 0);
    } else {
      lv_obj_set_style_bg_color(view->ui.player, lv_color_hex(0x4FC3F7), 0);
      lv_obj_set_style_shadow_width(view->ui.player, 0, 0);
    }
  } else {
    lv_obj_set_style_bg_color(view->ui.player, lv_color_hex(0x4FC3F7), 0);
    lv_obj_set_style_shadow_width(view->ui.player, 0, 0);
  }
}

static void hide_object(lv_obj_t *obj, bool hide) {
  if (!obj) {
    return;
  }
  if (hide) {
    lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_HIDDEN);
  }
}

static void update_shield_visual(plane_shooter_view_t *view) {
  if (!view) {
    return;
  }
  if (!view->shield_active || !view->ui.shield) {
    hide_object(view->ui.shield, true);
    return;
  }
  float pulse = 0.9f + 0.1f * sinf(lv_tick_get() / 150.0f);
  float size = PLANE_SHOOTER_PLAYER_HEIGHT * 2.0f * pulse;
  float left = view->player_x - (size - PLANE_SHOOTER_PLAYER_WIDTH) / 2;
  float top = view->player_y - size / 2.0f;
  lv_obj_set_size(view->ui.shield, (lv_coord_t)size, (lv_coord_t)size);
  lv_obj_set_pos(view->ui.shield, (lv_coord_t)left, (lv_coord_t)top);
  lv_obj_set_style_border_width(view->ui.shield, (lv_coord_t)(3.0f * pulse), 0);

  int hits = view->shield_hits;
  if (hits >= 6) {
    hits = 5;
  }
  float health_ratio = 1.0f - (float)hits / 6.0f;
  lv_color_t base_color = lv_color_hex(0x29B6F6);
  lv_color_t warn_color = lv_color_hex(0xFF5722);
  lv_color_t shield_color = lv_color_mix(warn_color, base_color, health_ratio);

  lv_obj_set_style_border_color(view->ui.shield, shield_color, 0);
  lv_obj_set_style_border_opa(view->ui.shield, (lv_opa_t)(LV_OPA_COVER * health_ratio), 0);
  hide_object(view->ui.shield, false);
}

static void update_score_label(plane_shooter_view_t *view) {
  if (!view || !view->ui.score_label) {
    return;
  }
  char buffer[64];
  snprintf(buffer, sizeof(buffer), "分数 %d | 最高 %d", view->score,
           view->high_score);
  lv_label_set_text(view->ui.score_label, buffer);
}

static void update_lives_label(plane_shooter_view_t *view) {
  if (!view || !view->ui.lives_label) {
    return;
  }
  char buffer[32];
  snprintf(buffer, sizeof(buffer), "生命 %d", view->lives);
  lv_label_set_text(view->ui.lives_label, buffer);
}

static bool spawn_single_bullet(plane_shooter_view_t *view, float x, float y,
                                bool is_laser) {
  for (int i = 0; i < PLANE_SHOOTER_MAX_BULLETS; ++i) {
    plane_shooter_bullet_t *bullet = &view->bullets[i];
    if (bullet->active) {
      continue;
    }
    bullet->active = true;
    bullet->is_laser = is_laser;
    bullet->speed = is_laser ? PLANE_SHOOTER_BULLET_SPEED * 1.5f
                             : PLANE_SHOOTER_BULLET_SPEED;
    bullet->x = x;
    bullet->y = y;
    bullet->width =
        is_laser ? PLANE_SHOOTER_BULLET_WIDTH * 2 : PLANE_SHOOTER_BULLET_WIDTH;
    bullet->height = is_laser ? PLANE_SHOOTER_BULLET_HEIGHT * 0.6f
                              : PLANE_SHOOTER_BULLET_HEIGHT;
    lv_obj_t *obj = view->ui.bullets[i];
    lv_obj_set_size(obj, (lv_coord_t)bullet->width, (lv_coord_t)bullet->height);
    lv_obj_set_pos(obj, (lv_coord_t)bullet->x,
                   (lv_coord_t)(bullet->y - bullet->height / 2));
    if (is_laser) {
      lv_obj_set_style_bg_color(obj, lv_color_hex(0xFF5722), 0);
      lv_obj_set_style_shadow_color(obj, lv_color_hex(0xFF5722), 0);
      lv_obj_set_style_shadow_width(obj, 6, 0);
      lv_obj_set_style_shadow_spread(obj, 4, 0);
    } else {
      lv_obj_set_style_bg_color(obj, lv_color_hex(0xFFEB3B), 0);
      lv_obj_set_style_shadow_color(obj, lv_color_hex(0xFFEB3B), 0);
      lv_obj_set_style_shadow_width(obj, 4, 0);
      lv_obj_set_style_shadow_spread(obj, 2, 0);
    }
    hide_object(obj, false);
    return true;
  }
  return false;
}

static void spawn_enemy_bullet(plane_shooter_view_t *view, float x, float y,
                               float speed_x, float speed_y, bool from_boss) {
  for (int i = 0; i < PLANE_SHOOTER_MAX_ENEMY_BULLETS; ++i) {
    plane_shooter_enemy_bullet_t *b = &view->enemy_bullets[i];
    if (b->active) {
      continue;
    }
    b->active = true;
    b->x = x;
    b->y = y;
    b->speed_x = speed_x;
    b->speed_y = speed_y;
    b->from_boss = from_boss;
    lv_obj_t *obj = view->ui.enemy_bullets[i];
    lv_obj_set_size(obj, PLANE_SHOOTER_ENEMY_BULLET_WIDTH,
                    PLANE_SHOOTER_ENEMY_BULLET_HEIGHT);
    lv_obj_set_pos(obj, (lv_coord_t)x, (lv_coord_t)y);
    hide_object(obj, false);
    lv_obj_move_foreground(obj);
    break;
  }
}

static void reset_entities(plane_shooter_view_t *view) {
  for (int i = 0; i < PLANE_SHOOTER_MAX_BULLETS; ++i) {
    view->bullets[i].active = false;
    hide_object(view->ui.bullets[i], true);
  }
  for (int i = 0; i < PLANE_SHOOTER_MAX_ENEMIES; ++i) {
    view->enemies[i].active = false;
    hide_object(view->ui.enemies[i], true);
  }
  for (int i = 0; i < PLANE_SHOOTER_MAX_EXPLOSIONS; ++i) {
    view->explosions[i].active = false;
    hide_object(view->ui.explosions[i], true);
  }
  for (int i = 0; i < PLANE_SHOOTER_MAX_POWERUPS; ++i) {
    view->powerups[i].active = false;
    hide_object(view->ui.powerups[i], true);
  }
  for (int i = 0; i < PLANE_SHOOTER_MAX_ENEMY_BULLETS; ++i) {
    view->enemy_bullets[i].active = false;
    hide_object(view->ui.enemy_bullets[i], true);
  }
  view->shield_active = false;
  view->shield_timer = 0.0f;
  view->shield_hits = 0;
  view->laser_active = false;
  view->laser_timer = 0.0f;
  view->invincible_active = false;
  view->invincible_timer = 0.0f;
  view->combo_count = 0;
  view->combo_timer = 0.0f;
  view->status_timer = 0.0f;
  view->pause_menu_visible = false;
  view->boss_spawn_timer = 0.0f;
  for (int i = 0; i < PLANE_SHOOTER_MAX_BOSS_TURRETS; ++i) {
    view->boss.turrets[i].active = false;
    hide_object(view->ui.boss_turrets[i], true);
  }
  hide_object(view->ui.pause_layer, true);
  hide_object(view->ui.help_layer, true);
  view->boss.active = false;
  view->boss.entering = false;
  view->boss.pending = false;
  view->boss.defeated = false;
  view->boss.health = view->boss.max_health = PLANE_SHOOTER_BOSS_HEALTH;
  hide_object(view->ui.boss, true);
  hide_object(view->ui.boss_hp_label, true);
  hide_object(view->ui.boss_warning, true);
  hide_object(view->ui.shield, true);
}

static void reset_star(plane_shooter_view_t *view, int index, bool random_x) {
  if (!view || index < 0 || index >= PLANE_SHOOTER_MAX_STARS) {
    return;
  }
  plane_shooter_star_t *star = &view->stars[index];
  star->speed =
      rand_range(PLANE_SHOOTER_STAR_MIN_SPEED, PLANE_SHOOTER_STAR_MAX_SPEED);
  star->size =
      rand_range(PLANE_SHOOTER_STAR_MIN_SIZE, PLANE_SHOOTER_STAR_MAX_SIZE);
  star->y = rand_range(6.0f, LV_VER_RES - 6.0f);
  if (random_x) {
    star->x = rand_range(0.0f, LV_HOR_RES - star->size);
  } else {
    star->x = LV_HOR_RES + rand_range(0.0f, LV_HOR_RES * 0.4f);
  }
  lv_obj_t *obj = view->ui.stars[index];
  lv_obj_set_size(obj, (lv_coord_t)star->size, (lv_coord_t)star->size);
  lv_obj_set_pos(obj, (lv_coord_t)star->x, (lv_coord_t)star->y);
}

static void init_starfield(plane_shooter_view_t *view) {
  if (!view) {
    return;
  }
  for (int i = 0; i < PLANE_SHOOTER_MAX_STARS; ++i) {
    bool random_x = (i % 2 == 0);
    reset_star(view, i, random_x);
  }
}

static void update_starfield(plane_shooter_view_t *view, float elapsed) {
  if (!view) {
    return;
  }
  for (int i = 0; i < PLANE_SHOOTER_MAX_STARS; ++i) {
    plane_shooter_star_t *star = &view->stars[i];
    lv_obj_t *obj = view->ui.stars[i];
    star->x -= star->speed * (elapsed / PLANE_SHOOTER_TIMER_PERIOD);
    if (star->x < -star->size) {
      reset_star(view, i, false);
      continue;
    }
    lv_obj_set_pos(obj, (lv_coord_t)star->x, (lv_coord_t)star->y);
  }
}

static void spawn_explosion(plane_shooter_view_t *view, float x, float y) {
  for (int i = 0; i < PLANE_SHOOTER_MAX_EXPLOSIONS; ++i) {
    plane_shooter_explosion_t *exp = &view->explosions[i];
    if (exp->active) {
      continue;
    }
    exp->active = true;
    exp->x = x;
    exp->y = y;
    exp->life = PLANE_SHOOTER_EXPLOSION_DURATION;
    lv_obj_t *obj = view->ui.explosions[i];
    lv_obj_set_pos(obj, (lv_coord_t)(x - 12), (lv_coord_t)(y - 12));
    lv_obj_set_size(obj, 24, 24);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    hide_object(obj, false);
    break;
  }
}

static void add_score(plane_shooter_view_t *view, int delta) {
  view->combo_timer = PLANE_SHOOTER_COMBO_TIMEOUT;
  view->combo_count++;
  if (view->combo_count > PLANE_SHOOTER_MAX_COMBO_LEVEL) {
    view->combo_count = PLANE_SHOOTER_MAX_COMBO_LEVEL;
  }
  int combo_multiplier = 1 + (view->combo_count / 2);
  int actual_score = delta * combo_multiplier;
  view->score += actual_score;
  if (view->score > view->high_score) {
    view->high_score = view->score;
  }
  update_score_label(view);
}

static bool intersects(float ax, float ay, float aw, float ah, float bx,
                       float by, float bw, float bh) {
  float left_a = ax;
  float right_a = ax + aw;
  float top_a = ay;
  float bottom_a = ay + ah;
  float left_b = bx;
  float right_b = bx + bw;
  float top_b = by;
  float bottom_b = by + bh;
  return !(left_a > right_b || right_a < left_b || top_a > bottom_b ||
           bottom_a < top_b);
}

static void handle_player_hit(plane_shooter_view_t *view) {
  if (!view) {
    return;
  }
  if (view->invincible_active) {
    set_status_text(view, "无敌！", false);
    return;
  }
  if (view->shield_active) {
    set_status_text(view, "护盾抵挡伤害", false);
    return;
  }
  view->lives -= 1;
  if (view->lives < 0) {
    view->lives = 0;
  }
  update_lives_label(view);
  if (view->lives <= 0) {
    view->state = PLANE_SHOOTER_STATE_GAME_OVER;
    if (view->score > view->high_score) {
      view->high_score = view->score;
      system_set_preference_int(PLANE_SHOOTER_HIGH_SCORE_KEY, view->high_score);
    }
    update_score_label(view);
    set_status_text(view, "游戏结束, 点击重来", false);
  } else {
    char msg[32];
    snprintf(msg, sizeof(msg), "被击中! 剩余:%d", view->lives);
    set_status_text(view, msg, false);
  }
}

static void apply_powerup(plane_shooter_view_t *view,
                          plane_shooter_powerup_type_t type) {
  if (!view) {
    return;
  }
  switch (type) {
  case PLANE_SHOOTER_POWERUP_SPREAD:
    view->spread_active = true;
    view->spread_timer = PLANE_SHOOTER_SPREAD_DURATION;
    set_status_text(view, "散弹已激活", false);
    break;
  case PLANE_SHOOTER_POWERUP_LIFE:
    if (view->lives < PLANE_SHOOTER_MAX_LIVES) {
      view->lives += 1;
      update_lives_label(view);
      set_status_text(view, "生命 +1", false);
    } else {
      set_status_text(view, "生命已满", false);
    }
    break;
  case PLANE_SHOOTER_POWERUP_SHIELD:
    view->shield_active = true;
    view->shield_timer = PLANE_SHOOTER_SHIELD_DURATION;
    view->shield_hits = 0;
    set_status_text(view, "护盾开启", false);
    update_shield_visual(view);
    break;
  case PLANE_SHOOTER_POWERUP_LASER:
    view->laser_active = true;
    view->laser_timer = PLANE_SHOOTER_LASER_DURATION;
    set_status_text(view, "激光武器激活", false);
    break;
  case PLANE_SHOOTER_POWERUP_INVINCIBLE:
    view->invincible_active = true;
    view->invincible_timer = PLANE_SHOOTER_INVINCIBLE_DURATION;
    set_status_text(view, "无敌状态！", false);
    break;
  default:
    break;
  }
}

static void update_difficulty(plane_shooter_view_t *view, float elapsed) {
  if (!view || view->state != PLANE_SHOOTER_STATE_PLAYING) {
    return;
  }
  if (view->difficulty_level >= PLANE_SHOOTER_DIFFICULTY_MAX_LEVEL) {
    return;
  }
  view->difficulty_timer += elapsed;
  if (view->difficulty_timer >= PLANE_SHOOTER_DIFFICULTY_STEP_MS) {
    view->difficulty_timer = 0.0f;
    view->difficulty_level++;
    view->spawn_interval =
        rand_range(spawn_interval_min(view), spawn_interval_max(view));
    set_status_text(view, "难度上升", false);
  }
}

static bool boss_should_spawn(plane_shooter_view_t *view) {
  if (!view) {
    return false;
  }
  if (view->boss.active || view->boss.pending) {
    return false;
  }
  if (view->boss_cooldown_timer > 0.0f) {
    return false;
  }
  if (view->boss.defeated) {
    view->boss.defeated = false;
  }
  if (PLANE_SHOOTER_TEST_FORCE_BOSS) {
    return true;
  }
  // 方案C：时间递进机制 - 基于时间判断是否应该生成boss
  if (view->boss_spawn_timer <= 0.0f) {
    return true;
  }
  return false;
}

static bool no_active_enemies(plane_shooter_view_t *view) {
  for (int i = 0; i < PLANE_SHOOTER_MAX_ENEMIES; ++i) {
    if (view->enemies[i].active) {
      return false;
    }
  }
  return true;
}

static bool no_active_enemy_bullets(plane_shooter_view_t *view) {
  for (int i = 0; i < PLANE_SHOOTER_MAX_ENEMY_BULLETS; ++i) {
    if (view->enemy_bullets[i].active) {
      return false;
    }
  }
  return true;
}

static int count_missile_enemies(plane_shooter_view_t *view) {
  int count = 0;
  for (int i = 0; i < PLANE_SHOOTER_MAX_ENEMIES; ++i) {
    if (view->enemies[i].active &&
        view->enemies[i].type == PLANE_SHOOTER_ENEMY_MISSILE) {
      count++;
    }
  }
  return count;
}

static void setup_boss_type(plane_shooter_view_t *view) {
  int level = view->boss_count;
  int roll = rand() % 100;
  plane_shooter_boss_type_t type = PLANE_SHOOTER_BOSS_TYPE_BASIC;
  if (level >= 5 || roll > 70) {
    type = PLANE_SHOOTER_BOSS_TYPE_TRI_TURRET;
  } else if (level >= 3 || roll > 45) {
    type = PLANE_SHOOTER_BOSS_TYPE_TWIN_TURRET;
  }
  view->boss.type = type;
}

static void setup_boss_turrets(plane_shooter_view_t *view) {
  if (!view) {
    return;
  }
  for (int i = 0; i < PLANE_SHOOTER_MAX_BOSS_TURRETS; ++i) {
    view->boss.turrets[i].active = false;
    view->boss.turrets[i].health = view->boss.turrets[i].max_health =
        PLANE_SHOOTER_BOSS_TURRET_HP;
    view->boss.turrets[i].offset_x = 0.0f;
    view->boss.turrets[i].offset_y = 0.0f;
    view->boss.turrets[i].fire_timer = PLANE_SHOOTER_BOSS_TURRET_FIRE_INTERVAL;
    hide_object(view->ui.boss_turrets[i], true);
  }
  if (view->boss.type == PLANE_SHOOTER_BOSS_TYPE_BASIC) {
    return;
  }
  float center_y = view->boss.height / 2.0f;
  view->boss.turrets[0].active = true;
  view->boss.turrets[0].offset_x = view->boss.width * 0.2f;
  view->boss.turrets[0].offset_y = center_y - 10.0f;
  view->boss.turrets[0].fire_timer = PLANE_SHOOTER_BOSS_TURRET_FIRE_INTERVAL;

  view->boss.turrets[1].active = true;
  view->boss.turrets[1].offset_x = view->boss.width * 0.2f;
  view->boss.turrets[1].offset_y = center_y + 10.0f;
  view->boss.turrets[1].fire_timer =
      PLANE_SHOOTER_BOSS_TURRET_FIRE_INTERVAL * 0.8f;

  if (view->boss.type == PLANE_SHOOTER_BOSS_TYPE_TRI_TURRET) {
    view->boss.turrets[2].active = true;
    view->boss.turrets[2].offset_x = view->boss.width * 0.5f;
    view->boss.turrets[2].offset_y = center_y;
    view->boss.turrets[2].fire_timer =
        PLANE_SHOOTER_BOSS_TURRET_FIRE_INTERVAL * 0.6f;
  }
}

static bool boss_turret_take_hit(plane_shooter_view_t *view, int index,
                                 int damage) {
  if (!view || index < 0 || index >= PLANE_SHOOTER_MAX_BOSS_TURRETS) {
    return false;
  }
  plane_shooter_boss_turret_t *t = &view->boss.turrets[index];
  if (!t->active) {
    return false;
  }
  t->health -= damage;
  if (t->health <= 0) {
    t->active = false;
    hide_object(view->ui.boss_turrets[index], true);
    set_status_text(view, "炮台摧毁", false);
  }
  return true;
}

static void update_boss_turrets(plane_shooter_view_t *view, float elapsed) {
  if (!view || !view->boss.active || view->boss.entering) {
    return;
  }
  for (int i = 0; i < PLANE_SHOOTER_MAX_BOSS_TURRETS; ++i) {
    plane_shooter_boss_turret_t *t = &view->boss.turrets[i];
    lv_obj_t *obj = view->ui.boss_turrets[i];
    if (!t->active) {
      continue;
    }
    float wx = view->boss.x + t->offset_x;
    float wy = view->boss.y + t->offset_y;
    lv_obj_set_pos(obj, (lv_coord_t)wx, (lv_coord_t)wy);
    lv_obj_set_size(obj, 16, 16);
    hide_object(obj, false);
    lv_obj_move_foreground(obj);

    t->fire_timer -= elapsed;
    if (t->fire_timer <= 0.0f && !PLANE_SHOOTER_TEST_DISABLE_BOSS_BULLETS) {
      spawn_enemy_bullet(view, wx, wy + 4.0f,
                         -PLANE_SHOOTER_ENEMY_BULLET_SPEED * 1.05f, 0.0f, true);
      float interval =
          PLANE_SHOOTER_BOSS_TURRET_FIRE_INTERVAL - view->difficulty_level * 40;
      t->fire_timer =
          clampf(interval, 420.0f, PLANE_SHOOTER_BOSS_TURRET_FIRE_INTERVAL);
    }
  }
}

static void start_boss_entry(plane_shooter_view_t *view) {
  setup_boss_type(view);
  int boss_health = PLANE_SHOOTER_BOSS_HEALTH + view->boss_count * 12;
  view->boss.max_health = boss_health;
  view->boss.health = boss_health;
  setup_boss_turrets(view);
  view->boss.active = true;
  view->boss.entering = true;
  view->boss.pending = false;
  view->boss.defeated = false;
  view->boss.x = LV_HOR_RES + view->boss.width;
  view->boss.y = LV_VER_RES / 2.0f - view->boss.height / 2.0f;
  view->boss.fire_timer = PLANE_SHOOTER_BOSS_FIRE_INTERVAL * 0.9f;
  view->boss.minion_timer = PLANE_SHOOTER_BOSS_MINION_INTERVAL;
  // 方案C：时间递进机制 - 重置boss生成计时器
  view->boss_spawn_timer = boss_spawn_interval(view);
  hide_object(view->ui.boss, false);
  hide_object(view->ui.boss_warning, true);
  plane_shooter_view_update_boss_hp(view);
  set_status_text(view, "BOSS 来袭", false);
}

static void boss_take_hit(plane_shooter_view_t *view, int damage) {
  if (!view || !view->boss.active || view->boss.defeated) {
    return;
  }
  view->boss.health -= damage;
  if (view->boss.health <= 0) {
    view->boss.health = 0;
    view->boss.defeated = true;
    view->boss.active = false;
    hide_object(view->ui.boss, true);
    for (int i = 0; i < PLANE_SHOOTER_MAX_BOSS_TURRETS; ++i) {
      view->boss.turrets[i].active = false;
      hide_object(view->ui.boss_turrets[i], true);
    }
    view->boss_count++;
    view->boss_cooldown_timer = PLANE_SHOOTER_BOSS_COOLDOWN_MS;
    plane_shooter_view_update_boss_hp(view);
    add_score(view, 120);
    set_status_text(view, "BOSS 击破！", false);
  } else {
    plane_shooter_view_update_boss_hp(view);
  }
}

static void spawn_boss_minion(plane_shooter_view_t *view) {
  if (!view || PLANE_SHOOTER_TEST_DISABLE_MINION) {
    return;
  }
  for (int i = 0; i < PLANE_SHOOTER_MAX_ENEMIES; ++i) {
    plane_shooter_enemy_t *enemy = &view->enemies[i];
    if (enemy->active) {
      continue;
    }
    enemy->active = true;
    enemy->type = PLANE_SHOOTER_ENEMY_KAMIKAZE;
    enemy->width = PLANE_SHOOTER_ENEMY_WIDTH - 2;
    enemy->height = PLANE_SHOOTER_ENEMY_HEIGHT - 2;
    enemy->speed = PLANE_SHOOTER_ENEMY_KAMIKAZE_SPEED * 0.85f;
    enemy->health = 1;
    enemy->shoot_timer = 0.0f;
    enemy->from_boss = true;
    float spawn_x =
        view->boss.x + view->boss.width * 0.3f - enemy->width / 2.0f;
    float min_y = view->boss.y + 4.0f;
    float max_y = view->boss.y + view->boss.height - enemy->height - 4.0f;
    enemy->x = spawn_x;
    enemy->y = clampf(rand_range(min_y, max_y), 6.0f,
                      LV_VER_RES - enemy->height - 6.0f);
    lv_obj_t *obj = view->ui.enemies[i];
    lv_obj_set_pos(obj, (lv_coord_t)enemy->x, (lv_coord_t)enemy->y);
    lv_obj_set_size(obj, (lv_coord_t)enemy->width, (lv_coord_t)enemy->height);
    lv_obj_set_style_bg_color(obj, lv_color_hex(0x7CB342), 0);
    hide_object(obj, false);
    lv_obj_move_foreground(obj);
    break;
  }
}

static void update_boss(plane_shooter_view_t *view, float elapsed) {
  if (!view) {
    return;
  }
  // 方案C：时间递进机制 - 更新boss生成计时器
  if (!view->boss.active && !view->boss.pending && view->boss_cooldown_timer <= 0.0f) {
    view->boss_spawn_timer += elapsed;
    if (view->boss_spawn_timer <= 0.0f) {
      view->boss_spawn_timer = 0.0f;
    }
  }
  if (!view->boss.active && !view->boss.pending && boss_should_spawn(view)) {
    view->boss.pending = true;
    set_status_text(view, "清空敌机，BOSS 即将出现", false);
    hide_object(view->ui.boss_warning, false);
  }
  if (view->boss.pending) {
    if ((int)(lv_tick_get() / 250) % 2 == 0) {
      lv_obj_set_style_text_color(view->ui.boss_warning, lv_color_hex(0xFF5252),
                                  0);
      lv_obj_set_style_bg_opa(view->ui.boss_warning, LV_OPA_80, 0);
    } else {
      lv_obj_set_style_text_color(view->ui.boss_warning, lv_color_hex(0xFFFF00),
                                  0);
      lv_obj_set_style_bg_opa(view->ui.boss_warning, LV_OPA_90, 0);
    }
    if (no_active_enemies(view) && no_active_enemy_bullets(view)) {
      start_boss_entry(view);
    }
  }
  if (!view->boss.active) {
    return;
  }
  if (view->boss.entering) {
    float target_x = LV_HOR_RES - view->boss.width - 10;
    float step =
        view->boss.speed * 2.2f * (elapsed / (float)PLANE_SHOOTER_TIMER_PERIOD);
    view->boss.x -= step;
    if (view->boss.x <= target_x) {
      view->boss.x = target_x;
      view->boss.entering = false;
    }
  } else {
    float bob =
        sinf(lv_tick_get() / 240.0f) * PLANE_SHOOTER_BOSS_VERTICAL_RANGE;
    float target_y = (LV_VER_RES / 2.0f - view->boss.height / 2.0f) + bob;
    float delta_y = target_y - view->boss.y;
    float step_y = clampf(delta_y, -1.8f, 1.8f);
    view->boss.y = clampf(view->boss.y + step_y, 6.0f,
                          LV_VER_RES - view->boss.height - 6.0f);
  }

  view->boss.fire_timer -= elapsed;
  if (view->boss.fire_timer <= 0.0f &&
      !PLANE_SHOOTER_TEST_DISABLE_BOSS_BULLETS && !view->boss.entering) {
    spawn_enemy_bullet(view, view->boss.x,
                       view->boss.y + view->boss.height / 2.0f,
                       -PLANE_SHOOTER_ENEMY_BULLET_SPEED * 0.9f, 0.0f, true);
    float interval = PLANE_SHOOTER_BOSS_FIRE_INTERVAL * 1.35f -
                     view->difficulty_level * 40.0f;
    view->boss.fire_timer =
        clampf(interval, 800.0f, PLANE_SHOOTER_BOSS_FIRE_INTERVAL * 1.5f);
  }

  view->boss.minion_timer -= elapsed;
  if (view->boss.minion_timer <= 0.0f && !view->boss.entering &&
      !PLANE_SHOOTER_TEST_DISABLE_MINION) {
    spawn_boss_minion(view);
    float next =
        PLANE_SHOOTER_BOSS_MINION_INTERVAL - view->difficulty_level * 60.0f;
    view->boss.minion_timer =
        clampf(next, 720.0f, PLANE_SHOOTER_BOSS_MINION_INTERVAL);
  }

  float player_top = view->player_y - PLANE_SHOOTER_PLAYER_HEIGHT / 2.0f;
  float player_left = view->player_x;
  if (intersects(player_left, player_top, PLANE_SHOOTER_PLAYER_WIDTH,
                 PLANE_SHOOTER_PLAYER_HEIGHT, view->boss.x, view->boss.y,
                 view->boss.width, view->boss.height)) {
    handle_player_hit(view);
    view->boss.x += 6.0f; // 小幅后退，避免连续瞬间撞击
  }

  lv_obj_set_pos(view->ui.boss, (lv_coord_t)view->boss.x,
                 (lv_coord_t)view->boss.y);
  lv_obj_set_size(view->ui.boss, (lv_coord_t)view->boss.width,
                  (lv_coord_t)view->boss.height);
  hide_object(view->ui.boss, false);
  plane_shooter_view_update_boss_hp(view);
  update_boss_turrets(view, elapsed);
}

static void try_spawn_enemy(plane_shooter_view_t *view, float elapsed) {
  if (view->boss.active || view->boss.pending ||
      PLANE_SHOOTER_TEST_DISABLE_NORMAL_ENEMY) {
    return;
  }
  view->spawn_timer += elapsed;
  if (view->spawn_timer < view->spawn_interval) {
    return;
  }
  plane_shooter_enemy_type_t type = PLANE_SHOOTER_ENEMY_SMALL;
  int level = view->difficulty_level;
  int roll = rand() % 100;
  int missile_count = count_missile_enemies(view);
  if (level >= 5 && roll > 80) {
#if PLANE_SHOOTER_TEST_DISABLE_MISSILE_ENEMY
    type = PLANE_SHOOTER_ENEMY_SHOOTER;
#else
    if (system_get_device_type() == SYSTEM_DEVICE_TYPE_GEN_5 || missile_count >= 2) {
      type = PLANE_SHOOTER_ENEMY_SHOOTER;
    } else {
      type = PLANE_SHOOTER_ENEMY_MISSILE;
    }
#endif
  } else if (level >= 4 && roll > 65) {
    type = PLANE_SHOOTER_ENEMY_SHOOTER;
  } else if (level >= 3 && roll > 40) {
    type = PLANE_SHOOTER_ENEMY_KAMIKAZE;
  } else if (level >= 2 && roll > 25) {
    type = PLANE_SHOOTER_ENEMY_BIG;
  }
  for (int i = 0; i < PLANE_SHOOTER_MAX_ENEMIES; ++i) {
    plane_shooter_enemy_t *enemy = &view->enemies[i];
    if (enemy->active) {
      continue;
    }
    float spawn_y =
        rand_range(PLANE_SHOOTER_PLAYER_HEIGHT / 2.0f + 10.0f,
                   LV_VER_RES - PLANE_SHOOTER_PLAYER_HEIGHT / 2.0f - 10.0f);
    enemy->active = true;
    enemy->type = type;
    enemy->from_boss = false;
    switch (type) {
    case PLANE_SHOOTER_ENEMY_BIG:
      enemy->width = PLANE_SHOOTER_ENEMY_BIG_WIDTH + 2;
      enemy->height = PLANE_SHOOTER_ENEMY_BIG_HEIGHT + 1;
      enemy->speed = PLANE_SHOOTER_ENEMY_BIG_SPEED;
      enemy->health = 3;
      enemy->shoot_timer = PLANE_SHOOTER_ENEMY_SHOOT_INTERVAL * 0.7f;
      enemy->hit_timer = 0.0f;
      break;
    case PLANE_SHOOTER_ENEMY_SHOOTER:
      enemy->width = PLANE_SHOOTER_ENEMY_WIDTH;
      enemy->height = PLANE_SHOOTER_ENEMY_HEIGHT;
      enemy->speed = rand_range(2.0f, 3.0f);
      enemy->health = 2;
      enemy->shoot_timer = PLANE_SHOOTER_ENEMY_SHOOT_INTERVAL;
      enemy->hit_timer = 0.0f;
      break;
    case PLANE_SHOOTER_ENEMY_KAMIKAZE:
      enemy->width = PLANE_SHOOTER_ENEMY_WIDTH - 4;
      enemy->height = PLANE_SHOOTER_ENEMY_HEIGHT - 4;
      enemy->speed = PLANE_SHOOTER_ENEMY_KAMIKAZE_SPEED;
      enemy->health = 1;
      enemy->shoot_timer = 0.0f;
      enemy->hit_timer = 0.0f;
      break;
    case PLANE_SHOOTER_ENEMY_MISSILE:
      enemy->width = PLANE_SHOOTER_ENEMY_WIDTH + 4;
      enemy->height = PLANE_SHOOTER_ENEMY_HEIGHT + 2;
      enemy->speed = 1.8f;
      enemy->health = 4;
      enemy->shoot_timer = 1200.0f;
      enemy->hit_timer = 0.0f;
      break;
    case PLANE_SHOOTER_ENEMY_SMALL:
    default:
      enemy->width = PLANE_SHOOTER_ENEMY_WIDTH;
      enemy->height = PLANE_SHOOTER_ENEMY_HEIGHT;
      enemy->speed = rand_range(PLANE_SHOOTER_ENEMY_MIN_SPEED,
                                PLANE_SHOOTER_ENEMY_MAX_SPEED);
      enemy->health = 1;
      enemy->shoot_timer = PLANE_SHOOTER_ENEMY_SHOOT_INTERVAL * 1.2f;
      enemy->hit_timer = 0.0f;
      break;
    }
    enemy->x = LV_HOR_RES + enemy->width;
    enemy->y = spawn_y - enemy->height / 2.0f;
    lv_obj_t *obj = view->ui.enemies[i];
    lv_obj_set_pos(obj, (lv_coord_t)enemy->x, (lv_coord_t)enemy->y);
    lv_obj_set_size(obj, (lv_coord_t)enemy->width, (lv_coord_t)enemy->height);
    switch (type) {
    case PLANE_SHOOTER_ENEMY_BIG:
      lv_obj_set_style_bg_color(obj, lv_color_hex(0xD84315), 0);
      break;
    case PLANE_SHOOTER_ENEMY_SHOOTER:
      lv_obj_set_style_bg_color(obj, lv_color_hex(0x6D4C41), 0);
      break;
    case PLANE_SHOOTER_ENEMY_KAMIKAZE:
      lv_obj_set_style_bg_color(obj, lv_color_hex(0xEC407A), 0);
      break;
    case PLANE_SHOOTER_ENEMY_MISSILE:
      lv_obj_set_style_bg_color(obj, lv_color_hex(0x7E57C2), 0);
      break;
    default:
      lv_obj_set_style_bg_color(obj, lv_color_hex(0xFF7043), 0);
      break;
    }
    hide_object(obj, false);
    break;
  }
  view->spawn_timer = 0.0f;
  view->spawn_interval =
      rand_range(spawn_interval_min(view), spawn_interval_max(view));
}

static void spawn_powerup(plane_shooter_view_t *view) {
  for (int i = 0; i < PLANE_SHOOTER_MAX_POWERUPS; ++i) {
    plane_shooter_powerup_t *p = &view->powerups[i];
    if (p->active) {
      continue;
    }
    p->active = true;
    p->type =
        (plane_shooter_powerup_type_t)(rand() %
                                       (PLANE_SHOOTER_POWERUP_INVINCIBLE + 1));
    p->size = 16.0f;
    p->speed = rand_range(2.4f, 3.8f);
    p->x = LV_HOR_RES + p->size;
    p->y = rand_range(PLANE_SHOOTER_PLAYER_HEIGHT / 2.0f + 14.0f,
                      LV_VER_RES - PLANE_SHOOTER_PLAYER_HEIGHT / 2.0f - 14.0f);
    lv_obj_t *obj = view->ui.powerups[i];
    lv_obj_set_size(obj, (lv_coord_t)p->size, (lv_coord_t)p->size);
    lv_obj_set_style_bg_color(obj, powerup_color(p->type), 0);
    lv_obj_set_pos(obj, (lv_coord_t)p->x, (lv_coord_t)p->y);
    hide_object(obj, false);
    break;
  }
}

static void update_powerups(plane_shooter_view_t *view, float elapsed) {
  view->powerup_spawn_timer += elapsed;
  if (!view->boss.active && !view->boss.pending) {
    if (view->powerup_spawn_timer >= view->powerup_spawn_interval) {
      spawn_powerup(view);
      view->powerup_spawn_timer = 0.0f;
      view->powerup_spawn_interval = rand_range(
          PLANE_SHOOTER_POWERUP_SPAWN_MIN, PLANE_SHOOTER_POWERUP_SPAWN_MAX);
    }
  }

  float player_top = view->player_y - PLANE_SHOOTER_PLAYER_HEIGHT / 2.0f;
  float player_left = view->player_x;

  for (int i = 0; i < PLANE_SHOOTER_MAX_POWERUPS; ++i) {
    plane_shooter_powerup_t *p = &view->powerups[i];
    lv_obj_t *obj = view->ui.powerups[i];
    if (!p->active) {
      continue;
    }
    p->x -= p->speed;
    if (p->x + p->size < 0) {
      p->active = false;
      hide_object(obj, true);
      continue;
    }
    lv_obj_set_pos(obj, (lv_coord_t)p->x, (lv_coord_t)p->y);

    if (intersects(player_left, player_top, PLANE_SHOOTER_PLAYER_WIDTH,
                   PLANE_SHOOTER_PLAYER_HEIGHT, p->x, p->y, p->size, p->size)) {
      apply_powerup(view, p->type);
      p->active = false;
      hide_object(obj, true);
    }
  }
}

static void update_bullets(plane_shooter_view_t *view, float elapsed) {
  (void)elapsed;
  for (int i = 0; i < PLANE_SHOOTER_MAX_BULLETS; ++i) {
    plane_shooter_bullet_t *bullet = &view->bullets[i];
    lv_obj_t *obj = view->ui.bullets[i];
    if (!bullet->active) {
      continue;
    }
    bullet->x += bullet->speed;
    if (bullet->x > LV_HOR_RES) {
      bullet->active = false;
      hide_object(obj, true);
      lv_obj_set_style_shadow_width(obj, 0, 0);
      continue;
    }
    lv_obj_set_pos(obj, (lv_coord_t)bullet->x,
                   (lv_coord_t)(bullet->y - bullet->height / 2));
    bool canceled = false;
    for (int k = 0; k < PLANE_SHOOTER_MAX_ENEMY_BULLETS; ++k) {
      plane_shooter_enemy_bullet_t *eb = &view->enemy_bullets[k];
      lv_obj_t *eb_obj = view->ui.enemy_bullets[k];
      if (!eb->active) {
        continue;
      }
      if (intersects(bullet->x, bullet->y - (bullet->height / 2.0f),
                     bullet->width, bullet->height, eb->x, eb->y,
                     PLANE_SHOOTER_ENEMY_BULLET_WIDTH,
                     PLANE_SHOOTER_ENEMY_BULLET_HEIGHT)) {
        bullet->active = false;
        hide_object(obj, true);
        lv_obj_set_style_shadow_width(obj, 0, 0);
        eb->active = false;
        hide_object(eb_obj, true);
        canceled = true;
        break;
      }
    }
    if (canceled) {
      continue;
    }
    bool hit = false;
    for (int j = 0; j < PLANE_SHOOTER_MAX_ENEMIES; ++j) {
      plane_shooter_enemy_t *enemy = &view->enemies[j];
      if (!enemy->active) {
        continue;
      }
      if (intersects(bullet->x, bullet->y - (bullet->height / 2.0f),
                     bullet->width, bullet->height, enemy->x, enemy->y,
                     enemy->width, enemy->height)) {
        enemy->health -= 1;
        enemy->hit_timer = 180.0f;
        if (!bullet->is_laser) {
          bullet->active = false;
          hide_object(obj, true);
        }
        hit = true;
        if (enemy->health <= 0) {
          enemy->active = false;
          hide_object(view->ui.enemies[j], true);
           spawn_explosion(view, enemy->x + enemy->width / 2.0f,
                           enemy->y + enemy->height / 2.0f);
          int score = 10;
          switch (enemy->type) {
          case PLANE_SHOOTER_ENEMY_BIG:
            score = 25;
            break;
          case PLANE_SHOOTER_ENEMY_SHOOTER:
            score = 20;
            break;
          case PLANE_SHOOTER_ENEMY_KAMIKAZE:
            score = 15;
            break;
          default:
            score = 10;
            break;
          }
          add_score(view, score);
          if (!bullet->is_laser) {
            set_status_text(view, "击中", false);
          }
        } else {
          if (!bullet->is_laser) {
            set_status_text(view, "敌人受伤", false);
          }
        }
        if (bullet->is_laser) {
          continue;
        }
        break;
      }
    }
    if (hit && !bullet->is_laser) {
      continue;
    }
    if (view->boss.active && !view->boss.defeated) {
      for (int t = 0; t < PLANE_SHOOTER_MAX_BOSS_TURRETS; ++t) {
        plane_shooter_boss_turret_t *tur = &view->boss.turrets[t];
        if (!tur->active) {
          continue;
        }
        float tx = view->boss.x + tur->offset_x;
        float ty = view->boss.y + tur->offset_y;
        if (intersects(bullet->x, bullet->y - (bullet->height / 2.0f),
                       bullet->width, bullet->height, tx, ty, 16.0f, 16.0f)) {
          if (!bullet->is_laser) {
            bullet->active = false;
            hide_object(obj, true);
            lv_obj_set_style_shadow_width(obj, 0, 0);
          }
          hit = boss_turret_take_hit(view, t, 1);
          if (bullet->is_laser) {
            continue;
          }
          break;
        }
      }
      if (!hit &&
          intersects(bullet->x, bullet->y - (bullet->height / 2.0f),
                     bullet->width, bullet->height, view->boss.x, view->boss.y,
                     view->boss.width, view->boss.height)) {
        if (!bullet->is_laser) {
          bullet->active = false;
          hide_object(obj, true);
          lv_obj_set_style_shadow_width(obj, 0, 0);
        }
        hit = true;
        boss_take_hit(view, 1);
        if (!bullet->is_laser) {
          continue;
        }
      }
    }
  }
}

static void update_enemies(plane_shooter_view_t *view, float elapsed) {
  for (int i = 0; i < PLANE_SHOOTER_MAX_ENEMIES; ++i) {
    plane_shooter_enemy_t *enemy = &view->enemies[i];
    lv_obj_t *obj = view->ui.enemies[i];
    if (!enemy->active) {
      continue;
    }
    float center_x = enemy->x + enemy->width / 2.0f;
    float center_y = enemy->y + enemy->height / 2.0f;
    float player_center_x = view->player_x + PLANE_SHOOTER_PLAYER_WIDTH / 2.0f;
    float player_center_y = view->player_y;

    if (enemy->type == PLANE_SHOOTER_ENEMY_KAMIKAZE) {
      float dx = player_center_x - center_x;
      float dy = player_center_y - center_y;
      float len = sqrtf(dx * dx + dy * dy);
      if (len < 1.0f) {
        len = 1.0f;
      }
      float vx = (dx / len) * enemy->speed;
      float vy = (dy / len) * enemy->speed;
      enemy->x += vx;
      enemy->y += vy;
    } else {
      enemy->x -= enemy->speed;
    }
    if (enemy->x + enemy->width < 0) {
      enemy->active = false;
      hide_object(obj, true);
      continue;
    }
    lv_obj_set_pos(obj, (lv_coord_t)enemy->x, (lv_coord_t)enemy->y);

    if (enemy->hit_timer > 0.0f) {
      enemy->hit_timer -= elapsed;
      if ((int)(enemy->hit_timer / 40.0f) % 2 == 0) {
        lv_obj_set_style_bg_opa(obj, LV_OPA_80, 0);
        lv_obj_set_style_border_color(obj, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_border_width(obj, 2, 0);
      } else {
        lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(obj, 0, 0);
      }
    } else {
      lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
      lv_obj_set_style_border_width(obj, 0, 0);
    }

    if (enemy->type == PLANE_SHOOTER_ENEMY_SHOOTER ||
        enemy->type == PLANE_SHOOTER_ENEMY_MISSILE) {
      enemy->shoot_timer -= elapsed;
      if (enemy->shoot_timer <= 0.0f) {
        maybe_enemy_shoot(view, enemy);
      }
    }

    float player_top = view->player_y - PLANE_SHOOTER_PLAYER_HEIGHT / 2.0f;
    float player_left = view->player_x;
    if (intersects(player_left, player_top, PLANE_SHOOTER_PLAYER_WIDTH,
                   PLANE_SHOOTER_PLAYER_HEIGHT, enemy->x, enemy->y,
                   enemy->width, enemy->height)) {
      float player_center_x =
          view->player_x + PLANE_SHOOTER_PLAYER_WIDTH / 2.0f;
      spawn_explosion(view, player_center_x, view->player_y);
      enemy->active = false;
      hide_object(obj, true);
      if (view->shield_active) {
        view->shield_active = false;
        view->shield_hits = 0;
        set_status_text(view, "护盾被撞碎", false);
      } else {
        handle_player_hit(view);
      }
      if (view->state == PLANE_SHOOTER_STATE_GAME_OVER) {
        break;
      }
    }
    if (view->boss.active && !view->boss.defeated &&
        enemy->type != PLANE_SHOOTER_ENEMY_KAMIKAZE && !enemy->from_boss) {
      float boss_left = view->boss.x;
      float boss_top = view->boss.y;
      if (intersects(boss_left, boss_top, view->boss.width, view->boss.height,
                     enemy->x, enemy->y, enemy->width, enemy->height)) {
        enemy->active = false;
        hide_object(obj, true);
      }
    }
  }
}

static void update_explosions(plane_shooter_view_t *view, float elapsed) {
  for (int i = 0; i < PLANE_SHOOTER_MAX_EXPLOSIONS; ++i) {
    plane_shooter_explosion_t *exp = &view->explosions[i];
    lv_obj_t *obj = view->ui.explosions[i];
    if (!exp->active) {
      continue;
    }
    exp->life -= elapsed;
    if (exp->life <= 0.0f) {
      exp->active = false;
      hide_object(obj, true);
      continue;
    }
    float ratio = exp->life / PLANE_SHOOTER_EXPLOSION_DURATION;
    float size = 8.0f + (1.0f - ratio) * 20.0f;
    lv_obj_set_pos(obj, (lv_coord_t)(exp->x - size / 2.0f),
                   (lv_coord_t)(exp->y - size / 2.0f));
    lv_obj_set_size(obj, (lv_coord_t)size, (lv_coord_t)size);
    lv_obj_set_style_bg_opa(obj, (lv_opa_t)(LV_OPA_50 + ratio * LV_OPA_50), 0);
  }
}

static void update_player_motion(plane_shooter_view_t *view) {
  float dir = 0.0f;
  float dir_x = 0.0f;
  if (view->move_up) {
    dir -= 1.0f;
  }
  if (view->move_down) {
    dir += 1.0f;
  }
  if (view->move_left) {
    dir_x -= 1.0f;
  }
  if (view->move_right) {
    dir_x += 1.0f;
  }

  view->player_y += dir * PLANE_SHOOTER_PLAYER_SPEED;
  view->player_x += dir_x * PLANE_SHOOTER_PLAYER_SPEED;

  float min_y = PLANE_SHOOTER_PLAYER_HEIGHT / 2.0f + 10.0f;
  float max_y = LV_VER_RES - PLANE_SHOOTER_PLAYER_HEIGHT / 2.0f - 10.0f;
  view->player_y = clampf(view->player_y, min_y, max_y);
  float min_x = 6.0f;
  float max_x = LV_HOR_RES - PLANE_SHOOTER_PLAYER_WIDTH - 6.0f;
  view->player_x = clampf(view->player_x, min_x, max_x);

  update_player_visual(view, dir);
  update_shield_visual(view);
}

static void update_status_timer(plane_shooter_view_t *view, float elapsed) {
  if (!view || view->status_timer <= 0.0f) {
    return;
  }
  view->status_timer -= elapsed;
  if (view->status_timer <= 0.0f && view->ui.status_label) {
    lv_obj_add_flag(view->ui.status_label, LV_OBJ_FLAG_HIDDEN);
  }
}

static void update_pause_menu_focus(plane_shooter_view_t *view) {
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

void plane_shooter_view_update_boss_hp(plane_shooter_view_t *self) {
  if (!self || !self->ui.boss_hp_label) {
    return;
  }
  if (!self->boss.active || self->boss.defeated) {
    hide_object(self->ui.boss_hp_label, true);
    return;
  }
  char buf[64];
  snprintf(buf, sizeof(buf), "BOSS %d/%d", self->boss.health,
           self->boss.max_health);
  lv_label_set_text(self->ui.boss_hp_label, buf);
  hide_object(self->ui.boss_hp_label, false);
}

static void maybe_enemy_shoot(plane_shooter_view_t *view,
                              plane_shooter_enemy_t *enemy) {
  if (!view || !enemy) {
    return;
  }
  if (PLANE_SHOOTER_TEST_DISABLE_BOSS_BULLETS) {
    enemy->shoot_timer = PLANE_SHOOTER_ENEMY_SHOOT_INTERVAL;
    return;
  }
  float start_x = enemy->x - 2.0f;
  float start_y = enemy->y + enemy->height / 2.0f;
  float vx = -PLANE_SHOOTER_ENEMY_BULLET_SPEED;
  float vy = 0.0f;

  if (enemy->type == PLANE_SHOOTER_ENEMY_MISSILE) {
    float player_center_x = view->player_x + PLANE_SHOOTER_PLAYER_WIDTH / 2.0f;
    float player_center_y = view->player_y;
    float dx = player_center_x - start_x;
    float dy = player_center_y - start_y;
    float len = sqrtf(dx * dx + dy * dy);
    if (len > 1.0f) {
      vx = (dx / len) * PLANE_SHOOTER_ENEMY_BULLET_SPEED * 1.1f;
      vy = (dy / len) * PLANE_SHOOTER_ENEMY_BULLET_SPEED * 1.1f;
    }
  }

  spawn_enemy_bullet(view, start_x, start_y, vx, vy, false);
  float interval =
      PLANE_SHOOTER_ENEMY_SHOOT_INTERVAL - view->difficulty_level * 80.0f;
  interval = clampf(interval, 420.0f, PLANE_SHOOTER_ENEMY_SHOOT_INTERVAL);
  if (enemy->type == PLANE_SHOOTER_ENEMY_BIG) {
    interval *= 0.8f;
  }
  enemy->shoot_timer = interval;
}

static void update_enemy_bullets(plane_shooter_view_t *view, float elapsed) {
  float player_top = view->player_y - PLANE_SHOOTER_PLAYER_HEIGHT / 2.0f;
  float player_left = view->player_x;
  for (int i = 0; i < PLANE_SHOOTER_MAX_ENEMY_BULLETS; ++i) {
    plane_shooter_enemy_bullet_t *b = &view->enemy_bullets[i];
    lv_obj_t *obj = view->ui.enemy_bullets[i];
    if (!b->active) {
      continue;
    }
    b->x += b->speed_x;
    b->y += b->speed_y;
    if (b->x < -20 || b->y < -20 || b->y > LV_VER_RES + 20) {
      b->active = false;
      hide_object(obj, true);
      continue;
    }
    lv_obj_set_pos(obj, (lv_coord_t)b->x, (lv_coord_t)b->y);
    if (intersects(player_left, player_top, PLANE_SHOOTER_PLAYER_WIDTH,
                   PLANE_SHOOTER_PLAYER_HEIGHT, b->x, b->y,
                   PLANE_SHOOTER_ENEMY_BULLET_WIDTH,
                   PLANE_SHOOTER_ENEMY_BULLET_HEIGHT)) {
      b->active = false;
      hide_object(obj, true);
      if (view->shield_active) {
        view->shield_hits++;
        if (view->shield_hits >= 6) {
          view->shield_active = false;
          view->shield_hits = 0;
          set_status_text(view, "护盾耗尽", false);
        } else {
          set_status_text(view, "护盾阻挡子弹", false);
        }
      } else {
        handle_player_hit(view);
      }
    } else if (!b->from_boss && view->boss.active && !view->boss.defeated &&
               intersects(view->boss.x, view->boss.y, view->boss.width,
                          view->boss.height, b->x, b->y,
                          PLANE_SHOOTER_ENEMY_BULLET_WIDTH,
                          PLANE_SHOOTER_ENEMY_BULLET_HEIGHT)) {
      b->active = false;
      hide_object(obj, true);
    }
  }
}

plane_shooter_view_t *plane_shooter_view_create(lv_obj_t *root) {
  style_utils_set_root_style(root);
  plane_shooter_view_t *view =
      (plane_shooter_view_t *)calloc(1, sizeof(plane_shooter_view_t));
  LV_ASSERT_MALLOC(view);

  lv_obj_t *cont = lv_obj_create(root);
  style_utils_set_main_cont_style(cont);
  lv_obj_set_size(cont, LV_HOR_RES, LV_VER_RES);
  lv_obj_set_style_pad_all(cont, 0, 0);
  lv_obj_set_style_border_width(cont, 0, 0);
  lv_obj_clear_flag(cont, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(cont, lv_color_hex(0x061428), 0);
  view->ui.cont = cont;

  lv_obj_t *game_area = lv_obj_create(cont);
  lv_obj_set_size(game_area, LV_HOR_RES, LV_VER_RES);
  lv_obj_clear_flag(game_area, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_border_width(game_area, 0, 0);
  lv_obj_set_style_radius(game_area, 0, 0);
  lv_obj_set_style_bg_color(game_area, lv_color_hex(0x0F1E3D), 0);
  lv_obj_set_style_pad_all(game_area, 0, 0);
  view->ui.game_area = game_area;

  lv_obj_t *star_layer = lv_obj_create(game_area);
  lv_obj_set_size(star_layer, LV_HOR_RES, LV_VER_RES);
  lv_obj_clear_flag(star_layer, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_border_width(star_layer, 0, 0);
  lv_obj_set_style_bg_opa(star_layer, LV_OPA_TRANSP, 0);
  lv_obj_set_style_pad_all(star_layer, 0, 0);
  view->ui.star_layer = star_layer;

  for (int i = 0; i < PLANE_SHOOTER_MAX_STARS; ++i) {
    lv_obj_t *star = lv_obj_create(star_layer);
    lv_obj_set_style_bg_color(star, lv_color_hex(0xF5F7FA), 0);
    lv_obj_set_style_border_width(star, 0, 0);
    lv_obj_set_style_radius(star, LV_RADIUS_CIRCLE, 0);
    lv_obj_clear_flag(star, LV_OBJ_FLAG_SCROLLABLE);
    view->ui.stars[i] = star;
  }

  lv_obj_t *player = lv_obj_create(game_area);
  lv_obj_set_size(player, PLANE_SHOOTER_PLAYER_WIDTH,
                  PLANE_SHOOTER_PLAYER_HEIGHT);
  lv_obj_set_style_bg_color(player, lv_color_hex(0x4FC3F7), 0);
  lv_obj_set_style_radius(player, 6, 0);
  lv_obj_set_style_border_width(player, 0, 0);
  lv_obj_clear_flag(player, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.player = player;

  lv_obj_t *shield = lv_obj_create(game_area);
  lv_obj_set_style_radius(shield, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(shield, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_color(shield, lv_color_hex(0x29B6F6), 0);
  lv_obj_set_style_border_width(shield, 3, 0);
  lv_obj_add_flag(shield, LV_OBJ_FLAG_HIDDEN);
  lv_obj_clear_flag(shield, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.shield = shield;

  for (int i = 0; i < PLANE_SHOOTER_MAX_BULLETS; ++i) {
    lv_obj_t *bullet = lv_obj_create(game_area);
    lv_obj_set_style_bg_color(bullet, lv_color_hex(0xFFEB3B), 0);
    lv_obj_set_style_border_width(bullet, 0, 0);
    lv_obj_set_size(bullet, PLANE_SHOOTER_BULLET_WIDTH,
                    PLANE_SHOOTER_BULLET_HEIGHT);
    lv_obj_add_flag(bullet, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(bullet, LV_OBJ_FLAG_SCROLLABLE);
    view->ui.bullets[i] = bullet;
  }

  for (int i = 0; i < PLANE_SHOOTER_MAX_ENEMY_BULLETS; ++i) {
    lv_obj_t *bullet = lv_obj_create(game_area);
    lv_obj_set_style_bg_color(bullet, lv_color_hex(0xFF5252), 0);
    lv_obj_set_style_border_width(bullet, 0, 0);
    lv_obj_set_size(bullet, PLANE_SHOOTER_ENEMY_BULLET_WIDTH,
                    PLANE_SHOOTER_ENEMY_BULLET_HEIGHT);
    lv_obj_add_flag(bullet, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(bullet, LV_OBJ_FLAG_SCROLLABLE);
    view->ui.enemy_bullets[i] = bullet;
  }

  for (int i = 0; i < PLANE_SHOOTER_MAX_POWERUPS; ++i) {
    lv_obj_t *powerup = lv_obj_create(game_area);
    lv_obj_set_style_bg_color(powerup, lv_color_hex(0xFFCC00), 0);
    lv_obj_set_style_radius(powerup, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(powerup, 0, 0);
    lv_obj_add_flag(powerup, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(powerup, LV_OBJ_FLAG_SCROLLABLE);
    view->ui.powerups[i] = powerup;
  }

  for (int i = 0; i < PLANE_SHOOTER_MAX_ENEMIES; ++i) {
    lv_obj_t *enemy = lv_obj_create(game_area);
    lv_obj_set_style_bg_color(enemy, lv_color_hex(0xFF7043), 0);
    lv_obj_set_style_border_width(enemy, 0, 0);
    lv_obj_set_style_radius(enemy, 4, 0);
    lv_obj_add_flag(enemy, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(enemy, LV_OBJ_FLAG_SCROLLABLE);
    view->ui.enemies[i] = enemy;
  }

  for (int i = 0; i < PLANE_SHOOTER_MAX_EXPLOSIONS; ++i) {
    lv_obj_t *explosion = lv_obj_create(game_area);
    lv_obj_set_style_bg_color(explosion, lv_color_hex(0xFFC107), 0);
    lv_obj_set_style_border_width(explosion, 0, 0);
    lv_obj_set_style_radius(explosion, LV_RADIUS_CIRCLE, 0);
    lv_obj_add_flag(explosion, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(explosion, LV_OBJ_FLAG_SCROLLABLE);
    view->ui.explosions[i] = explosion;
  }

  lv_obj_t *score_label = lv_label_create(cont);
  lv_obj_set_style_text_font(score_label, system_get_text_font(), 0);
  lv_obj_set_style_bg_opa(score_label, LV_OPA_60, 0);
  lv_obj_set_style_bg_color(score_label, lv_color_hex(0x000000), 0);
  lv_obj_set_style_text_color(score_label, lv_color_hex(0xFFFFFF), 0);
  lv_obj_set_style_radius(score_label, 8, 0);
  lv_obj_set_style_pad_hor(score_label, 10, 0);
  lv_obj_set_style_pad_ver(score_label, 6, 0);
  lv_obj_align(score_label, LV_ALIGN_TOP_LEFT, 8, 8);
  view->ui.score_label = score_label;

  lv_obj_t *lives_label = lv_label_create(cont);
  lv_obj_set_style_text_font(lives_label, system_get_text_font(), 0);
  lv_obj_set_style_bg_opa(lives_label, LV_OPA_60, 0);
  lv_obj_set_style_bg_color(lives_label, lv_color_hex(0x1B5E20), 0);
  lv_obj_set_style_text_color(lives_label, lv_color_hex(0xFFFFFF), 0);
  lv_obj_set_style_radius(lives_label, 8, 0);
  lv_obj_set_style_pad_hor(lives_label, 10, 0);
  lv_obj_set_style_pad_ver(lives_label, 6, 0);
  lv_obj_align(lives_label, LV_ALIGN_TOP_RIGHT, -8, 8);
  view->ui.lives_label = lives_label;

  lv_obj_t *status_label = lv_label_create(cont);
  lv_obj_set_style_text_font(status_label, system_get_text_font(), 0);
  lv_obj_set_style_bg_opa(status_label, LV_OPA_70, 0);
  lv_obj_set_style_bg_color(status_label, lv_color_hex(0x000000), 0);
  lv_obj_set_style_text_color(status_label, lv_color_hex(0xFFFFFF), 0);
  lv_obj_set_style_radius(status_label, 10, 0);
  lv_obj_set_style_pad_hor(status_label, 14, 0);
  lv_obj_set_style_pad_ver(status_label, 8, 0);
  lv_obj_align(status_label, LV_ALIGN_BOTTOM_MID, 0, -16);
  view->ui.status_label = status_label;

  lv_obj_t *boss = lv_obj_create(game_area);
  lv_obj_set_style_bg_color(boss, lv_color_hex(0xF06292), 0);
  lv_obj_set_style_border_width(boss, 0, 0);
  lv_obj_set_size(boss, PLANE_SHOOTER_BOSS_WIDTH, PLANE_SHOOTER_BOSS_HEIGHT);
  lv_obj_add_flag(boss, LV_OBJ_FLAG_HIDDEN);
  lv_obj_clear_flag(boss, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.boss = boss;

  for (int i = 0; i < PLANE_SHOOTER_MAX_BOSS_TURRETS; ++i) {
    lv_obj_t *turret = lv_obj_create(game_area);
    lv_obj_set_style_bg_color(turret, lv_color_hex(0xFFB300), 0);
    lv_obj_set_style_border_width(turret, 0, 0);
    lv_obj_set_style_radius(turret, 6, 0);
    lv_obj_set_size(turret, 16, 16);
    lv_obj_add_flag(turret, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(turret, LV_OBJ_FLAG_SCROLLABLE);
    view->ui.boss_turrets[i] = turret;
  }

  lv_obj_t *boss_hp_label = lv_label_create(cont);
  lv_obj_set_style_text_font(boss_hp_label, system_get_text_font(), 0);
  lv_obj_set_style_bg_opa(boss_hp_label, LV_OPA_70, 0);
  lv_obj_set_style_bg_color(boss_hp_label, lv_color_hex(0x8E24AA), 0);
  lv_obj_set_style_text_color(boss_hp_label, lv_color_hex(0xFFFFFF), 0);
  lv_obj_set_style_radius(boss_hp_label, 10, 0);
  lv_obj_set_style_pad_hor(boss_hp_label, 12, 0);
  lv_obj_set_style_pad_ver(boss_hp_label, 6, 0);
  lv_obj_align(boss_hp_label, LV_ALIGN_TOP_MID, 0, 32);
  lv_obj_add_flag(boss_hp_label, LV_OBJ_FLAG_HIDDEN);
  view->ui.boss_hp_label = boss_hp_label;

  lv_obj_t *boss_warning = lv_label_create(cont);
  lv_label_set_text(boss_warning, "!!!警告!!!\nBOSS 即将来袭!");
  lv_obj_set_style_text_font(boss_warning, system_get_text_font(), 0);
  lv_obj_set_style_text_color(boss_warning, lv_color_hex(0xFF5252), 0);
  lv_obj_set_style_text_align(boss_warning, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_bg_opa(boss_warning, LV_OPA_80, 0);
  lv_obj_set_style_bg_color(boss_warning, lv_color_hex(0x000000), 0);
  lv_obj_set_style_radius(boss_warning, 12, 0);
  lv_obj_set_style_pad_hor(boss_warning, 20, 0);
  lv_obj_set_style_pad_ver(boss_warning, 16, 0);
  lv_obj_align(boss_warning, LV_ALIGN_CENTER, 0, 0);
  lv_obj_add_flag(boss_warning, LV_OBJ_FLAG_HIDDEN);
  lv_obj_clear_flag(boss_warning, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.boss_warning = boss_warning;

  lv_obj_t *pause_layer = lv_obj_create(cont);
  lv_obj_set_size(pause_layer, LV_HOR_RES, LV_VER_RES);
  lv_obj_set_style_bg_color(pause_layer, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(pause_layer, LV_OPA_60, 0);
  lv_obj_set_style_border_width(pause_layer, 0, 0);
  lv_obj_set_style_pad_all(pause_layer, 0, 0);
  lv_obj_add_flag(pause_layer, LV_OBJ_FLAG_HIDDEN);
  lv_obj_clear_flag(pause_layer, LV_OBJ_FLAG_SCROLLABLE);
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
  lv_obj_set_style_text_font(pause_title, system_get_text_font(), 0);
  lv_obj_set_style_text_color(pause_title, lv_color_hex(0xE5E7EB), 0);

  lv_obj_t *continue_btn = lv_btn_create(pause_panel);
  lv_obj_set_size(continue_btn, 180, 30);
  lv_obj_t *continue_label = lv_label_create(continue_btn);
  lv_label_set_text(continue_label, "继续");
  lv_obj_center(continue_label);
  view->ui.pause_continue_btn = continue_btn;

  lv_obj_t *help_btn = lv_btn_create(pause_panel);
  lv_obj_set_size(help_btn, 180, 30);
  lv_obj_t *help_label = lv_label_create(help_btn);
  lv_label_set_text(help_label, "游戏帮助");
  lv_obj_center(help_label);
  view->ui.pause_help_btn = help_btn;

  lv_obj_t *exit_btn = lv_btn_create(pause_panel);
  lv_obj_set_size(exit_btn, 180, 30);
  lv_obj_t *exit_label = lv_label_create(exit_btn);
  lv_label_set_text(exit_label, "退出游戏");
  lv_obj_center(exit_label);
  view->ui.pause_exit_btn = exit_btn;

  lv_obj_t *help_layer = lv_obj_create(cont);
  lv_obj_set_size(help_layer, LV_HOR_RES, LV_VER_RES);
  lv_obj_set_style_bg_color(help_layer, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(help_layer, LV_OPA_60, 0);
  lv_obj_set_style_border_width(help_layer, 0, 0);
  lv_obj_set_style_pad_all(help_layer, 0, 0);
  lv_obj_add_flag(help_layer, LV_OBJ_FLAG_HIDDEN);
  lv_obj_clear_flag(help_layer, LV_OBJ_FLAG_SCROLLABLE);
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
  lv_obj_set_style_text_font(help_title, system_get_text_font(), 0);
  lv_obj_set_style_text_color(help_title, lv_color_hex(0xE5E7EB), 0);

  lv_obj_t *help_text = lv_label_create(help_panel);
  const char *main_key = get_main_key_name();
  const char *horizontal_hint;
  if (system_get_device_type() == SYSTEM_DEVICE_TYPE_GEN_5) {
    horizontal_hint = "";
  } else {
    horizontal_hint = "←→键：左右移动\n";
  }
  char help_buf[768];
  snprintf(help_buf, sizeof(help_buf),
           "【操作说明】\n\n"
           "↑↓键：上下移动\n"
           "%s"
           "%s：射击/确认\n"
           "开关键：暂停菜单\n\n"
           "【道具说明】\n\n"
           "紫色：散弹（3发）\n"
           "绿色：生命+1\n"
           "蓝色：护盾\n"
           "橙色：激光（穿透）\n"
           "金色：无敌状态\n\n"
           "【敌人说明】\n\n"
           "红色：小敌机\n"
           "深红：大敌机\n"
           "棕色：射击敌机\n"
           "粉色：自爆敌机\n"
           "紫色：导弹敌机\n\n"
           "【玩法提示】\n\n"
           "• 连续击杀获得分数加成\n"
           "• 清空敌机后出现BOSS\n"
           "• 拾取道具增强火力\n"
           "• 保护好你的飞机！",
           horizontal_hint, main_key);
  lv_label_set_text(help_text, help_buf);
  lv_obj_set_style_text_font(help_text, system_get_text_font(),0);
  lv_obj_set_style_text_color(help_text, lv_color_hex(0xFFFFFF), 0);
  lv_obj_set_style_text_align(help_text, LV_TEXT_ALIGN_LEFT, 0);
  lv_obj_set_width(help_text, LV_PCT(90));

  view->game_timer =
      lv_timer_create(plane_shooter_timer_cb, PLANE_SHOOTER_TIMER_PERIOD, view);

  view->help_scroll_timer = lv_timer_create(help_scroll_timer_cb, 50, view);
  lv_timer_pause(view->help_scroll_timer);

  plane_shooter_view_start_game(view);

  // plane_shooter_view_set_firing(view, true);

  view->high_score = system_get_preference_int(PLANE_SHOOTER_HIGH_SCORE_KEY, 0);
  return view;
}

void plane_shooter_view_delete(plane_shooter_view_t *self) {
  if (!self) {
    return;
  }
  if (self->game_timer) {
    lv_timer_delete(self->game_timer);
  }
  if (self->help_scroll_timer) {
    lv_timer_delete(self->help_scroll_timer);
  }
  free(self);
}

void plane_shooter_view_start_game(plane_shooter_view_t *self) {
  if (!self) {
    return;
  }
  
  self->state = PLANE_SHOOTER_STATE_READY;
  self->score = 0;
  self->move_up = false;
  self->move_down = false;
  self->move_left = false;
  self->move_right = false;
  self->lives = PLANE_SHOOTER_MAX_LIVES;
  self->firing = false;
  self->fire_cooldown = 0.0f;
  self->spread_active = false;
  self->spread_timer = 0.0f;
  self->laser_active = false;
  self->laser_timer = 0.0f;
  self->combo_count = 0;
  self->combo_timer = 0.0f;
  self->shield_active = false;
  self->shield_timer = 0.0f;
  self->invincible_active = false;
  self->invincible_timer = 0.0f;
  self->help_scrolling = false;
  self->help_scroll_dir = 0;
  self->status_timer = 0.0f;
  self->pause_menu_visible = false;
  self->pause_menu_index = 0;
  self->boss.active = false;
  self->boss.entering = false;
  self->boss.defeated = false;
  self->boss.pending = PLANE_SHOOTER_TEST_FORCE_BOSS;
  self->boss.type = PLANE_SHOOTER_BOSS_TYPE_BASIC;
  self->boss.width = PLANE_SHOOTER_BOSS_WIDTH;
  self->boss.height = PLANE_SHOOTER_BOSS_HEIGHT;
  self->boss.speed = PLANE_SHOOTER_BOSS_SPEED;
  self->boss.max_health = PLANE_SHOOTER_BOSS_HEALTH;
  self->boss.health = self->boss.max_health;
  self->boss.fire_timer = PLANE_SHOOTER_BOSS_FIRE_INTERVAL;
  self->boss.minion_timer = PLANE_SHOOTER_BOSS_MINION_INTERVAL;
  self->player_x = PLANE_SHOOTER_PLAYER_X;
  self->player_y = LV_VER_RES / 2.0f;
  self->spawn_timer = 0.0f;
  self->difficulty_level = PLANE_SHOOTER_TEST_START_DIFFICULTY;
  self->difficulty_timer = 0.0f;
  self->boss_count = 0;
  self->boss_cooldown_timer = 0.0f;
  self->enemies_defeated_for_boss = 0;
  self->spawn_interval =
      rand_range(spawn_interval_min(self), spawn_interval_max(self));
  self->powerup_spawn_timer = 0.0f;
  self->powerup_spawn_interval = rand_range(PLANE_SHOOTER_POWERUP_SPAWN_MIN,
                                             PLANE_SHOOTER_POWERUP_SPAWN_MAX);
  reset_entities(self);
  init_starfield(self);
  update_player_visual(self, 0.0f);
  update_score_label(self);
  update_lives_label(self);
  const char *main_key = get_main_key_name();
  char buf[64];
  snprintf(buf, sizeof(buf), "上下键移动，%s暂停", main_key);
  set_status_text(self, buf, false);

}

void plane_shooter_view_pause_game(plane_shooter_view_t *self) {
  if (!self || self->state != PLANE_SHOOTER_STATE_PLAYING) {
    return;
  }
  self->state = PLANE_SHOOTER_STATE_PAUSED;
  set_status_text(self, "已暂停", false);
}

void plane_shooter_view_resume_game(plane_shooter_view_t *self) {
  if (!self) {
    return;
  }
  if (self->state == PLANE_SHOOTER_STATE_GAME_OVER) {
    return;
  }
  self->state = PLANE_SHOOTER_STATE_PLAYING;
  set_status_text(self, "战斗中...", true);
}

void plane_shooter_view_toggle_pause(plane_shooter_view_t *self) {
  if (!self) {
    return;
  }
  if (self->state == PLANE_SHOOTER_STATE_PLAYING) {
    plane_shooter_view_pause_game(self);
    plane_shooter_view_set_firing(self, false);
  } else if (self->state == PLANE_SHOOTER_STATE_PAUSED ||
             self->state == PLANE_SHOOTER_STATE_READY) {
    plane_shooter_view_resume_game(self);
    plane_shooter_view_set_firing(self, true);
  } else if (self->state == PLANE_SHOOTER_STATE_GAME_OVER) {
    plane_shooter_view_start_game(self);
    plane_shooter_view_set_firing(self, true);
  }
}

void plane_shooter_view_show_pause_menu(plane_shooter_view_t *self) {
  if (!self) {
    return;
  }
  if (self->state == PLANE_SHOOTER_STATE_PLAYING) {
    plane_shooter_view_pause_game(self);
  }
  self->pause_menu_visible = true;
  self->pause_menu_index = 0;
  update_pause_menu_focus(self);
  hide_object(self->ui.pause_layer, false);
}

void plane_shooter_view_hide_pause_menu(plane_shooter_view_t *self) {
  if (!self) {
    return;
  }
  self->pause_menu_visible = false;
  hide_object(self->ui.pause_layer, true);
}

void plane_shooter_view_show_help(plane_shooter_view_t *self) {
  if (!self) {
    return;
  }
  self->pause_menu_visible = false;
  hide_object(self->ui.pause_layer, true);
  hide_object(self->ui.help_layer, false);
}

void plane_shooter_view_hide_help(plane_shooter_view_t *self) {
  if (!self) {
    return;
  }
  hide_object(self->ui.help_layer, true);
  hide_object(self->ui.pause_layer, false);
  self->pause_menu_visible = true;
  self->pause_menu_index = 0;
  update_pause_menu_focus(self);
}

void plane_shooter_view_scroll_help(plane_shooter_view_t *self, int dir) {
  if (!self || !self->ui.help_panel) {
    return;
  }
  int32_t scroll_y = lv_obj_get_scroll_y(self->ui.help_panel);
  if (scroll_y <= 0 && dir < 0) {
    return;
  }
  if (lv_obj_get_scroll_bottom(self->ui.help_panel) <= 0 && dir > 0) {
    return;
  }
  lv_obj_scroll_by(self->ui.help_panel, 0, -dir * 20, LV_ANIM_ON);
}

bool plane_shooter_view_is_help_visible(plane_shooter_view_t *self) {
  if (!self) {
    return false;
  }
  return !lv_obj_has_flag(self->ui.help_layer, LV_OBJ_FLAG_HIDDEN);
}

static void help_scroll_timer_cb(lv_timer_t *timer) {
  plane_shooter_view_t *view =
      (plane_shooter_view_t *)lv_timer_get_user_data(timer);
  if (!view || !plane_shooter_view_is_help_visible(view)) {
    lv_timer_pause(timer);
    view->help_scrolling = false;
    return;
  }
  if (view->help_scroll_dir != 0) {
    plane_shooter_view_scroll_help(view, view->help_scroll_dir);
  }
}

void plane_shooter_view_pause_menu_next(plane_shooter_view_t *self, int dir) {
  if (!self || !self->pause_menu_visible) {
    return;
  }
  int next = self->pause_menu_index + dir;
  if (next < 0) {
    next = 2;
  } else if (next > 2) {
    next = 0;
  }
  self->pause_menu_index = next;
  update_pause_menu_focus(self);
}

bool plane_shooter_view_pause_menu_confirm(plane_shooter_view_t *self) {
  if (!self || !self->pause_menu_visible) {
    return false;
  }
  if (self->pause_menu_index == 0) {
    plane_shooter_view_hide_pause_menu(self);
    plane_shooter_view_toggle_pause(self);
    return false;
  } else if (self->pause_menu_index == 1) {
    plane_shooter_view_show_help(self);
    return false;
  } else {
    return true;
  }
}

void plane_shooter_view_set_move_up(plane_shooter_view_t *self, bool pressed) {
  if (!self) {
    return;
  }
  if (self->state == PLANE_SHOOTER_STATE_GAME_OVER && pressed) {
    plane_shooter_view_start_game(self);
    plane_shooter_view_resume_game(self);
  }
  self->move_up = pressed;
}

void plane_shooter_view_set_move_down(plane_shooter_view_t *self,
                                      bool pressed) {
  if (!self) {
    return;
  }
  if (self->state == PLANE_SHOOTER_STATE_GAME_OVER && pressed) {
    plane_shooter_view_start_game(self);
    plane_shooter_view_resume_game(self);
  }
  self->move_down = pressed;
}

void plane_shooter_view_set_move_left(plane_shooter_view_t *self,
                                      bool pressed) {
  if (!self) {
    return;
  }
  if (self->state == PLANE_SHOOTER_STATE_GAME_OVER && pressed) {
    plane_shooter_view_start_game(self);
    plane_shooter_view_resume_game(self);
  }
  self->move_left = pressed;
}

void plane_shooter_view_set_move_right(plane_shooter_view_t *self,
                                       bool pressed) {
  if (!self) {
    return;
  }
  if (self->state == PLANE_SHOOTER_STATE_GAME_OVER && pressed) {
    plane_shooter_view_start_game(self);
    plane_shooter_view_resume_game(self);
  }
  self->move_right = pressed;
}

void plane_shooter_view_fire(plane_shooter_view_t *self) {
  if (!self) {
    return;
  }
  if (self->state == PLANE_SHOOTER_STATE_GAME_OVER) {
    plane_shooter_view_start_game(self);
  }
  if (self->state == PLANE_SHOOTER_STATE_READY ||
      self->state == PLANE_SHOOTER_STATE_PAUSED) {
    plane_shooter_view_resume_game(self);
  }
  if (self->state != PLANE_SHOOTER_STATE_PLAYING) {
    return;
  }
  bool fired = false;
  int shots = (self->spread_active && !self->laser_active) ? 3 : 1;
  float offsets[3] = {0.0f, -12.0f, 12.0f};
  float base_x = self->player_x + PLANE_SHOOTER_PLAYER_WIDTH - 4;
  for (int i = 0; i < shots; ++i) {
    float y = self->player_y + offsets[i];
    if (spawn_single_bullet(self, base_x, y, self->laser_active)) {
      fired = true;
    }
  }
  if (fired) {
    self->fire_cooldown = PLANE_SHOOTER_FIRE_INTERVAL;
  } else {
    self->fire_cooldown = PLANE_SHOOTER_FIRE_INTERVAL * 0.5f;
  }
}

static void handle_auto_fire(plane_shooter_view_t *view, float elapsed) {
  if (!view || !view->firing || view->state != PLANE_SHOOTER_STATE_PLAYING) {
    return;
  }
  view->fire_cooldown -= elapsed;
  if (view->fire_cooldown <= 0.0f) {
    float bullet_x = view->player_x + PLANE_SHOOTER_PLAYER_WIDTH;
    bool is_laser = view->laser_active;
    int shots = (view->spread_active && !is_laser) ? 3 : 1;
    float offsets[3] = {0.0f, -12.0f, 12.0f};

    bool fired = false;
    for (int i = 0; i < shots; ++i) {
      float y = view->player_y + offsets[i];
      if (spawn_single_bullet(view, bullet_x, y, is_laser)) {
        fired = true;
      }
    }

    float base_interval = PLANE_SHOOTER_FIRE_INTERVAL;
    if (is_laser) {
      base_interval *= 1.5f;
    } else if (view->spread_active) {
      base_interval *= 1.3f;
    }
    view->fire_cooldown = base_interval;
  }
}

void plane_shooter_view_set_firing(plane_shooter_view_t *self, bool firing) {
  if (!self) {
    return;
  }
  if (self->state == PLANE_SHOOTER_STATE_GAME_OVER && firing) {
    plane_shooter_view_start_game(self);
  }
  if (self->state == PLANE_SHOOTER_STATE_READY && firing) {
    plane_shooter_view_resume_game(self);
  }
  self->firing = firing;
  if (firing && self->state == PLANE_SHOOTER_STATE_PLAYING) {
    self->fire_cooldown = 0.0f;
  }
}

static void plane_shooter_timer_cb(lv_timer_t *timer) {
  plane_shooter_view_t *view =
      (plane_shooter_view_t *)lv_timer_get_user_data(timer);
  if (!view) {
    return;
  }
  const float elapsed = (float)PLANE_SHOOTER_TIMER_PERIOD;
  switch (view->state) {
  case PLANE_SHOOTER_STATE_PLAYING:
    update_starfield(view, elapsed);
    update_player_motion(view);
    try_spawn_enemy(view, elapsed);
    update_powerups(view, elapsed);
    update_bullets(view, elapsed);
    update_enemies(view, elapsed);
    update_enemy_bullets(view, elapsed);
    update_explosions(view, elapsed);
    handle_auto_fire(view, elapsed);
    update_difficulty(view, elapsed);
    if (view->boss_cooldown_timer > 0.0f) {
      view->boss_cooldown_timer -= elapsed;
    }
    update_boss(view, elapsed);
    if (view->spread_active) {
      view->spread_timer -= elapsed;
      if (view->spread_timer <= 0.0f) {
        view->spread_active = false;
        set_status_text(view, "", true);
      }
    }
    if (view->shield_active) {
      view->shield_timer -= elapsed;
      if (view->shield_timer <= 0.0f) {
        view->shield_active = false;
        hide_object(view->ui.shield, true);
        set_status_text(view, "护盾结束", false);
      }
    }
    if (view->laser_active) {
      view->laser_timer -= elapsed;
      if (view->laser_timer <= 0.0f) {
        view->laser_active = false;
        set_status_text(view, "激光武器结束", false);
      }
    }
    if (view->combo_timer > 0.0f) {
      view->combo_timer -= elapsed;
      if (view->combo_timer <= 0.0f) {
        view->combo_count = 0;
      }
    }
    if (view->invincible_active) {
      view->invincible_timer -= elapsed;
      if (view->invincible_timer <= 0.0f) {
        view->invincible_active = false;
        set_status_text(view, "无敌结束", false);
      }
    }
    update_status_timer(view, elapsed);
    break;
  case PLANE_SHOOTER_STATE_READY:
    update_starfield(view, elapsed);
    update_explosions(view, elapsed);
    update_status_timer(view, elapsed);
    break;
  case PLANE_SHOOTER_STATE_PAUSED:
    update_starfield(view, elapsed * 0.55f);
    update_explosions(view, elapsed * 0.5f);
    update_status_timer(view, elapsed);
    break;
  case PLANE_SHOOTER_STATE_GAME_OVER:
    update_starfield(view, elapsed);
    update_explosions(view, elapsed);
    update_status_timer(view, elapsed);
    break;
  default:
    break;
  }
}
