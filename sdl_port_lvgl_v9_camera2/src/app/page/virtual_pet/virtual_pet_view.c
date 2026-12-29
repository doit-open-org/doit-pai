#include "virtual_pet_view.h"
#include "virtual_pet_view_notebook.h"
#include "virtual_pet_view_render.h"
#include "virtual_pet_view_scene.h"
#include "virtual_pet_view_state.h"
#include "virtual_pet_view_ui.h"
#include "slime_pixel_assets.h"
#include "../../resource/font/font_awesome_symbols.h"
#include "../../system.h"
#include "../page.h"
#include "../style_utils.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FONT_ICON_FISH FONT_AWESOME_FISH
#define FONT_ICON_PLAY FONT_AWESOME_GAMEPAD
#define FONT_ICON_CLEAN FONT_AWESOME_SHOWER
#define FONT_ICON_SLEEP FONT_AWESOME_SNOOZE
#define FONT_ICON_CURE FONT_AWESOME_HOSPITAL
#define FONT_ICON_STATUS FONT_AWESOME_TABLE_LIST

#define STATUS_MSG_BUF 160
#define EVENT_MSG_BUF 96

typedef enum {
  VIRTUAL_PET_ACH_FEED_ONCE = 0,
  VIRTUAL_PET_ACH_LEVEL_3,
  VIRTUAL_PET_ACH_CLEAN_STREAK,
  VIRTUAL_PET_ACH_HEALER,
  VIRTUAL_PET_ACH_ADULT_STAGE,
  VIRTUAL_PET_ACH_SURVIVE_30,
} virtual_pet_achievement_t;

typedef enum {
  SLIME_SEQ_KIND_IDLE = 0,
  SLIME_SEQ_KIND_WALK,
  SLIME_SEQ_KIND_PLAY,
  SLIME_SEQ_KIND_FEED,
  SLIME_SEQ_KIND_CLEAN,
  SLIME_SEQ_KIND_CURE,
  SLIME_SEQ_KIND_SLEEP,
  SLIME_SEQ_KIND_SICK,
} slime_seq_kind_t;

typedef enum {
  NOTEBOOK_ITEM_OVERVIEW = 0,
  NOTEBOOK_ITEM_ACHIEVEMENTS,
  NOTEBOOK_ITEM_BAG_FOOD,
  NOTEBOOK_ITEM_BAG_SOAP,
  NOTEBOOK_ITEM_BAG_MEDICINE,
  NOTEBOOK_ITEM_SCENE,
  NOTEBOOK_ITEM_BACK,
  NOTEBOOK_ITEM_EXIT_GAME,
  NOTEBOOK_ITEM_COUNT,
} notebook_item_t;

static const char *k_action_names[VIRTUAL_PET_ACTION_COUNT] = {
    "喂食", "玩耍", "洗澡", "睡觉", "治疗", "手账"};

static const char *k_action_hints[VIRTUAL_PET_ACTION_COUNT] = {
    "消耗口粮，降低饥饿",     "提升开心度并赚金币",
    "消耗皂液，快速变干净",   "切换睡眠状态",
    "治疗生病或做健康体检",   "查看详细属性与成就",
};

static const char *k_stat_names[VIRTUAL_PET_STAT_COUNT] = {
    "饥饿度", "开心度", "疲劳度", "健康度", "清洁度"};

static const char *k_quick_stat_names[VIRTUAL_PET_STAT_COUNT] = {
    "饿", "乐", "困", "健", "洁"};

static const bool k_reverse_stat[VIRTUAL_PET_STAT_COUNT] = {
    true, false, true, false, false};

static const char *k_achievement_names[VIRTUAL_PET_ACHIEVEMENT_COUNT] = {
    "第一口饭", "陪伴专家", "清洁达人", "护理能手", "成年进化", "30天毕业",
};

static void virtual_pet_timer_cb(lv_timer_t *timer);
static void virtual_pet_anim_timer_cb(lv_timer_t *timer);
static void render_slime_canvas(virtual_pet_view_t *view);
static void virtual_pet_view_status_nav(virtual_pet_view_t *self, int dir);
static void virtual_pet_view_status_take(virtual_pet_view_t *self);

static void hide_object(lv_obj_t *obj, bool hidden) {
  if (!obj) {
    return;
  }
  if (hidden) {
    lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_HIDDEN);
  }
}

static int clamp_int(int value, int min, int max) {
  if (value < min) {
    return min;
  }
  if (value > max) {
    return max;
  }
  return value;
}

static uint32_t rng_next(virtual_pet_view_t *view) {
  view->rng_state = view->rng_state * 1664525u + 1013904223u;
  return view->rng_state;
}

static int rng_range(virtual_pet_view_t *view, int min, int max) {
  if (max <= min) {
    return min;
  }
  return min + (int)(rng_next(view) % (uint32_t)(max - min + 1));
}

static bool rng_percent(virtual_pet_view_t *view, int percent) {
  return rng_range(view, 1, 100) <= percent;
}

static const char *get_action_icon(virtual_pet_action_t action) {
  switch (action) {
  case VIRTUAL_PET_ACTION_FEED:
    return FONT_ICON_FISH;
  case VIRTUAL_PET_ACTION_PLAY:
    return FONT_ICON_PLAY;
  case VIRTUAL_PET_ACTION_CLEAN:
    return FONT_ICON_CLEAN;
  case VIRTUAL_PET_ACTION_SLEEP:
    return FONT_ICON_SLEEP;
  case VIRTUAL_PET_ACTION_CURE:
    return FONT_ICON_CURE;
  case VIRTUAL_PET_ACTION_STATUS:
    return FONT_ICON_STATUS;
  default:
    return "";
  }
}

static const char *get_species_name(virtual_pet_species_t species) {
  (void)species;
  return "史莱姆";
}

static const char *get_stage_name(virtual_pet_growth_stage_t stage) {
  switch (stage) {
  case VIRTUAL_PET_GROWTH_BABY:
    return "幼崽";
  case VIRTUAL_PET_GROWTH_TEEN:
    return "少年";
  case VIRTUAL_PET_GROWTH_ADULT:
    return "成年";
  default:
    return "未知";
  }
}

static const char *get_health_state_name(virtual_pet_health_state_t state) {
  switch (state) {
  case VIRTUAL_PET_HEALTH_HEALTHY:
    return "健康";
  case VIRTUAL_PET_HEALTH_SICK:
    return "生病";
  case VIRTUAL_PET_HEALTH_CRITICAL:
    return "危急";
  case VIRTUAL_PET_HEALTH_DEAD:
    return "死亡";
  default:
    return "未知";
  }
}

static int exp_goal_for_level(int level) {
  int lv = level < 1 ? 1 : level;
  return 22 + lv * 14;
}

static int get_stat_value(const virtual_pet_view_t *view, int index) {
  switch (index) {
  case 0:
    return view->stats.hunger;
  case 1:
    return view->stats.happiness;
  case 2:
    return view->stats.fatigue;
  case 3:
    return view->stats.health;
  case 4:
    return view->stats.cleanliness;
  default:
    return 0;
  }
}

static int get_stat_quality(int index, int value) {
  value = clamp_int(value, VIRTUAL_PET_MIN_VALUE, VIRTUAL_PET_MAX_VALUE);
  return k_reverse_stat[index] ? (100 - value) : value;
}

static lv_color_t quality_to_color(int quality) {
  if (quality >= 70) {
    return lv_color_hex(0x2ECC71);
  }
  if (quality >= 40) {
    return lv_color_hex(0xF4B400);
  }
  return lv_color_hex(0xFF6B6B);
}

static void clamp_all_stats(virtual_pet_view_t *view) {
  view->stats.hunger =
      clamp_int(view->stats.hunger, VIRTUAL_PET_MIN_VALUE, VIRTUAL_PET_MAX_VALUE);
  view->stats.happiness = clamp_int(view->stats.happiness, VIRTUAL_PET_MIN_VALUE,
                                    VIRTUAL_PET_MAX_VALUE);
  view->stats.fatigue = clamp_int(view->stats.fatigue, VIRTUAL_PET_MIN_VALUE,
                                  VIRTUAL_PET_MAX_VALUE);
  view->stats.health =
      clamp_int(view->stats.health, VIRTUAL_PET_MIN_VALUE, VIRTUAL_PET_MAX_VALUE);
  view->stats.cleanliness = clamp_int(view->stats.cleanliness, VIRTUAL_PET_MIN_VALUE,
                                      VIRTUAL_PET_MAX_VALUE);
}

static void set_status_message(virtual_pet_view_t *view, const char *fmt, ...) {
  if (!view || !view->ui.status_label || !fmt) {
    return;
  }

  char buf[STATUS_MSG_BUF];
  va_list args;
  va_start(args, fmt);
  vsnprintf(buf, sizeof(buf), fmt, args);
  va_end(args);
  lv_label_set_text(view->ui.status_label, buf);
}

static void set_last_event(virtual_pet_view_t *view, const char *fmt, ...) {
  if (!view || !fmt) {
    return;
  }

  va_list args;
  va_start(args, fmt);
  vsnprintf(view->last_event, sizeof(view->last_event), fmt, args);
  va_end(args);
}

static bool gain_experience(virtual_pet_view_t *view, int delta) {
  if (!view || delta <= 0) {
    return false;
  }

  bool leveled_up = false;
  view->experience += delta;

  while (view->experience >= exp_goal_for_level(view->level)) {
    view->experience -= exp_goal_for_level(view->level);
    view->level++;
    view->stats.health += 5;
    view->stats.happiness += 4;
    view->coins += 6;
    leveled_up = true;
  }

  clamp_all_stats(view);
  return leveled_up;
}

static bool auto_restock(virtual_pet_view_t *view, int *stock, int price,
                         int count, const char *name) {
  if (!view || !stock || !name) {
    return false;
  }

  if (*stock > 0) {
    return true;
  }

  int cost = price * count;
  if (view->coins < cost) {
    set_status_message(view, "%s不足，且金币不够自动补货", name);
    return false;
  }

  view->coins -= cost;
  *stock += count;
  set_last_event(view, "%s自动补货 +%d（花费%d金币）", name, count, cost);
  return true;
}

static void unlock_achievement(virtual_pet_view_t *view,
                               virtual_pet_achievement_t achievement,
                               const char *event_msg) {
  if (!view || achievement < 0 || achievement >= VIRTUAL_PET_ACHIEVEMENT_COUNT) {
    return;
  }

  if (view->achievements[achievement]) {
    return;
  }

  view->achievements[achievement] = true;

  if (event_msg) {
    set_last_event(view, "%s（成就解锁）", event_msg);
    set_status_message(view, "成就达成：%s", k_achievement_names[achievement]);
  }
}

static virtual_pet_growth_stage_t growth_stage_from_age(int age_days) {
  if (age_days < 10) {
    return VIRTUAL_PET_GROWTH_BABY;
  }
  if (age_days < 20) {
    return VIRTUAL_PET_GROWTH_TEEN;
  }
  return VIRTUAL_PET_GROWTH_ADULT;
}

static const slime_anim_sequence_t *
slime_sequence_from_kind(slime_seq_kind_t kind) {
  switch (kind) {
  case SLIME_SEQ_KIND_WALK:
    return &g_slime_seq_walk;
  case SLIME_SEQ_KIND_PLAY:
    return &g_slime_seq_play;
  case SLIME_SEQ_KIND_FEED:
    return &g_slime_seq_feed;
  case SLIME_SEQ_KIND_CLEAN:
    return &g_slime_seq_clean;
  case SLIME_SEQ_KIND_CURE:
    return &g_slime_seq_cure;
  case SLIME_SEQ_KIND_SLEEP:
    return &g_slime_seq_sleep;
  case SLIME_SEQ_KIND_SICK:
    return &g_slime_seq_sick;
  case SLIME_SEQ_KIND_IDLE:
  default:
    return &g_slime_seq_idle;
  }
}

static slime_seq_kind_t action_to_sequence_kind(virtual_pet_action_t action) {
  switch (action) {
  case VIRTUAL_PET_ACTION_FEED:
    return SLIME_SEQ_KIND_FEED;
  case VIRTUAL_PET_ACTION_PLAY:
    return SLIME_SEQ_KIND_PLAY;
  case VIRTUAL_PET_ACTION_CLEAN:
    return SLIME_SEQ_KIND_CLEAN;
  case VIRTUAL_PET_ACTION_CURE:
    return SLIME_SEQ_KIND_CURE;
  default:
    return SLIME_SEQ_KIND_IDLE;
  }
}

static int action_anim_ticks_for(virtual_pet_action_t action) {
  switch (action) {
  case VIRTUAL_PET_ACTION_FEED:
    return 26;
  case VIRTUAL_PET_ACTION_PLAY:
    return 34;
  case VIRTUAL_PET_ACTION_CLEAN:
    return 28;
  case VIRTUAL_PET_ACTION_CURE:
    return 30;
  default:
    return 0;
  }
}

static void start_action_animation(virtual_pet_view_t *view,
                                   virtual_pet_action_t action) {
  if (!view) {
    return;
  }

  int ticks = action_anim_ticks_for(action);
  if (ticks <= 0) {
    return;
  }

  view->action_anim = action;
  view->action_anim_ticks = ticks;
  view->anim_seq_kind = action_to_sequence_kind(action);
  view->anim_seq_index = 0;
  view->anim_frame_tick = 0;
}

static int wrap_mod(int value, int mod) {
  if (mod <= 0) {
    return 0;
  }
  int r = value % mod;
  return r < 0 ? r + mod : r;
}

static int slime_stage_scale(int stage_idx) {
  // Keep slime readable on 296x240 by defaulting to a larger 2x pixel scale.
  static const int k_scale_by_stage[3] = {2, 2, 2};
  int idx = clamp_int(stage_idx, 0, 2);
  return k_scale_by_stage[idx];
}

static int slime_stage_walk_limit(int stage_idx) {
  int scale = slime_stage_scale(stage_idx);
  int sprite_w = SLIME_PIXEL_W * scale;
  int room = (SLIME_CANVAS_W - sprite_w) / 2 - 1;
  return clamp_int(room, 0, 20);
}

static slime_scene_kind_t slime_effective_scene_kind(const virtual_pet_view_t *view) {
  return (slime_scene_kind_t)vp_scene_effective_kind(view);
}

typedef struct {
  lv_color32_t sky_a;
  lv_color32_t sky_b;
  lv_color32_t cloud;
  lv_color32_t hill_a;
  lv_color32_t hill_b;
  lv_color32_t grass_a;
  lv_color32_t grass_b;
  lv_color32_t outline;
  lv_color32_t body;
  lv_color32_t highlight;
  lv_color32_t gel_shadow;
  lv_color32_t eye;
  lv_color32_t mouth;
  lv_color32_t shadow;
  lv_color32_t sparkle;
  lv_color32_t blush;
  lv_color32_t sweat;
  lv_color32_t fx_heart;
  lv_color32_t fx_bubble;
  lv_color32_t fx_dust;
  lv_color32_t icon_sleep;
  lv_color32_t icon_sick;
  lv_color32_t icon_critical;
  lv_color32_t sun;
  lv_color32_t moon;
  lv_color32_t star;
  lv_color32_t rain;
} slime_palette_t;

static void slime_palette_get(const virtual_pet_view_t *view, slime_palette_t *palette) {
  if (!view || !palette) {
    return;
  }

  *palette = (slime_palette_t){
      .sky_a = lv_color32_make(0x74, 0xD7, 0xFF, 0xFF),
      .sky_b = lv_color32_make(0xBF, 0xEE, 0xFF, 0xFF),
      .cloud = lv_color32_make(0xF2, 0xFA, 0xFF, 0xF8),
      .hill_a = lv_color32_make(0x67, 0xAA, 0x8B, 0xFF),
      .hill_b = lv_color32_make(0x4F, 0x83, 0x67, 0xFF),
      .grass_a = lv_color32_make(0x4E, 0xB3, 0x4A, 0xFF),
      .grass_b = lv_color32_make(0x3E, 0x8F, 0x3B, 0xFF),
      .outline = lv_color32_make(0x2C, 0x66, 0x37, 0xFF),
      .body = lv_color32_make(0x60, 0xE5, 0x6C, 0xFF),
      .highlight = lv_color32_make(0xBE, 0xFB, 0xC0, 0xFF),
      .gel_shadow = lv_color32_make(0x3A, 0xB0, 0x49, 0xFF),
      .eye = lv_color32_make(0x19, 0x25, 0x20, 0xFF),
      .mouth = lv_color32_make(0x2C, 0x5D, 0x37, 0xFF),
      .shadow = lv_color32_make(0x00, 0x00, 0x00, 0x72),
      .sparkle = lv_color32_make(0xFF, 0xF4, 0xB5, 0xF0),
      .blush = lv_color32_make(0xF3, 0x97, 0xB0, 0xD8),
      .sweat = lv_color32_make(0xC6, 0xED, 0xFF, 0xFF),
      .fx_heart = lv_color32_make(0xFF, 0x7D, 0xA7, 0xFF),
      .fx_bubble = lv_color32_make(0xD8, 0xF6, 0xFF, 0xF8),
      .fx_dust = lv_color32_make(0xF0, 0xE3, 0xB9, 0xD8),
      .icon_sleep = lv_color32_make(0xD7, 0xE9, 0xFF, 0xFF),
      .icon_sick = lv_color32_make(0x8C, 0xD4, 0x9D, 0xFF),
      .icon_critical = lv_color32_make(0xFF, 0x7A, 0x6C, 0xFF),
      .sun = lv_color32_make(0xFF, 0xDB, 0x86, 0xFF),
      .moon = lv_color32_make(0xEE, 0xF2, 0xFF, 0xFF),
      .star = lv_color32_make(0xFF, 0xF5, 0xB8, 0xFF),
      .rain = lv_color32_make(0xB7, 0xD9, 0xF6, 0xCC),
  };

  if (view->is_sleeping) {
    palette->sky_a = lv_color32_make(0x27, 0x4A, 0x79, 0xFF);
    palette->sky_b = lv_color32_make(0x3D, 0x67, 0x98, 0xFF);
    palette->cloud = lv_color32_make(0xC7, 0xDA, 0xEF, 0xE8);
    palette->hill_a = lv_color32_make(0x4D, 0x7F, 0x8C, 0xFF);
    palette->hill_b = lv_color32_make(0x3A, 0x63, 0x6F, 0xFF);
    palette->grass_a = lv_color32_make(0x3A, 0x84, 0x68, 0xFF);
    palette->grass_b = lv_color32_make(0x2D, 0x66, 0x52, 0xFF);
    palette->body = lv_color32_make(0x72, 0xD1, 0xDF, 0xFF);
    palette->highlight = lv_color32_make(0xCB, 0xF8, 0xF8, 0xFF);
    palette->gel_shadow = lv_color32_make(0x4E, 0xA7, 0xB5, 0xFF);
    palette->outline = lv_color32_make(0x3C, 0x6E, 0x85, 0xFF);
    palette->eye = lv_color32_make(0x36, 0x56, 0x7A, 0xFF);
    palette->mouth = lv_color32_make(0x3C, 0x6A, 0x8A, 0xFF);
    palette->blush = lv_color32_make(0xCE, 0xA4, 0xC6, 0xCC);
    palette->sweat = lv_color32_make(0xE2, 0xF6, 0xFF, 0xFF);
    palette->fx_bubble = lv_color32_make(0xC8, 0xEE, 0xFF, 0xF0);
    palette->icon_sleep = lv_color32_make(0xE6, 0xF7, 0xFF, 0xFF);
  } else if (view->is_sick) {
    palette->sky_a = lv_color32_make(0x8F, 0xA8, 0xB1, 0xFF);
    palette->sky_b = lv_color32_make(0xBD, 0xCF, 0xD7, 0xFF);
    palette->cloud = lv_color32_make(0xDF, 0xE9, 0xED, 0xF0);
    palette->hill_a = lv_color32_make(0x6E, 0x89, 0x79, 0xFF);
    palette->hill_b = lv_color32_make(0x5C, 0x73, 0x65, 0xFF);
    palette->grass_a = lv_color32_make(0x6D, 0x96, 0x68, 0xFF);
    palette->grass_b = lv_color32_make(0x5B, 0x7D, 0x56, 0xFF);
    palette->body = lv_color32_make(0x8D, 0xC6, 0x9A, 0xFF);
    palette->highlight = lv_color32_make(0xCA, 0xE8, 0xCF, 0xFF);
    palette->gel_shadow = lv_color32_make(0x6E, 0xA3, 0x7A, 0xFF);
    palette->outline = lv_color32_make(0x5A, 0x7D, 0x5E, 0xFF);
    palette->sweat = lv_color32_make(0xD8, 0xF3, 0xFF, 0xFF);
    palette->fx_dust = lv_color32_make(0xC9, 0xC9, 0xB4, 0xCC);
    palette->icon_sick = lv_color32_make(0xA5, 0xEB, 0xB4, 0xFF);
  } else if (view->game_over) {
    palette->sky_a = lv_color32_make(0x72, 0x7E, 0x87, 0xFF);
    palette->sky_b = lv_color32_make(0x93, 0xA0, 0xA8, 0xFF);
    palette->cloud = lv_color32_make(0xC4, 0xCF, 0xD5, 0xEC);
    palette->hill_a = lv_color32_make(0x5E, 0x6A, 0x72, 0xFF);
    palette->hill_b = lv_color32_make(0x4D, 0x57, 0x5F, 0xFF);
    palette->grass_a = lv_color32_make(0x62, 0x6F, 0x63, 0xFF);
    palette->grass_b = lv_color32_make(0x54, 0x5F, 0x56, 0xFF);
    palette->body = lv_color32_make(0x93, 0xA0, 0xA7, 0xFF);
    palette->highlight = lv_color32_make(0xCF, 0xD5, 0xDC, 0xFF);
    palette->gel_shadow = lv_color32_make(0x74, 0x80, 0x88, 0xFF);
    palette->outline = lv_color32_make(0x5B, 0x63, 0x69, 0xFF);
    palette->eye = lv_color32_make(0x2C, 0x34, 0x38, 0xFF);
    palette->mouth = lv_color32_make(0x3D, 0x48, 0x50, 0xFF);
    palette->blush = lv_color32_make(0xB7, 0xA2, 0xA8, 0xB8);
    palette->fx_heart = lv_color32_make(0xD7, 0x92, 0xA2, 0xD0);
    palette->fx_bubble = lv_color32_make(0xD6, 0xDE, 0xE3, 0xCC);
    palette->icon_critical = lv_color32_make(0xE7, 0x8B, 0x80, 0xFF);
  } else if (view->game_won) {
    palette->sky_a = lv_color32_make(0x7B, 0xE8, 0xCC, 0xFF);
    palette->sky_b = lv_color32_make(0xD5, 0xFF, 0xF2, 0xFF);
    palette->cloud = lv_color32_make(0xF8, 0xFF, 0xFB, 0xFC);
    palette->hill_a = lv_color32_make(0x68, 0xC9, 0x9C, 0xFF);
    palette->hill_b = lv_color32_make(0x4E, 0xA8, 0x81, 0xFF);
    palette->grass_a = lv_color32_make(0x5E, 0xC4, 0x5C, 0xFF);
    palette->grass_b = lv_color32_make(0x4A, 0xA3, 0x48, 0xFF);
    palette->body = lv_color32_make(0x67, 0xED, 0xC0, 0xFF);
    palette->highlight = lv_color32_make(0xD8, 0xFF, 0xEE, 0xFF);
    palette->gel_shadow = lv_color32_make(0x49, 0xC7, 0x9E, 0xFF);
    palette->outline = lv_color32_make(0x30, 0x86, 0x6D, 0xFF);
    palette->sparkle = lv_color32_make(0xFF, 0xFB, 0xD8, 0xFF);
    palette->fx_heart = lv_color32_make(0xFF, 0x96, 0xBD, 0xFF);
    palette->fx_bubble = lv_color32_make(0xE8, 0xFF, 0xFF, 0xFC);
    palette->fx_dust = lv_color32_make(0xFF, 0xF1, 0xC8, 0xEA);
    palette->icon_sleep = lv_color32_make(0xF4, 0xFE, 0xFF, 0xFF);
    palette->icon_sick = lv_color32_make(0xC4, 0xF5, 0xD0, 0xFF);
    palette->icon_critical = lv_color32_make(0xFF, 0xB5, 0xAB, 0xFF);
  }

  slime_scene_kind_t scene = slime_effective_scene_kind(view);
  switch (scene) {
  case SLIME_SCENE_MEADOW:
    palette->sky_a = lv_color32_make(0x6F, 0xD8, 0xFF, 0xFF);
    palette->sky_b = lv_color32_make(0xC8, 0xF1, 0xFF, 0xFF);
    palette->cloud = lv_color32_make(0xF4, 0xFC, 0xFF, 0xF8);
    palette->hill_a = lv_color32_make(0x69, 0xB0, 0x92, 0xFF);
    palette->hill_b = lv_color32_make(0x4F, 0x84, 0x69, 0xFF);
    palette->grass_a = lv_color32_make(0x52, 0xB9, 0x54, 0xFF);
    palette->grass_b = lv_color32_make(0x3E, 0x93, 0x3F, 0xFF);
    palette->sun = lv_color32_make(0xFF, 0xDE, 0x8B, 0xFF);
    palette->moon = lv_color32_make(0xF0, 0xF5, 0xFF, 0xFF);
    palette->star = lv_color32_make(0xFF, 0xF5, 0xBF, 0xFF);
    palette->rain = lv_color32_make(0xBF, 0xDE, 0xF8, 0xC8);
    break;
  case SLIME_SCENE_SUNSET:
    palette->sky_a = lv_color32_make(0xF4, 0x97, 0x5F, 0xFF);
    palette->sky_b = lv_color32_make(0xFE, 0xD8, 0xA2, 0xFF);
    palette->cloud = lv_color32_make(0xFF, 0xEC, 0xDE, 0xF4);
    palette->hill_a = lv_color32_make(0x8A, 0x7A, 0x8D, 0xFF);
    palette->hill_b = lv_color32_make(0x6C, 0x5C, 0x71, 0xFF);
    palette->grass_a = lv_color32_make(0x7D, 0x9E, 0x4A, 0xFF);
    palette->grass_b = lv_color32_make(0x5F, 0x80, 0x38, 0xFF);
    palette->sun = lv_color32_make(0xFF, 0xC8, 0x6A, 0xFF);
    palette->moon = lv_color32_make(0xF4, 0xE8, 0xFF, 0xFF);
    palette->star = lv_color32_make(0xFF, 0xDE, 0xA5, 0xFF);
    palette->rain = lv_color32_make(0xD2, 0xC6, 0xE6, 0xB4);
    break;
  case SLIME_SCENE_NIGHT:
    palette->sky_a = lv_color32_make(0x1C, 0x2F, 0x56, 0xFF);
    palette->sky_b = lv_color32_make(0x3A, 0x56, 0x86, 0xFF);
    palette->cloud = lv_color32_make(0xB3, 0xC3, 0xDA, 0xD2);
    palette->hill_a = lv_color32_make(0x4B, 0x5E, 0x75, 0xFF);
    palette->hill_b = lv_color32_make(0x34, 0x44, 0x58, 0xFF);
    palette->grass_a = lv_color32_make(0x3B, 0x6F, 0x5B, 0xFF);
    palette->grass_b = lv_color32_make(0x2A, 0x54, 0x44, 0xFF);
    palette->sun = lv_color32_make(0xD7, 0xC3, 0x9D, 0xFF);
    palette->moon = lv_color32_make(0xEC, 0xF1, 0xFF, 0xFF);
    palette->star = lv_color32_make(0xFF, 0xF4, 0xC5, 0xF8);
    palette->rain = lv_color32_make(0xA1, 0xC0, 0xE3, 0xAC);
    break;
  case SLIME_SCENE_FOREST:
    palette->sky_a = lv_color32_make(0x58, 0xAF, 0x8E, 0xFF);
    palette->sky_b = lv_color32_make(0xA8, 0xDF, 0xC2, 0xFF);
    palette->cloud = lv_color32_make(0xE4, 0xF6, 0xEC, 0xE6);
    palette->hill_a = lv_color32_make(0x4E, 0x8D, 0x68, 0xFF);
    palette->hill_b = lv_color32_make(0x3B, 0x6E, 0x50, 0xFF);
    palette->grass_a = lv_color32_make(0x3F, 0x9E, 0x53, 0xFF);
    palette->grass_b = lv_color32_make(0x2E, 0x77, 0x3F, 0xFF);
    palette->sun = lv_color32_make(0xF8, 0xD4, 0x7E, 0xFF);
    palette->moon = lv_color32_make(0xE8, 0xF1, 0xFF, 0xFF);
    palette->star = lv_color32_make(0xF9, 0xEF, 0xB3, 0xF2);
    palette->rain = lv_color32_make(0xA9, 0xD2, 0xE5, 0xB8);
    break;
  case SLIME_SCENE_BEACH:
    palette->sky_a = lv_color32_make(0x63, 0xCB, 0xF2, 0xFF);
    palette->sky_b = lv_color32_make(0xCC, 0xF2, 0xFF, 0xFF);
    palette->cloud = lv_color32_make(0xF5, 0xFC, 0xFF, 0xF2);
    palette->hill_a = lv_color32_make(0x3D, 0xB6, 0xC2, 0xFF);
    palette->hill_b = lv_color32_make(0x2E, 0x95, 0xA9, 0xFF);
    palette->grass_a = lv_color32_make(0xE3, 0xD2, 0x9E, 0xFF);
    palette->grass_b = lv_color32_make(0xC8, 0xB4, 0x7D, 0xFF);
    palette->sun = lv_color32_make(0xFF, 0xD1, 0x73, 0xFF);
    palette->moon = lv_color32_make(0xEF, 0xF5, 0xFF, 0xFF);
    palette->star = lv_color32_make(0xFF, 0xEC, 0xB8, 0xF0);
    palette->rain = lv_color32_make(0xA9, 0xD5, 0xEE, 0xBA);
    break;
  case SLIME_SCENE_ROOM_DAY:
    palette->sky_a = lv_color32_make(0xD7, 0xC9, 0xAE, 0xFF);
    palette->sky_b = lv_color32_make(0xE9, 0xDF, 0xC8, 0xFF);
    palette->cloud = lv_color32_make(0xF3, 0xED, 0xDE, 0xF8);
    palette->hill_a = lv_color32_make(0xB0, 0x8C, 0x66, 0xFF);
    palette->hill_b = lv_color32_make(0x8F, 0x6E, 0x4F, 0xFF);
    palette->grass_a = lv_color32_make(0xD2, 0xB5, 0x8C, 0xFF);
    palette->grass_b = lv_color32_make(0xB8, 0x97, 0x70, 0xFF);
    palette->sun = lv_color32_make(0xFF, 0xD5, 0x85, 0xFF);
    palette->moon = lv_color32_make(0xEC, 0xF1, 0xFF, 0xFF);
    palette->star = lv_color32_make(0xFF, 0xF5, 0xCE, 0xF8);
    palette->rain = lv_color32_make(0xBC, 0xD7, 0xF0, 0xBA);
    break;
  case SLIME_SCENE_ROOM_NIGHT:
    palette->sky_a = lv_color32_make(0x5A, 0x4F, 0x60, 0xFF);
    palette->sky_b = lv_color32_make(0x7A, 0x6E, 0x82, 0xFF);
    palette->cloud = lv_color32_make(0xC6, 0xBF, 0xD2, 0xE0);
    palette->hill_a = lv_color32_make(0x70, 0x60, 0x54, 0xFF);
    palette->hill_b = lv_color32_make(0x53, 0x45, 0x3C, 0xFF);
    palette->grass_a = lv_color32_make(0x9A, 0x86, 0x72, 0xFF);
    palette->grass_b = lv_color32_make(0x7E, 0x6B, 0x59, 0xFF);
    palette->sun = lv_color32_make(0xD0, 0xB8, 0x82, 0xFF);
    palette->moon = lv_color32_make(0xE9, 0xE1, 0xD7, 0xFF);
    palette->star = lv_color32_make(0xFF, 0xDB, 0xB4, 0xE8);
    palette->rain = lv_color32_make(0xC6, 0xCC, 0xD8, 0xA8);
    break;
  case SLIME_SCENE_RAIN:
  default:
    palette->sky_a = lv_color32_make(0x6D, 0x7D, 0x8E, 0xFF);
    palette->sky_b = lv_color32_make(0x91, 0xA0, 0xB0, 0xFF);
    palette->cloud = lv_color32_make(0xC3, 0xCF, 0xD7, 0xE6);
    palette->hill_a = lv_color32_make(0x61, 0x74, 0x7F, 0xFF);
    palette->hill_b = lv_color32_make(0x4D, 0x5C, 0x66, 0xFF);
    palette->grass_a = lv_color32_make(0x5A, 0x79, 0x6A, 0xFF);
    palette->grass_b = lv_color32_make(0x47, 0x62, 0x56, 0xFF);
    palette->sun = lv_color32_make(0xC1, 0xC7, 0xCF, 0xFF);
    palette->moon = lv_color32_make(0xE2, 0xE8, 0xF5, 0xFF);
    palette->star = lv_color32_make(0xCF, 0xD8, 0xE6, 0xD8);
    palette->rain = lv_color32_make(0xB9, 0xD6, 0xEF, 0xD0);
    break;
  }

  switch (view->emotion) {
  case VIRTUAL_PET_EMOTION_ANGRY:
    palette->eye = lv_color32_make(0xCF, 0x2D, 0x32, 0xFF);
    palette->mouth = lv_color32_make(0x7B, 0x1E, 0x2A, 0xFF);
    break;
  case VIRTUAL_PET_EMOTION_SHOCKED:
  case VIRTUAL_PET_EMOTION_SURPRISED:
    palette->eye = lv_color32_make(0x1E, 0x55, 0xA0, 0xFF);
    palette->mouth = lv_color32_make(0x3A, 0x3D, 0x80, 0xFF);
    break;
  case VIRTUAL_PET_EMOTION_HAPPY:
    palette->mouth = lv_color32_make(0xC0, 0x48, 0x7A, 0xFF);
    break;
  default:
    break;
  }
}

static lv_color32_t color32_mix(lv_color32_t a, lv_color32_t b, uint8_t wb) {
  uint16_t wa = (uint16_t)(255 - wb);
  return lv_color32_make(
      (uint8_t)((a.red * wa + b.red * wb) / 255),
      (uint8_t)((a.green * wa + b.green * wb) / 255),
      (uint8_t)((a.blue * wa + b.blue * wb) / 255),
      (uint8_t)((a.alpha * wa + b.alpha * wb) / 255));
}

static int slime_bayer2_level(int x, int y) {
  static const uint8_t k_bayer2[2][2] = {{0, 2}, {3, 1}};
  return k_bayer2[y & 1][x & 1];
}

static bool slime_seq_has_motion_light(slime_seq_kind_t seq_kind) {
  return seq_kind == SLIME_SEQ_KIND_WALK || seq_kind == SLIME_SEQ_KIND_PLAY ||
         seq_kind == SLIME_SEQ_KIND_FEED;
}

static int slime_motion_light_strength(slime_seq_kind_t seq_kind) {
  switch (seq_kind) {
  case SLIME_SEQ_KIND_WALK:
    return 84;
  case SLIME_SEQ_KIND_PLAY:
    return 70;
  case SLIME_SEQ_KIND_FEED:
    return 60;
  default:
    return 0;
  }
}

static int slime_motion_light_dir(const virtual_pet_view_t *view,
                                  slime_seq_kind_t seq_kind) {
  if (!view || !slime_seq_has_motion_light(seq_kind)) {
    return 0;
  }

  if (view->walk_target_x != view->walk_x) {
    return (view->walk_target_x > view->walk_x) ? 1 : -1;
  }
  return view->facing_right ? 1 : -1;
}

static int slime_motion_light_wave(const virtual_pet_view_t *view,
                                   slime_seq_kind_t seq_kind) {
  if (!view) {
    return 0;
  }

  if (seq_kind == SLIME_SEQ_KIND_WALK) {
    static const int k_walk_wave[] = {0, 6, 11, 6, 0, -6, -11, -6};
    int idx = wrap_mod(view->anim_seq_index * 2 + view->anim_frame_tick,
                       (int)(sizeof(k_walk_wave) / sizeof(k_walk_wave[0])));
    return k_walk_wave[idx];
  }
  if (seq_kind == SLIME_SEQ_KIND_PLAY) {
    static const int k_play_wave[] = {0, 6, 0, -4};
    int idx = wrap_mod(view->anim_seq_index + view->anim_frame_tick,
                       (int)(sizeof(k_play_wave) / sizeof(k_play_wave[0])));
    return k_play_wave[idx];
  }
  if (seq_kind == SLIME_SEQ_KIND_FEED) {
    static const int k_feed_wave[] = {0, 4, 7, 4, 0, -3};
    int idx = wrap_mod(view->anim_seq_index + view->anim_frame_tick,
                       (int)(sizeof(k_feed_wave) / sizeof(k_feed_wave[0])));
    return k_feed_wave[idx];
  }

  return 0;
}

static lv_color32_t slime_apply_motion_lighting(
    const virtual_pet_view_t *view, slime_seq_kind_t seq_kind, char px, int x, int y,
    const slime_palette_t *palette, lv_color32_t color) {
  if (!view || !palette || px == '#') {
    return color;
  }

  int dir = slime_motion_light_dir(view, seq_kind);
  if (dir == 0) {
    return color;
  }

  int strength = slime_motion_light_strength(seq_kind);
  if (strength <= 0) {
    return color;
  }

  int wave = slime_motion_light_wave(view, seq_kind);
  int front = dir > 0 ? x : (SLIME_PIXEL_W - 1 - x);
  int back = (SLIME_PIXEL_W - 1) - front;
  int front_w = (front * 255) / (SLIME_PIXEL_W - 1);
  int back_w = 255 - front_w;
  int top_w = ((SLIME_PIXEL_H - 1 - y) * 255) / (SLIME_PIXEL_H - 1);
  int low_w = 255 - top_w;
  int y_top_focus =
      clamp_int(255 - (abs(y - (SLIME_PIXEL_H * 5) / 16) * 255) / (SLIME_PIXEL_H / 2),
                0, 255);
  int y_low_focus =
      clamp_int(255 - (abs(y - (SLIME_PIXEL_H * 12) / 16) * 255) / (SLIME_PIXEL_H / 2),
                0, 255);
  int front_dyn = clamp_int(front_w + wave * dir, 0, 255);
  int back_dyn = 255 - front_dyn;
  int highlight_field =
      (front_dyn * (168 + y_top_focus) + top_w * 90) / (255 + 168 + 90);
  int shadow_field =
      (back_dyn * (150 + y_low_focus) + low_w * 72) / (255 + 150 + 72);
  // Ordered dithering adds extra intermediate levels without introducing flicker.
  int dither = slime_bayer2_level(x, y) * 7 - 10; // {-10,-3,4,11}
  highlight_field = clamp_int(highlight_field + dither / 2, 0, 255);
  shadow_field = clamp_int(shadow_field - dither / 2, 0, 255);
  highlight_field = (highlight_field * strength) / 100;
  shadow_field = (shadow_field * strength) / 100;

  int hi_w = 0;
  int sh_w = 0;
  int body_w = 0;

  switch (px) {
  case 'h':
    hi_w = 10 + (highlight_field * 26) / 255 + (top_w * 8) / 255;
    body_w = 2 + (shadow_field * 10) / 255;
    break;
  case 'l':
    hi_w = 6 + (highlight_field * 20) / 255 + (top_w * 6) / 255;
    body_w = 2 + (shadow_field * 9) / 255;
    break;
  case 's':
    hi_w = (highlight_field * 10) / 255;
    sh_w = 2 + (shadow_field * 7) / 255;
    body_w = 1 + (highlight_field * 4) / 255;
    break;
  case 'd':
    sh_w = 4 + (shadow_field * 12) / 255 + (low_w * 3) / 255;
    body_w = 6 + (highlight_field * 16) / 255;
    break;
  case 'g':
    sh_w = 5 + (shadow_field * 14) / 255 + (low_w * 3) / 255;
    body_w = 7 + (highlight_field * 17) / 255;
    break;
  default:
    break;
  }

  hi_w = clamp_int(hi_w, 0, 138);
  sh_w = clamp_int(sh_w, 0, 100);
  body_w = clamp_int(body_w, 0, 120);

  if (hi_w > 0) {
    color = color32_mix(color, palette->highlight, (uint8_t)hi_w);
  }
  if (sh_w > 0) {
    color = color32_mix(color, palette->gel_shadow, (uint8_t)sh_w);
  }
  if (body_w > 0) {
    color = color32_mix(color, palette->body, (uint8_t)body_w);
  }
  // Creamier finish: a tiny pull toward base body color.
  color = color32_mix(color, palette->body, 10);

  return color;
}

static bool slime_body_color(char px, const slime_palette_t *palette,
                             lv_color32_t *out) {
  if (!palette || !out) {
    return false;
  }

  switch (px) {
  case '#':
    *out = palette->outline;
    return true;
  case 's':
    *out = palette->body;
    return true;
  case 'h':
    *out = palette->highlight;
    return true;
  case 'l':
    *out = color32_mix(palette->highlight, palette->body, 128);
    return true;
  case 'g':
    *out = color32_mix(palette->gel_shadow, palette->body, 96);
    return true;
  case 'd':
    *out = color32_mix(palette->body, palette->gel_shadow, 72);
    return true;
  default:
    return false;
  }
}

static bool slime_bg_color(char px, const slime_palette_t *palette,
                           lv_color32_t *out) {
  if (!palette || !out) {
    return false;
  }

  switch (px) {
  case 'c':
    *out = palette->cloud;
    return true;
  case 'h':
    *out = palette->hill_a;
    return true;
  case 'd':
    *out = palette->hill_b;
    return true;
  case 'g':
    *out = palette->grass_a;
    return true;
  case 't':
    *out = palette->grass_b;
    return true;
  default:
    return false;
  }
}

static void slime_set_pixel(lv_color32_t *buf, int x, int y, lv_color32_t color) {
  if (!buf || x < 0 || x >= SLIME_CANVAS_W || y < 0 || y >= SLIME_CANVAS_H) {
    return;
  }
  buf[y * SLIME_CANVAS_W + x] = color;
}

static void slime_draw_block(lv_color32_t *buf, int x0, int y0, int scale,
                             lv_color32_t color) {
  if (!buf || scale <= 0) {
    return;
  }

  for (int yy = 0; yy < scale; ++yy) {
    int py = y0 + yy;
    if (py < 0 || py >= SLIME_CANVAS_H) {
      continue;
    }
    for (int xx = 0; xx < scale; ++xx) {
      int px = x0 + xx;
      if (px < 0 || px >= SLIME_CANVAS_W) {
        continue;
      }
      buf[py * SLIME_CANVAS_W + px] = color;
    }
  }
}

static void slime_draw_px_scaled(lv_color32_t *buf, int ox, int oy, int scale, int x,
                                 int y, lv_color32_t color) {
  slime_draw_block(buf, ox + x * scale, oy + y * scale, scale, color);
}

static void slime_draw_sky(lv_color32_t *buf, const slime_palette_t *palette) {
  if (!buf || !palette) {
    return;
  }

  for (int y = 0; y < SLIME_CANVAS_H; ++y) {
    for (int x = 0; x < SLIME_CANVAS_W; ++x) {
      lv_color32_t sky = palette->sky_b;
      if (y < 30 || (((x + y) & 3) == 0 && y < 50)) {
        sky = palette->sky_a;
      }
      slime_set_pixel(buf, x, y, sky);
    }
  }
}

static void slime_draw_tile_layer(
    lv_color32_t *buf, int y0, int scroll_x,
    const char tile[SLIME_BG_TILE_H][SLIME_BG_TILE_W + 1],
    const slime_palette_t *palette) {
  if (!buf || !tile || !palette) {
    return;
  }

  for (int y = 0; y < SLIME_BG_TILE_H; ++y) {
    int py = y0 + y;
    if (py < 0 || py >= SLIME_CANVAS_H) {
      continue;
    }

    for (int x = 0; x < SLIME_CANVAS_W; ++x) {
      int tx = wrap_mod(x + scroll_x, SLIME_BG_TILE_W);
      lv_color32_t color;
      if (!slime_bg_color(tile[y][tx], palette, &color)) {
        continue;
      }
      slime_set_pixel(buf, x, py, color);
    }
  }
}

static const char (*slime_scene_cloud_tile(slime_scene_kind_t scene))
    [SLIME_BG_TILE_H][SLIME_BG_TILE_W + 1] {
  switch (scene) {
  case SLIME_SCENE_SUNSET:
    return &g_slime_bg_clouds_sunset;
  case SLIME_SCENE_NIGHT:
    return &g_slime_bg_clouds_night;
  case SLIME_SCENE_RAIN:
    return &g_slime_bg_clouds_night;
  case SLIME_SCENE_FOREST:
    return &g_slime_bg_clouds;
  case SLIME_SCENE_BEACH:
    return &g_slime_bg_clouds_sunset;
  case SLIME_SCENE_ROOM_DAY:
  case SLIME_SCENE_ROOM_NIGHT:
    return &g_slime_bg_clouds_night;
  case SLIME_SCENE_MEADOW:
  default:
    return &g_slime_bg_clouds;
  }
}

static const char (*slime_scene_hills_tile(slime_scene_kind_t scene))
    [SLIME_BG_TILE_H][SLIME_BG_TILE_W + 1] {
  switch (scene) {
  case SLIME_SCENE_SUNSET:
    return &g_slime_bg_hills_sunset;
  case SLIME_SCENE_NIGHT:
    return &g_slime_bg_hills_night;
  case SLIME_SCENE_RAIN:
    return &g_slime_bg_hills_rain;
  case SLIME_SCENE_FOREST:
    return &g_slime_bg_hills;
  case SLIME_SCENE_BEACH:
    return &g_slime_bg_hills_sunset;
  case SLIME_SCENE_ROOM_DAY:
  case SLIME_SCENE_ROOM_NIGHT:
    return &g_slime_bg_hills;
  case SLIME_SCENE_MEADOW:
  default:
    return &g_slime_bg_hills;
  }
}

static const char (*slime_scene_grass_tile(slime_scene_kind_t scene))
    [SLIME_BG_TILE_H][SLIME_BG_TILE_W + 1] {
  switch (scene) {
  case SLIME_SCENE_SUNSET:
    return &g_slime_bg_grass_flower;
  case SLIME_SCENE_NIGHT:
    return &g_slime_bg_grass_night;
  case SLIME_SCENE_RAIN:
    return &g_slime_bg_grass_rain;
  case SLIME_SCENE_FOREST:
    return &g_slime_bg_grass;
  case SLIME_SCENE_BEACH:
    return &g_slime_bg_grass_flower;
  case SLIME_SCENE_ROOM_DAY:
  case SLIME_SCENE_ROOM_NIGHT:
    return &g_slime_bg_grass_night;
  case SLIME_SCENE_MEADOW:
  default:
    return &g_slime_bg_grass;
  }
}

static void slime_draw_scene_sun(const virtual_pet_view_t *view, lv_color32_t *buf,
                                 const slime_palette_t *palette, bool sunset) {
  if (!view || !buf || !palette) {
    return;
  }

  int cx = (sunset ? 68 : 76) + wrap_mod(view->anim_tick / 16, 3) - 1;
  int cy = sunset ? 22 : 14;
  int radius = sunset ? 8 : 7;
  int ring = radius - 2;

  for (int y = cy - radius; y <= cy + radius; ++y) {
    for (int x = cx - radius; x <= cx + radius; ++x) {
      int dx = x - cx;
      int dy = y - cy;
      int d2 = dx * dx + dy * dy;
      if (d2 > radius * radius) {
        continue;
      }
      lv_color32_t c = palette->sun;
      if (d2 > ring * ring) {
        c = color32_mix(palette->sun, palette->sky_b, 100);
      }
      slime_set_pixel(buf, x, y, c);
    }
  }
}

static void slime_draw_scene_moon_and_stars(const virtual_pet_view_t *view,
                                            lv_color32_t *buf,
                                            const slime_palette_t *palette) {
  if (!view || !buf || !palette) {
    return;
  }

  static const int k_stars[][2] = {
      {8, 9}, {18, 6}, {27, 12}, {36, 7}, {44, 14}, {56, 10},
      {64, 6}, {72, 11}, {84, 8}, {14, 18}, {30, 20}, {52, 17},
  };

  for (size_t i = 0; i < sizeof(k_stars) / sizeof(k_stars[0]); ++i) {
    int twinkle = wrap_mod(view->anim_tick / 2 + (int)i * 3, 7);
    if (twinkle >= 5) {
      continue;
    }
    int sx = k_stars[i][0];
    int sy = k_stars[i][1];
    slime_set_pixel(buf, sx, sy, palette->star);
    if (twinkle <= 1) {
      slime_set_pixel(buf, sx - 1, sy, palette->star);
      slime_set_pixel(buf, sx + 1, sy, palette->star);
    }
  }

  int cx = 72;
  int cy = 16;
  int radius = 7;
  for (int y = cy - radius; y <= cy + radius; ++y) {
    for (int x = cx - radius; x <= cx + radius; ++x) {
      int dx = x - cx;
      int dy = y - cy;
      if (dx * dx + dy * dy <= radius * radius) {
        slime_set_pixel(buf, x, y, palette->moon);
      }
    }
  }
  for (int y = cy - radius + 1; y <= cy + radius - 1; ++y) {
    for (int x = cx - radius + 3; x <= cx + radius + 1; ++x) {
      int dx = x - (cx + 2);
      int dy = y - cy;
      if (dx * dx + dy * dy <= (radius - 1) * (radius - 1)) {
        slime_set_pixel(buf, x, y, palette->sky_b);
      }
    }
  }
}

static void slime_draw_scene_rain(const virtual_pet_view_t *view, lv_color32_t *buf,
                                  int y_start, int y_end,
                                  const slime_palette_t *palette) {
  if (!view || !buf || !palette) {
    return;
  }

  int top = clamp_int(y_start, 0, SLIME_CANVAS_H - 1);
  int bottom = clamp_int(y_end, 0, SLIME_CANVAS_H - 1);
  if (bottom <= top) {
    return;
  }

  for (int lane = 0; lane < 16; ++lane) {
    int seed = lane * 9 + wrap_mod(view->anim_tick * 3 + lane * 5, 27);
    for (int y = top + (lane % 4); y < bottom; y += 7) {
      int x = wrap_mod(seed + y / 2, SLIME_CANVAS_W);
      slime_set_pixel(buf, x, y, palette->rain);
      slime_set_pixel(buf, x + 1, y + 1, palette->rain);
      if ((lane & 1) == 0) {
        slime_set_pixel(buf, x + 1, y + 2, palette->rain);
      }
    }
  }

  lv_color32_t puddle = color32_mix(palette->rain, palette->cloud, 110);
  int puddle_y = clamp_int(bottom + 2, 0, SLIME_CANVAS_H - 1);
  for (int x = 4 + ((view->anim_tick / 3) & 1); x < SLIME_CANVAS_W - 4; x += 14) {
    slime_set_pixel(buf, x, puddle_y, puddle);
    slime_set_pixel(buf, x + 1, puddle_y, puddle);
    slime_set_pixel(buf, x + 2, puddle_y, puddle);
  }
}

static void slime_draw_scene_forest_trees(const virtual_pet_view_t *view,
                                          lv_color32_t *buf, int ground_y,
                                          const slime_palette_t *palette) {
  if (!view || !buf || !palette) {
    return;
  }

  lv_color32_t trunk = color32_mix(palette->hill_b, palette->outline, 84);
  lv_color32_t leaf = color32_mix(palette->grass_a, palette->hill_a, 70);
  int base_y = clamp_int(ground_y - 1, 8, SLIME_CANVAS_H - 6);

  for (int i = 0; i < 4; ++i) {
    int x = 5 + i * 22 + ((i & 1) ? 3 : 0);
    int trunk_h = 8 + (i % 2);
    for (int y = 0; y < trunk_h; ++y) {
      slime_set_pixel(buf, x, base_y - y, trunk);
      slime_set_pixel(buf, x + 1, base_y - y, trunk);
    }
    for (int y = 0; y < 6; ++y) {
      int span = 5 - abs(2 - y);
      for (int dx = -span; dx <= span; ++dx) {
        int px = x + dx;
        int py = base_y - trunk_h - y + (dx & 1 ? 0 : 1);
        if (((px + py + view->anim_tick / 4) & 7) == 0) {
          slime_set_pixel(buf, px, py, palette->sparkle);
        } else {
          slime_set_pixel(buf, px, py, leaf);
        }
      }
    }
  }
}

static void slime_draw_scene_beach(const virtual_pet_view_t *view, lv_color32_t *buf,
                                   int ground_y, const slime_palette_t *palette) {
  if (!view || !buf || !palette) {
    return;
  }

  const char(*cloud_tile)[SLIME_BG_TILE_W + 1] = *slime_scene_cloud_tile(SLIME_SCENE_BEACH);
  slime_draw_sky(buf, palette);
  slime_draw_scene_sun(view, buf, palette, false);
  slime_draw_tile_layer(buf, 7, view->anim_tick / 5, cloud_tile, palette);

  lv_color32_t sea_a = color32_mix(palette->hill_a, palette->sky_a, 58);
  lv_color32_t sea_b = color32_mix(palette->hill_b, palette->sky_b, 42);
  lv_color32_t foam = color32_mix(palette->cloud, palette->highlight, 90);
  int sea_top = clamp_int(ground_y - 10, 16, SLIME_CANVAS_H - 24);
  int shore = clamp_int(ground_y + 2, sea_top + 4, SLIME_CANVAS_H - 10);

  for (int y = sea_top; y < shore; ++y) {
    int mix = (y - sea_top) * 190 / (shore - sea_top + 1);
    for (int x = 0; x < SLIME_CANVAS_W; ++x) {
      lv_color32_t c = color32_mix(sea_a, sea_b, (uint8_t)mix);
      if (((x + view->anim_tick / 2 + y) & 7) == 0) {
        c = color32_mix(c, foam, 48);
      }
      slime_set_pixel(buf, x, y, c);
    }
  }

  for (int y = shore; y < SLIME_CANVAS_H; ++y) {
    for (int x = 0; x < SLIME_CANVAS_W; ++x) {
      lv_color32_t sand = ((x + y) & 1) ? palette->grass_a : palette->grass_b;
      if (((x + y + view->anim_tick / 3) % 11) == 0) {
        sand = color32_mix(sand, palette->sparkle, 34);
      }
      slime_set_pixel(buf, x, y, sand);
    }
  }

  for (int x = 6; x < SLIME_CANVAS_W - 6; x += 12) {
    int y = shore + ((x / 3 + view->anim_tick / 2) & 1);
    slime_set_pixel(buf, x, y, foam);
    slime_set_pixel(buf, x + 1, y, foam);
  }
}

static void slime_draw_ground_contact_line(lv_color32_t *buf, int ground_y,
                                           const slime_palette_t *palette) {
  if (!buf || !palette) {
    return;
  }

  int y0 = clamp_int(ground_y + 1, 0, SLIME_CANVAS_H - 1);
  int y1 = clamp_int(ground_y + 2, 0, SLIME_CANVAS_H - 1);
  lv_color32_t top = color32_mix(palette->grass_a, palette->cloud, 44);
  lv_color32_t edge = color32_mix(palette->grass_b, palette->hill_b, 56);

  for (int x = 0; x < SLIME_CANVAS_W; ++x) {
    slime_set_pixel(buf, x, y0, top);
    if ((x & 1) == 0) {
      slime_set_pixel(buf, x, y1, edge);
    }
  }
}

static void slime_draw_ground_details(const virtual_pet_view_t *view, lv_color32_t *buf,
                                      int grass_y, slime_scene_kind_t scene,
                                      const slime_palette_t *palette) {
  if (!view || !buf || !palette) {
    return;
  }

  if (scene == SLIME_SCENE_MEADOW || scene == SLIME_SCENE_SUNSET) {
    lv_color32_t flower = color32_mix(palette->sparkle, palette->cloud, 60);
    for (int i = 0; i < 9; ++i) {
      int x = 6 + i * 10 + ((i & 1) ? 2 : 0);
      int y = grass_y + 1 + (i % 3);
      if (wrap_mod(view->anim_tick / 6 + i, 5) != 0) {
        slime_set_pixel(buf, x, y, flower);
      }
    }
  } else if (scene == SLIME_SCENE_NIGHT) {
    for (int i = 0; i < 6; ++i) {
      int x = 10 + i * 14;
      int y = grass_y - 4 - (i % 2) * 2;
      if (wrap_mod(view->anim_tick / 5 + i * 2, 6) <= 1) {
        slime_set_pixel(buf, x, y, palette->star);
      }
    }
  } else if (scene == SLIME_SCENE_BEACH) {
    lv_color32_t shell = color32_mix(palette->sparkle, palette->cloud, 72);
    for (int i = 0; i < 8; ++i) {
      int x = 5 + i * 11 + ((i & 1) ? 1 : 0);
      int y = grass_y + 2 + (i % 2);
      slime_set_pixel(buf, x, y, shell);
    }
  }
}

static void slime_draw_indoor_room(const virtual_pet_view_t *view, lv_color32_t *buf,
                                   int ground_y, bool night,
                                   const slime_palette_t *palette) {
  if (!view || !buf || !palette) {
    return;
  }

  int wall_bottom = clamp_int(ground_y - 2, 10, SLIME_CANVAS_H - 12);
  lv_color32_t wall_top = palette->sky_b;
  lv_color32_t wall_mid = color32_mix(palette->sky_b, palette->cloud, 68);
  lv_color32_t floor_a = palette->grass_a;
  lv_color32_t floor_b = palette->grass_b;
  lv_color32_t trim = palette->hill_b;

  for (int y = 0; y < SLIME_CANVAS_H; ++y) {
    for (int x = 0; x < SLIME_CANVAS_W; ++x) {
      lv_color32_t c;
      if (y <= wall_bottom) {
        int mix = (y * 180) / (wall_bottom + 1);
        c = color32_mix(wall_top, wall_mid, (uint8_t)mix);
        if (((x + y) & 7) == 0) {
          c = color32_mix(c, palette->cloud, 28);
        }
      } else {
        c = ((x / 6) & 1) ? floor_a : floor_b;
        if ((y & 3) == 0) {
          c = color32_mix(c, trim, 24);
        }
      }
      slime_set_pixel(buf, x, y, c);
    }
  }

  // Wall trim / floor edge.
  for (int x = 0; x < SLIME_CANVAS_W; ++x) {
    slime_set_pixel(buf, x, wall_bottom + 1, trim);
  }

  // Window.
  int wx = 8;
  int wy = 10;
  int ww = 24;
  int wh = 18;
  lv_color32_t frame = color32_mix(trim, palette->outline, 60);
  lv_color32_t glass_a = night ? lv_color32_make(0x3A, 0x4E, 0x77, 0xFF)
                               : lv_color32_make(0x90, 0xD7, 0xFF, 0xFF);
  lv_color32_t glass_b = night ? lv_color32_make(0x24, 0x35, 0x55, 0xFF)
                               : lv_color32_make(0xD1, 0xF0, 0xFF, 0xFF);
  for (int y = 0; y < wh; ++y) {
    for (int x = 0; x < ww; ++x) {
      int px = wx + x;
      int py = wy + y;
      if (x == 0 || x == ww - 1 || y == 0 || y == wh - 1 || x == ww / 2 ||
          y == wh / 2) {
        slime_set_pixel(buf, px, py, frame);
      } else {
        lv_color32_t g = color32_mix(glass_a, glass_b, (uint8_t)((y * 180) / wh));
        if (night && ((x + y + view->anim_tick / 4) & 7) == 0) {
          g = color32_mix(g, palette->star, 70);
        }
        slime_set_pixel(buf, px, py, g);
      }
    }
  }

  // Small shelf.
  int shelf_y = wall_bottom - 14;
  for (int x = 56; x < 90; ++x) {
    slime_set_pixel(buf, x, shelf_y, frame);
    if ((x & 1) == 0) {
      slime_set_pixel(buf, x, shelf_y + 1, trim);
    }
  }
  slime_set_pixel(buf, 62, shelf_y - 1, palette->sparkle);
  slime_set_pixel(buf, 70, shelf_y - 2, palette->cloud);
  slime_set_pixel(buf, 78, shelf_y - 1, palette->sparkle);
}

static void slime_draw_environment(const virtual_pet_view_t *view, lv_color32_t *buf,
                                   int ground_y,
                                   const slime_palette_t *palette) {
  if (!view || !buf || !palette) {
    return;
  }

  slime_scene_kind_t scene = slime_effective_scene_kind(view);
  const char(*cloud_tile)[SLIME_BG_TILE_W + 1] = *slime_scene_cloud_tile(scene);
  const char(*hills_tile)[SLIME_BG_TILE_W + 1] = *slime_scene_hills_tile(scene);
  const char(*grass_tile)[SLIME_BG_TILE_W + 1] = *slime_scene_grass_tile(scene);

  int cloud_y_a = SLIME_CANVAS_H / 14;
  int cloud_y_b = SLIME_CANVAS_H / 5;
  int hill_y = clamp_int(ground_y - SLIME_BG_TILE_H - 8, 24, SLIME_CANVAS_H - 24);
  int grass_y = clamp_int(ground_y + 2, 0, SLIME_CANVAS_H - SLIME_BG_TILE_H);

  if (scene == SLIME_SCENE_ROOM_DAY || scene == SLIME_SCENE_ROOM_NIGHT) {
    slime_draw_indoor_room(view, buf, ground_y, scene == SLIME_SCENE_ROOM_NIGHT,
                           palette);
    slime_draw_ground_contact_line(buf, ground_y, palette);
    return;
  }

  if (scene == SLIME_SCENE_BEACH) {
    slime_draw_scene_beach(view, buf, ground_y, palette);
    slime_draw_ground_details(view, buf, grass_y, scene, palette);
    slime_draw_ground_contact_line(buf, ground_y, palette);
    return;
  }

  slime_draw_sky(buf, palette);

  if (scene == SLIME_SCENE_NIGHT) {
    slime_draw_scene_moon_and_stars(view, buf, palette);
  } else {
    slime_draw_scene_sun(view, buf, palette, scene == SLIME_SCENE_SUNSET);
  }

  slime_draw_tile_layer(buf, cloud_y_a, view->anim_tick / 4, cloud_tile, palette);
  slime_draw_tile_layer(buf, cloud_y_b, 10 + view->anim_tick / 6, cloud_tile, palette);
  slime_draw_tile_layer(buf, hill_y - 6, view->anim_tick / 14 + 8, hills_tile, palette);
  slime_draw_tile_layer(buf, hill_y, view->anim_tick / 8, hills_tile, palette);
  slime_draw_tile_layer(buf, grass_y, view->anim_tick / 3, grass_tile, palette);

  if (scene == SLIME_SCENE_RAIN) {
    slime_draw_scene_rain(view, buf, cloud_y_a + 2, grass_y + 2, palette);
  }
  if (scene == SLIME_SCENE_FOREST) {
    slime_draw_scene_forest_trees(view, buf, ground_y, palette);
  }
  slime_draw_ground_details(view, buf, grass_y, scene, palette);
  slime_draw_ground_contact_line(buf, ground_y, palette);
}

typedef enum {
  SLIME_EYE_DOT = 0,
  SLIME_EYE_LINE,
  SLIME_EYE_BIG,
  SLIME_EYE_ANGRY,
  SLIME_EYE_DROOP,
  SLIME_EYE_WINK,
  SLIME_EYE_STAR,
} slime_eye_style_t;

typedef enum {
  SLIME_MOUTH_FLAT = 0,
  SLIME_MOUTH_SMILE,
  SLIME_MOUTH_SAD,
  SLIME_MOUTH_ANGRY,
  SLIME_MOUTH_OPEN,
  SLIME_MOUTH_SMALL,
  SLIME_MOUTH_CHEW,
} slime_mouth_style_t;

typedef struct {
  slime_eye_style_t left_eye;
  slime_eye_style_t right_eye;
  slime_mouth_style_t mouth;
  bool blush;
  bool sweat;
  bool tongue;
} slime_face_profile_t;

static int slime_anim_phase(const virtual_pet_view_t *view) {
  if (!view) {
    return 0;
  }
  return wrap_mod(view->anim_seq_index * 3 + view->anim_frame_tick + view->anim_tick,
                  8);
}

static int slime_coord_x(int px16) {
  int value = (px16 * SLIME_PIXEL_W + 8) / 16;
  return clamp_int(value, 0, SLIME_PIXEL_W - 1);
}

static int slime_coord_y(int py16) {
  int value = (py16 * SLIME_PIXEL_H + 8) / 16;
  return clamp_int(value, 0, SLIME_PIXEL_H - 1);
}

static slime_seq_kind_t slime_safe_seq_kind(const virtual_pet_view_t *view) {
  if (!view) {
    return SLIME_SEQ_KIND_IDLE;
  }

  switch ((slime_seq_kind_t)view->anim_seq_kind) {
  case SLIME_SEQ_KIND_IDLE:
  case SLIME_SEQ_KIND_WALK:
  case SLIME_SEQ_KIND_PLAY:
  case SLIME_SEQ_KIND_FEED:
  case SLIME_SEQ_KIND_CLEAN:
  case SLIME_SEQ_KIND_CURE:
  case SLIME_SEQ_KIND_SLEEP:
  case SLIME_SEQ_KIND_SICK:
    return (slime_seq_kind_t)view->anim_seq_kind;
  default:
    return SLIME_SEQ_KIND_IDLE;
  }
}

static int slime_frame_top_row(int frame_idx) {
  int idx = clamp_int(frame_idx, 0, SLIME_FRAME_COUNT - 1);
  for (int y = 0; y < SLIME_PIXEL_H; ++y) {
    for (int x = 0; x < SLIME_PIXEL_W; ++x) {
      if (slime_frame_sample((uint8_t)idx, (uint8_t)x, (uint8_t)y) != '.') {
        return y;
      }
    }
  }
  return 0;
}

static int slime_frame_bottom_row(int frame_idx) {
  int idx = clamp_int(frame_idx, 0, SLIME_FRAME_COUNT - 1);
  for (int y = SLIME_PIXEL_H - 1; y >= 0; --y) {
    for (int x = 0; x < SLIME_PIXEL_W; ++x) {
      if (slime_frame_sample((uint8_t)idx, (uint8_t)x, (uint8_t)y) != '.') {
        return y;
      }
    }
  }
  return SLIME_PIXEL_H - 1;
}

static void slime_build_face_profile(const virtual_pet_view_t *view,
                                     slime_face_profile_t *face) {
  if (!view || !face) {
    return;
  }

  *face = (slime_face_profile_t){
      .left_eye = SLIME_EYE_BIG,
      .right_eye = SLIME_EYE_BIG,
      .mouth = SLIME_MOUTH_SMALL,
      .blush = true,
      .sweat = false,
      .tongue = false,
  };

  int phase = slime_anim_phase(view);
  slime_seq_kind_t seq_kind = slime_safe_seq_kind(view);

  switch (view->emotion) {
  case VIRTUAL_PET_EMOTION_HAPPY:
    face->mouth = SLIME_MOUTH_SMILE;
    face->blush = true;
    break;
  case VIRTUAL_PET_EMOTION_SAD:
    face->mouth = SLIME_MOUTH_SAD;
    face->blush = false;
    break;
  case VIRTUAL_PET_EMOTION_ANGRY:
    face->left_eye = SLIME_EYE_ANGRY;
    face->right_eye = SLIME_EYE_ANGRY;
    face->mouth = SLIME_MOUTH_ANGRY;
    face->blush = false;
    break;
  case VIRTUAL_PET_EMOTION_THINKING:
    face->left_eye = SLIME_EYE_DROOP;
    face->mouth = SLIME_MOUTH_SMALL;
    face->blush = false;
    break;
  case VIRTUAL_PET_EMOTION_SURPRISED:
  case VIRTUAL_PET_EMOTION_SHOCKED:
    face->left_eye = SLIME_EYE_BIG;
    face->right_eye = SLIME_EYE_BIG;
    face->mouth = SLIME_MOUTH_OPEN;
    break;
  default:
    break;
  }

  switch (seq_kind) {
  case SLIME_SEQ_KIND_WALK:
    face->mouth = SLIME_MOUTH_SMALL;
    face->blush = true;
    // Walking should not look like a wink/half-close.
    face->left_eye = SLIME_EYE_BIG;
    face->right_eye = SLIME_EYE_BIG;
    break;
  case SLIME_SEQ_KIND_PLAY:
    face->mouth = SLIME_MOUTH_SMILE;
    face->blush = true;
    if ((phase & 2) == 0) {
      face->left_eye = SLIME_EYE_WINK;
      face->right_eye = SLIME_EYE_DOT;
    } else {
      face->left_eye = SLIME_EYE_DOT;
      face->right_eye = SLIME_EYE_WINK;
    }
    break;
  case SLIME_SEQ_KIND_FEED:
    face->mouth = SLIME_MOUTH_CHEW;
    face->blush = true;
    face->tongue = ((phase & 1) == 0);
    if ((phase & 3) == 1) {
      face->left_eye = SLIME_EYE_BIG;
      face->right_eye = SLIME_EYE_BIG;
    }
    break;
  case SLIME_SEQ_KIND_CLEAN:
    face->left_eye = SLIME_EYE_LINE;
    face->right_eye = SLIME_EYE_LINE;
    face->mouth = SLIME_MOUTH_SMILE;
    face->blush = true;
    break;
  case SLIME_SEQ_KIND_CURE:
    if (view->action_anim_ticks > action_anim_ticks_for(VIRTUAL_PET_ACTION_CURE) / 2) {
      face->left_eye = SLIME_EYE_BIG;
      face->right_eye = SLIME_EYE_BIG;
      face->mouth = SLIME_MOUTH_SMALL;
      face->sweat = true;
    } else {
      face->left_eye = SLIME_EYE_DOT;
      face->right_eye = SLIME_EYE_DOT;
      face->mouth = SLIME_MOUTH_SMILE;
    }
    break;
  case SLIME_SEQ_KIND_SLEEP:
    face->left_eye = SLIME_EYE_LINE;
    face->right_eye = SLIME_EYE_LINE;
    face->mouth = SLIME_MOUTH_FLAT;
    face->blush = false;
    break;
  case SLIME_SEQ_KIND_SICK:
    face->left_eye = SLIME_EYE_DROOP;
    face->right_eye = SLIME_EYE_DROOP;
    face->mouth = SLIME_MOUTH_SAD;
    face->blush = false;
    face->sweat = true;
    break;
  case SLIME_SEQ_KIND_IDLE:
  default:
    break;
  }

  if (view->health_state == VIRTUAL_PET_HEALTH_CRITICAL) {
    face->left_eye = SLIME_EYE_BIG;
    face->right_eye = SLIME_EYE_BIG;
    face->mouth = SLIME_MOUTH_SMALL;
    face->sweat = true;
    face->blush = false;
  }

  if (view->game_over) {
    face->left_eye = SLIME_EYE_DROOP;
    face->right_eye = SLIME_EYE_DROOP;
    face->mouth = SLIME_MOUTH_SAD;
    face->blush = false;
  }

  if (view->game_won && phase == 0) {
    face->left_eye = SLIME_EYE_STAR;
    face->right_eye = SLIME_EYE_STAR;
    face->mouth = SLIME_MOUTH_SMILE;
    face->blush = true;
  }

  if (view->blink_ticks > 0 && !view->is_sleeping &&
      seq_kind != SLIME_SEQ_KIND_PLAY && seq_kind != SLIME_SEQ_KIND_CURE &&
      face->left_eye != SLIME_EYE_STAR && face->right_eye != SLIME_EYE_STAR) {
    face->left_eye = SLIME_EYE_LINE;
    face->right_eye = SLIME_EYE_LINE;
  }
}

static void slime_draw_eye_style(lv_color32_t *buf, int ox, int oy, int scale, int x,
                                 int y, slime_eye_style_t style, bool is_right,
                                 const slime_palette_t *palette) {
  if (!buf || !palette) {
    return;
  }

  switch (style) {
  case SLIME_EYE_BIG:
    slime_draw_px_scaled(buf, ox, oy, scale, x - 1, y - 1, palette->eye);
    slime_draw_px_scaled(buf, ox, oy, scale, x, y - 1, palette->eye);
    slime_draw_px_scaled(buf, ox, oy, scale, x - 1, y, palette->eye);
    slime_draw_px_scaled(buf, ox, oy, scale, x, y, palette->eye);
    if (SLIME_PIXEL_W >= 24) {
      // 更幼态的大眼：在24x24及以上资源上扩成3x2并补一颗下缘像素。
      slime_draw_px_scaled(buf, ox, oy, scale, x + 1, y - 1, palette->eye);
      slime_draw_px_scaled(buf, ox, oy, scale, x + 1, y, palette->eye);
      slime_draw_px_scaled(buf, ox, oy, scale, x, y + 1, palette->eye);
    }
    break;
  case SLIME_EYE_LINE:
  case SLIME_EYE_WINK:
    slime_draw_px_scaled(buf, ox, oy, scale, x - 1, y, palette->eye);
    slime_draw_px_scaled(buf, ox, oy, scale, x, y, palette->eye);
    if (SLIME_PIXEL_W >= 24) {
      slime_draw_px_scaled(buf, ox, oy, scale, x + 1, y, palette->eye);
    }
    break;
  case SLIME_EYE_ANGRY:
    if (is_right) {
      slime_draw_px_scaled(buf, ox, oy, scale, x - 1, y, palette->eye);
      slime_draw_px_scaled(buf, ox, oy, scale, x, y - 1, palette->eye);
    } else {
      slime_draw_px_scaled(buf, ox, oy, scale, x - 1, y - 1, palette->eye);
      slime_draw_px_scaled(buf, ox, oy, scale, x, y, palette->eye);
    }
    break;
  case SLIME_EYE_DROOP:
    if (is_right) {
      slime_draw_px_scaled(buf, ox, oy, scale, x - 1, y, palette->eye);
      slime_draw_px_scaled(buf, ox, oy, scale, x, y + 1, palette->eye);
    } else {
      slime_draw_px_scaled(buf, ox, oy, scale, x - 1, y + 1, palette->eye);
      slime_draw_px_scaled(buf, ox, oy, scale, x, y, palette->eye);
    }
    break;
  case SLIME_EYE_STAR:
    slime_draw_px_scaled(buf, ox, oy, scale, x - 1, y, palette->sparkle);
    slime_draw_px_scaled(buf, ox, oy, scale, x, y, palette->sparkle);
    slime_draw_px_scaled(buf, ox, oy, scale, x - 1, y - 1, palette->sparkle);
    slime_draw_px_scaled(buf, ox, oy, scale, x - 1, y + 1, palette->sparkle);
    break;
  case SLIME_EYE_DOT:
  default:
    slime_draw_px_scaled(buf, ox, oy, scale, x - 1, y, palette->eye);
    if (SLIME_PIXEL_W >= 24) {
      slime_draw_px_scaled(buf, ox, oy, scale, x, y, palette->eye);
    }
    break;
  }
}

static bool slime_eye_has_glint(slime_eye_style_t style) {
  return style == SLIME_EYE_BIG || style == SLIME_EYE_DOT;
}

static int slime_blush_flash_level(const virtual_pet_view_t *view,
                                   slime_seq_kind_t seq_kind, int phase) {
  if (!view) {
    return 0;
  }
  if (view->health_state == VIRTUAL_PET_HEALTH_CRITICAL || view->is_sick ||
      view->game_over) {
    return 0;
  }

  switch (view->emotion) {
  case VIRTUAL_PET_EMOTION_HAPPY:
    return (phase & 1) ? 2 : 1;
  case VIRTUAL_PET_EMOTION_SURPRISED:
  case VIRTUAL_PET_EMOTION_SHOCKED:
    return (phase & 1) ? 1 : 0;
  case VIRTUAL_PET_EMOTION_THINKING:
    return ((phase + 1) % 4 == 0) ? 1 : 0;
  case VIRTUAL_PET_EMOTION_SAD:
  case VIRTUAL_PET_EMOTION_ANGRY:
    return 0;
  default:
    break;
  }

  if (seq_kind == SLIME_SEQ_KIND_PLAY || seq_kind == SLIME_SEQ_KIND_FEED) {
    return (phase & 1) ? 2 : 1;
  }
  if (seq_kind == SLIME_SEQ_KIND_CURE) {
    return (phase & 1) ? 1 : 0;
  }
  return ((phase + view->anim_tick) % 5 == 0) ? 1 : 0;
}

static int slime_face_bob_offset(const virtual_pet_view_t *view,
                                 slime_seq_kind_t seq_kind, int phase) {
  if (!view) {
    return 0;
  }

  switch (seq_kind) {
  case SLIME_SEQ_KIND_WALK: {
    static const int k_walk_face_bob[] = {0, -1, 0, 1, 0, -1, 0, 1};
    int idx = wrap_mod(phase, (int)(sizeof(k_walk_face_bob) /
                                    sizeof(k_walk_face_bob[0])));
    return k_walk_face_bob[idx];
  }
  case SLIME_SEQ_KIND_PLAY: {
    static const int k_play_face_bob[] = {-1, 0, -1, 0, 1, 0, 1, 0};
    int idx = wrap_mod(phase, (int)(sizeof(k_play_face_bob) /
                                    sizeof(k_play_face_bob[0])));
    return k_play_face_bob[idx];
  }
  case SLIME_SEQ_KIND_FEED: {
    static const int k_feed_face_bob[] = {0, 0, -1, 0, 1, 0, 0, 0};
    int idx = wrap_mod(phase, (int)(sizeof(k_feed_face_bob) /
                                    sizeof(k_feed_face_bob[0])));
    return k_feed_face_bob[idx];
  }
  case SLIME_SEQ_KIND_CURE:
    return (phase & 1) ? 0 : -1;
  default:
    return 0;
  }
}

static void slime_draw_mouth_style(lv_color32_t *buf, int ox, int oy, int scale,
                                   int mouth_y, slime_mouth_style_t style,
                                   bool tongue, int phase,
                                   const slime_palette_t *palette) {
  if (!buf || !palette) {
    return;
  }

  int m6 = slime_coord_x(6);
  int m7 = slime_coord_x(7);
  int m8 = slime_coord_x(8);
  int m9 = slime_coord_x(9);

  switch (style) {
  case SLIME_MOUTH_SMILE:
    slime_draw_px_scaled(buf, ox, oy, scale, m6, mouth_y, palette->mouth);
    slime_draw_px_scaled(buf, ox, oy, scale, m9, mouth_y, palette->mouth);
    slime_draw_px_scaled(buf, ox, oy, scale, m7, mouth_y + 1, palette->mouth);
    slime_draw_px_scaled(buf, ox, oy, scale, m8, mouth_y + 1, palette->mouth);
    break;
  case SLIME_MOUTH_SAD:
    slime_draw_px_scaled(buf, ox, oy, scale, m7, mouth_y, palette->mouth);
    slime_draw_px_scaled(buf, ox, oy, scale, m8, mouth_y, palette->mouth);
    slime_draw_px_scaled(buf, ox, oy, scale, m6, mouth_y - 1, palette->mouth);
    slime_draw_px_scaled(buf, ox, oy, scale, m9, mouth_y - 1, palette->mouth);
    break;
  case SLIME_MOUTH_ANGRY:
    slime_draw_px_scaled(buf, ox, oy, scale, m6, mouth_y, palette->mouth);
    slime_draw_px_scaled(buf, ox, oy, scale, m7, mouth_y - 1, palette->mouth);
    slime_draw_px_scaled(buf, ox, oy, scale, m8, mouth_y, palette->mouth);
    slime_draw_px_scaled(buf, ox, oy, scale, m9, mouth_y - 1, palette->mouth);
    break;
  case SLIME_MOUTH_OPEN:
    slime_draw_px_scaled(buf, ox, oy, scale, m7, mouth_y, palette->mouth);
    slime_draw_px_scaled(buf, ox, oy, scale, m8, mouth_y, palette->mouth);
    slime_draw_px_scaled(buf, ox, oy, scale, m7, mouth_y + 1, palette->mouth);
    slime_draw_px_scaled(buf, ox, oy, scale, m8, mouth_y + 1, palette->mouth);
    break;
  case SLIME_MOUTH_SMALL:
    slime_draw_px_scaled(buf, ox, oy, scale, m7, mouth_y, palette->mouth);
    slime_draw_px_scaled(buf, ox, oy, scale, m8, mouth_y, palette->mouth);
    break;
  case SLIME_MOUTH_CHEW:
    if ((phase & 1) == 0) {
      slime_draw_px_scaled(buf, ox, oy, scale, m7, mouth_y, palette->mouth);
      slime_draw_px_scaled(buf, ox, oy, scale, m8, mouth_y + 1, palette->mouth);
      if (tongue) {
        slime_draw_px_scaled(buf, ox, oy, scale, m7, mouth_y + 1, palette->blush);
      }
    } else {
      slime_draw_px_scaled(buf, ox, oy, scale, m8, mouth_y, palette->mouth);
      slime_draw_px_scaled(buf, ox, oy, scale, m7, mouth_y + 1, palette->mouth);
      if (tongue) {
        slime_draw_px_scaled(buf, ox, oy, scale, m8, mouth_y + 1, palette->blush);
      }
    }
    break;
  case SLIME_MOUTH_FLAT:
  default:
    slime_draw_px_scaled(buf, ox, oy, scale, m7, mouth_y, palette->mouth);
    slime_draw_px_scaled(buf, ox, oy, scale, m8, mouth_y, palette->mouth);
    break;
  }
}

static void slime_draw_face(const virtual_pet_view_t *view, lv_color32_t *buf, int ox,
                            int oy, int scale, const slime_palette_t *palette) {
  if (!view || !buf || !palette) {
    return;
  }

  slime_face_profile_t face;
  slime_build_face_profile(view, &face);
  int phase = slime_anim_phase(view);
  slime_seq_kind_t seq_kind = slime_safe_seq_kind(view);
  const slime_anim_sequence_t *seq = slime_sequence_from_kind(seq_kind);
  int frame_idx = 0;
  if (seq && seq->frames && seq->length > 0) {
    int seq_idx = wrap_mod(view->anim_seq_index, seq->length);
    frame_idx = clamp_int((int)seq->frames[seq_idx], 0, SLIME_FRAME_COUNT - 1);
  }
  int frame_top = slime_frame_top_row(frame_idx);
  int gaze_unit = SLIME_PIXEL_W >= 24 ? 2 : 1;
  int gaze_shift_x = 0;
  if (seq_kind == SLIME_SEQ_KIND_WALK || seq_kind == SLIME_SEQ_KIND_PLAY ||
      seq_kind == SLIME_SEQ_KIND_FEED) {
    gaze_shift_x = view->facing_right ? gaze_unit : -gaze_unit;
  }

  int left_eye_x =
      clamp_int(slime_coord_x(5) + gaze_shift_x, 3, SLIME_PIXEL_W - 8);
  int right_eye_x = clamp_int(slime_coord_x(10) + gaze_shift_x, left_eye_x + 5,
                              SLIME_PIXEL_W - 3);
  int eye_y = slime_coord_y(seq_kind == SLIME_SEQ_KIND_PLAY ? 7 : 8);
  int mouth_y = slime_coord_y((seq_kind == SLIME_SEQ_KIND_PLAY ||
                               seq_kind == SLIME_SEQ_KIND_FEED)
                                  ? 10
                                  : 11);
  int shape_bob_y = clamp_int((frame_top - 3) / 2, -1, 2);
  int face_bob_y = slime_face_bob_offset(view, seq_kind, phase) + shape_bob_y;
  eye_y += face_bob_y;
  mouth_y += face_bob_y;
  eye_y = clamp_int(eye_y, 3, SLIME_PIXEL_H - 6);
  mouth_y = clamp_int(mouth_y, eye_y + 2, SLIME_PIXEL_H - 3);

  slime_draw_eye_style(buf, ox, oy, scale, left_eye_x, eye_y, face.left_eye, false,
                       palette);
  slime_draw_eye_style(buf, ox, oy, scale, right_eye_x, eye_y, face.right_eye, true,
                       palette);

  if (slime_eye_has_glint(face.left_eye)) {
    slime_draw_px_scaled(buf, ox, oy, scale, left_eye_x - 1, eye_y - 1, palette->cloud);
  }
  if (slime_eye_has_glint(face.right_eye)) {
    slime_draw_px_scaled(buf, ox, oy, scale, right_eye_x - 1, eye_y - 1,
                         palette->cloud);
  }

  int blush_level =
      face.blush ? slime_blush_flash_level(view, seq_kind, phase) : 0;
  if (blush_level > 0) {
    int blush_y = clamp_int(eye_y + 2, 1, SLIME_PIXEL_H - 2);
    int blush_left_x = slime_coord_x(4);
    int blush_right_x = slime_coord_x(11);
    slime_draw_px_scaled(buf, ox, oy, scale, blush_left_x, blush_y, palette->blush);
    slime_draw_px_scaled(buf, ox, oy, scale, blush_right_x, blush_y, palette->blush);
    if (SLIME_PIXEL_W >= 24) {
      slime_draw_px_scaled(buf, ox, oy, scale, blush_left_x + 1, blush_y,
                           palette->blush);
      slime_draw_px_scaled(buf, ox, oy, scale, blush_right_x - 1, blush_y,
                           palette->blush);
      if (blush_level > 1) {
        slime_draw_px_scaled(buf, ox, oy, scale, blush_left_x, blush_y + 1,
                             palette->blush);
        slime_draw_px_scaled(buf, ox, oy, scale, blush_right_x, blush_y + 1,
                             palette->blush);
      }
    }
  }

  if (face.sweat) {
    int sweat_y0 = clamp_int(slime_coord_y(5) + face_bob_y, 1, SLIME_PIXEL_H - 2);
    int sweat_y1 = clamp_int(slime_coord_y(6) + face_bob_y, 1, SLIME_PIXEL_H - 2);
    int sweat_y2 = clamp_int(slime_coord_y(7) + face_bob_y, 1, SLIME_PIXEL_H - 2);
    slime_draw_px_scaled(buf, ox, oy, scale, slime_coord_x(11), sweat_y0, palette->sweat);
    slime_draw_px_scaled(buf, ox, oy, scale, slime_coord_x(12), sweat_y1, palette->sweat);
    slime_draw_px_scaled(buf, ox, oy, scale, slime_coord_x(11), sweat_y2, palette->sweat);
  }

  slime_draw_mouth_style(buf, ox, oy, scale, mouth_y, face.mouth, face.tongue, phase,
                         palette);
}

static void slime_draw_shadow(lv_color32_t *buf, int sprite_w, int sprite_h, int ox,
                              int ground_y, const slime_palette_t *palette) {
  if (!buf || !palette) {
    return;
  }

  int cx = ox + sprite_w / 2;
  int cy = clamp_int(ground_y + 1, 0, SLIME_CANVAS_H - 1);
  int ry = sprite_h > 50 ? 3 : 2;
  int rx = clamp_int(sprite_w / 3, 5, 20);

  lv_color32_t soft = palette->shadow;
  soft.alpha = (uint8_t)((soft.alpha * 2) / 3);

  for (int dy = -(ry + 1); dy <= (ry + 1); ++dy) {
    int span = (rx + 2) - (abs(dy) * (rx + 2)) / (ry + 2);
    for (int dx = -span; dx <= span; ++dx) {
      slime_set_pixel(buf, cx + dx, cy + dy, soft);
    }
  }

  for (int dy = -ry; dy <= ry; ++dy) {
    int span = rx - (abs(dy) * rx) / (ry + 1);
    for (int dx = -span; dx <= span; ++dx) {
      slime_set_pixel(buf, cx + dx, cy + dy, palette->shadow);
    }
  }
}

static void slime_draw_sparkles(const virtual_pet_view_t *view, lv_color32_t *buf,
                                const slime_palette_t *palette) {
  if (!view || !buf || !palette) {
    return;
  }

  if (!(view->emotion == VIRTUAL_PET_EMOTION_HAPPY || view->game_won)) {
    return;
  }

  static const int stars[6][2] = {
      {12, 10}, {58, 8}, {8, 26}, {64, 32}, {20, 4}, {52, 48},
  };
  for (int i = 0; i < 6; ++i) {
    int phase = (view->anim_tick / 3 + i) % 3;
    if (phase == 0) {
      continue;
    }
    int x = stars[i][0];
    int y = stars[i][1];
    slime_set_pixel(buf, x, y, palette->sparkle);
    if (phase == 2) {
      slime_set_pixel(buf, x - 1, y, palette->sparkle);
      slime_set_pixel(buf, x + 1, y, palette->sparkle);
      slime_set_pixel(buf, x, y - 1, palette->sparkle);
      slime_set_pixel(buf, x, y + 1, palette->sparkle);
    }
  }
}

static void slime_draw_heart_fx(lv_color32_t *buf, int ox, int oy, int scale, int x,
                                int y, const slime_palette_t *palette) {
  if (!buf || !palette) {
    return;
  }

  slime_draw_px_scaled(buf, ox, oy, scale, x, y, palette->fx_heart);
  slime_draw_px_scaled(buf, ox, oy, scale, x + 1, y, palette->fx_heart);
  slime_draw_px_scaled(buf, ox, oy, scale, x, y + 1, palette->fx_heart);
  slime_draw_px_scaled(buf, ox, oy, scale, x + 1, y + 1, palette->fx_heart);
  slime_draw_px_scaled(buf, ox, oy, scale, x, y + 2, palette->fx_heart);
}

static void slime_draw_bubble_fx(lv_color32_t *buf, int ox, int oy, int scale, int x,
                                 int y, const slime_palette_t *palette) {
  if (!buf || !palette) {
    return;
  }

  slime_draw_px_scaled(buf, ox, oy, scale, x, y, palette->fx_bubble);
  slime_draw_px_scaled(buf, ox, oy, scale, x + 1, y, palette->fx_bubble);
  slime_draw_px_scaled(buf, ox, oy, scale, x, y + 1, palette->fx_bubble);
}

static void slime_draw_action_fx(const virtual_pet_view_t *view, lv_color32_t *buf,
                                 int ox, int oy, int scale,
                                 const slime_palette_t *palette) {
  if (!view || !buf || !palette) {
    return;
  }

  slime_seq_kind_t seq_kind = slime_safe_seq_kind(view);
  int phase = slime_anim_phase(view);
  int y_top = slime_coord_y(2);
  int y_mid = slime_coord_y(5);
  int y_high = slime_coord_y(4);

  switch (seq_kind) {
  case SLIME_SEQ_KIND_FEED:
    slime_draw_heart_fx(buf, ox, oy, scale, slime_coord_x(11 + (phase & 1)),
                        slime_coord_y(6), palette);
    if ((phase & 2) == 0) {
      slime_draw_heart_fx(buf, ox, oy, scale, slime_coord_x(3), slime_coord_y(7),
                          palette);
    }
    break;
  case SLIME_SEQ_KIND_PLAY:
    slime_draw_px_scaled(buf, ox, oy, scale, slime_coord_x(2 + (phase & 1)), y_mid,
                         palette->sparkle);
    slime_draw_px_scaled(buf, ox, oy, scale, slime_coord_x(13 - (phase & 1)),
                         slime_coord_y(6), palette->sparkle);
    slime_draw_px_scaled(buf, ox, oy, scale, slime_coord_x(4),
                         slime_coord_y(3 + (phase & 1)), palette->sparkle);
    slime_draw_px_scaled(buf, ox, oy, scale, slime_coord_x(12),
                         slime_coord_y(4 + ((phase + 1) & 1)), palette->sparkle);
    break;
  case SLIME_SEQ_KIND_CLEAN:
    slime_draw_bubble_fx(buf, ox, oy, scale, slime_coord_x(2 + (phase & 1)), y_high,
                         palette);
    slime_draw_bubble_fx(buf, ox, oy, scale, slime_coord_x(12),
                         slime_coord_y(5 + ((phase + 1) & 1)), palette);
    if ((phase & 2) == 0) {
      slime_draw_bubble_fx(buf, ox, oy, scale, slime_coord_x(9), y_top, palette);
    }
    break;
  case SLIME_SEQ_KIND_CURE:
    slime_draw_px_scaled(buf, ox, oy, scale, slime_coord_x(7), slime_coord_y(2),
                         palette->icon_sick);
    slime_draw_px_scaled(buf, ox, oy, scale, slime_coord_x(7), slime_coord_y(1),
                         palette->icon_sick);
    slime_draw_px_scaled(buf, ox, oy, scale, slime_coord_x(7), slime_coord_y(3),
                         palette->icon_sick);
    slime_draw_px_scaled(buf, ox, oy, scale, slime_coord_x(6), slime_coord_y(2),
                         palette->icon_sick);
    slime_draw_px_scaled(buf, ox, oy, scale, slime_coord_x(8), slime_coord_y(2),
                         palette->icon_sick);
    break;
  case SLIME_SEQ_KIND_WALK:
    if (view->walk_target_x != view->walk_x && (phase & 1) == 0) {
      int ground_y = SLIME_PIXEL_H - 1;
      slime_draw_px_scaled(buf, ox, oy, scale, slime_coord_x(5), ground_y,
                           palette->fx_dust);
      slime_draw_px_scaled(buf, ox, oy, scale, slime_coord_x(10), ground_y - 1,
                           palette->fx_dust);
    }
    break;
  default:
    break;
  }
}

static void slime_draw_icon_pattern(lv_color32_t *buf, int x0, int y0,
                                    const char icon[SLIME_ICON_H][SLIME_ICON_W + 1],
                                    lv_color32_t color) {
  if (!buf) {
    return;
  }

  for (int y = 0; y < SLIME_ICON_H; ++y) {
    for (int x = 0; x < SLIME_ICON_W; ++x) {
      if (icon[y][x] == '.') {
        continue;
      }
      slime_set_pixel(buf, x0 + x, y0 + y, color);
    }
  }
}

static void slime_draw_status_icon(const virtual_pet_view_t *view, lv_color32_t *buf,
                                   const slime_palette_t *palette) {
  if (!view || !buf || !palette) {
    return;
  }

  int x = SLIME_CANVAS_W - SLIME_ICON_W - 3;
  int y = 3;

  if (view->health_state == VIRTUAL_PET_HEALTH_CRITICAL) {
    slime_draw_icon_pattern(buf, x, y, g_slime_icon_critical, palette->icon_critical);
  } else if (view->is_sick) {
    slime_draw_icon_pattern(buf, x, y, g_slime_icon_sick, palette->icon_sick);
  } else if (view->is_sleeping) {
    slime_draw_icon_pattern(buf, x, y, g_slime_icon_sleep, palette->icon_sleep);
  }
}

static slime_seq_kind_t pick_sequence_kind(const virtual_pet_view_t *view) {
  if (!view) {
    return SLIME_SEQ_KIND_IDLE;
  }

  if (view->is_sleeping) {
    return SLIME_SEQ_KIND_SLEEP;
  }
  if (view->health_state == VIRTUAL_PET_HEALTH_CRITICAL || view->is_sick) {
    return SLIME_SEQ_KIND_SICK;
  }
  if (view->action_anim_ticks > 0) {
    return action_to_sequence_kind(view->action_anim);
  }
  if (view->walk_target_x != view->walk_x) {
    return SLIME_SEQ_KIND_WALK;
  }
  return SLIME_SEQ_KIND_IDLE;
}

static int get_active_frame_index(const virtual_pet_view_t *view) {
  if (!view) {
    return 0;
  }

  const slime_anim_sequence_t *seq =
      slime_sequence_from_kind((slime_seq_kind_t)view->anim_seq_kind);
  if (!seq || !seq->frames || seq->length == 0) {
    return 0;
  }

  int idx = wrap_mod(view->anim_seq_index, seq->length);
  int frame = seq->frames[idx];
  return clamp_int(frame, 0, SLIME_FRAME_COUNT - 1);
}

static int slime_ground_baseline_y(int stage_idx) {
  static const int k_ground_by_stage[3] = {74, 74, 75};
  int idx = clamp_int(stage_idx, 0, 2);
  return k_ground_by_stage[idx];
}

static void render_slime_canvas(virtual_pet_view_t *view) {
  if (!view || !view->ui.pet_canvas || !view->slime_canvas_buf) {
    return;
  }

  lv_color32_t *buf = (lv_color32_t *)view->slime_canvas_buf;
  slime_palette_t palette;
  slime_palette_get(view, &palette);

  int stage_idx = clamp_int((int)view->growth_stage, 0, 2);
  int scale = slime_stage_scale(stage_idx);
  int sprite_w = SLIME_PIXEL_W * scale;
  int sprite_h = SLIME_PIXEL_H * scale;
  int walk_limit = slime_stage_walk_limit(stage_idx);
  int walk_x = clamp_int(view->walk_x, -walk_limit, walk_limit);
  int ox = (SLIME_CANVAS_W - sprite_w) / 2 + walk_x;
  slime_seq_kind_t seq_kind = slime_safe_seq_kind(view);
  int frame_idx = get_active_frame_index(view);
  int frame_bottom = slime_frame_bottom_row(frame_idx);
  int ground_y = slime_ground_baseline_y(stage_idx);
  int oy = ground_y - (frame_bottom + 1) * scale + 1 + view->bob_offset;
  oy = clamp_int(oy, 1, SLIME_CANVAS_H - sprite_h - 1);

  slime_draw_environment(view, buf, ground_y, &palette);
  slime_draw_shadow(buf, sprite_w, sprite_h, ox, ground_y, &palette);

  for (int y = 0; y < SLIME_PIXEL_H; ++y) {
    for (int x = 0; x < SLIME_PIXEL_W; ++x) {
      lv_color32_t color;
      int sx = view->facing_right ? x : (SLIME_PIXEL_W - 1 - x);
      char px = slime_frame_sample((uint8_t)frame_idx, (uint8_t)sx, (uint8_t)y);
      if (!slime_body_color(px, &palette, &color)) {
        continue;
      }
      color = slime_apply_motion_lighting(view, seq_kind, px, x, y, &palette, color);

      // 先绘制偏移暗影，再绘制主体，像素层次更有游戏味道。
      slime_draw_block(buf, ox + x * scale + 1, oy + y * scale + 1, scale,
                       palette.shadow);
      slime_draw_block(buf, ox + x * scale, oy + y * scale, scale, color);
    }
  }

  slime_draw_face(view, buf, ox, oy, scale, &palette);
  slime_draw_action_fx(view, buf, ox, oy, scale, &palette);
  slime_draw_sparkles(view, buf, &palette);
  slime_draw_status_icon(view, buf, &palette);
  lv_obj_invalidate(view->ui.pet_canvas);
}

static void apply_pet_shape(virtual_pet_view_t *view) {
  if (!view || !view->ui.pet_root || !view->ui.pet_canvas) {
    return;
  }

  lv_obj_set_size(view->ui.pet_root, 196, 104);
  lv_obj_align(view->ui.pet_root, LV_ALIGN_CENTER, 0, 0);
  lv_obj_set_size(view->ui.pet_canvas, SLIME_CANVAS_W, SLIME_CANVAS_H);
  lv_obj_align(view->ui.pet_canvas, LV_ALIGN_CENTER, 0, 4);

  hide_object(view->ui.pet_body, true);
  hide_object(view->ui.pet_head, true);
  hide_object(view->ui.pet_ear_left, true);
  hide_object(view->ui.pet_ear_left_inner, true);
  hide_object(view->ui.pet_ear_right, true);
  hide_object(view->ui.pet_ear_right_inner, true);
  hide_object(view->ui.pet_eye_left, true);
  hide_object(view->ui.pet_eye_right, true);
  hide_object(view->ui.pet_pupil_left, true);
  hide_object(view->ui.pet_pupil_right, true);
  hide_object(view->ui.pet_muzzle, true);
  hide_object(view->ui.pet_nose, true);
  hide_object(view->ui.pet_mouth, true);
  hide_object(view->ui.pet_tail, true);
  hide_object(view->ui.pet_tail_tip, true);
  hide_object(view->ui.pet_leg_left, true);
  hide_object(view->ui.pet_leg_right, true);
  hide_object(view->ui.pet_mark, true);
  hide_object(view->ui.pet_canvas, false);

  render_slime_canvas(view);
}

static void update_hud_display(virtual_pet_view_t *view) {
  vp_ui_update_hud_display(view);
}

static void update_quick_stats_display(virtual_pet_view_t *view) {
  vp_ui_update_quick_stats_display(view);
}

static void update_button_focus(virtual_pet_view_t *view) {
  vp_ui_update_button_focus(view);
}

static void update_stats_display(virtual_pet_view_t *view) {
  vp_notebook_update_stats_display(view);
}

static virtual_pet_emotion_t calculate_emotion(virtual_pet_view_t *view) {
  return vp_state_calculate_emotion(view);
}

static void update_health_state(virtual_pet_view_t *view) {
  vp_state_update_health_state(view);
}

static void apply_decay(virtual_pet_view_t *view) {
  vp_state_apply_decay(view);
}

static void trigger_random_event(virtual_pet_view_t *view) {
  vp_state_trigger_random_event(view);
}

static void update_growth_stage(virtual_pet_view_t *view) {
  if (!view) {
    return;
  }

  virtual_pet_growth_stage_t next_stage = growth_stage_from_age(view->age_days);
  if (next_stage == view->growth_stage) {
    return;
  }

  view->growth_stage = next_stage;
  if (next_stage == VIRTUAL_PET_GROWTH_TEEN) {
    set_last_event(view, "成长了：进入少年阶段");
    set_status_message(view, "成长进化：少年阶段");
  } else if (next_stage == VIRTUAL_PET_GROWTH_ADULT) {
    set_last_event(view, "成长了：进入成年阶段");
    set_status_message(view, "成长进化：成年阶段");
    unlock_achievement(view, VIRTUAL_PET_ACH_ADULT_STAGE, "成年进化");
  }

  apply_pet_shape(view);
}

static void update_achievement_progress(virtual_pet_view_t *view) {
  if (!view) {
    return;
  }

  if (view->level >= 3) {
    unlock_achievement(view, VIRTUAL_PET_ACH_LEVEL_3, "陪伴专家");
  }

  if (view->clean_streak_days >= 3) {
    unlock_achievement(view, VIRTUAL_PET_ACH_CLEAN_STREAK, "清洁达人");
  }

  if (view->healed_count >= 2) {
    unlock_achievement(view, VIRTUAL_PET_ACH_HEALER, "护理能手");
  }

  if (view->game_won) {
    unlock_achievement(view, VIRTUAL_PET_ACH_SURVIVE_30, "30天毕业");
  }
}

static void refresh_ui_state(virtual_pet_view_t *view) {
  if (!view) {
    return;
  }

  clamp_all_stats(view);
  update_health_state(view);
  view->emotion = calculate_emotion(view);

  virtual_pet_view_update_display(view);
  virtual_pet_view_update_pet_emotion(view);

  update_hud_display(view);
  update_quick_stats_display(view);
  update_button_focus(view);

  if (view->show_status_page) {
    update_stats_display(view);
  }

  hide_object(view->ui.buttons_panel, view->game_over);

  if (view->game_over) {
    if (view->game_timer) {
      lv_timer_pause(view->game_timer);
    }
    if (view->anim_timer) {
      lv_timer_pause(view->anim_timer);
    }

    if (view->game_won) {
      set_last_event(view, "你成功陪伴宠物完成 30 天成长挑战");
      set_status_message(view, "挑战完成：按任意键重新开始");
    } else {
      set_status_message(view, "宠物离开了...按任意键重新开始");
    }
  }
}

virtual_pet_view_t *virtual_pet_view_create(lv_obj_t *root) {
  style_utils_set_root_style(root);

  virtual_pet_view_t *view =
      (virtual_pet_view_t *)calloc(1, sizeof(virtual_pet_view_t));
  LV_ASSERT_MALLOC(view);
  if (!view) {
    return NULL;
  }

  view->rng_state = (uint32_t)(lv_tick_get() ^ (uintptr_t)view);
  if (view->rng_state == 0) {
    view->rng_state = 0x91827364u;
  }
  view->scene_override = SLIME_SCENE_OVERRIDE_AUTO;
  view->notebook_cursor = NOTEBOOK_ITEM_OVERVIEW;

  lv_obj_t *cont = lv_obj_create(root);
  style_utils_set_main_cont_style(cont);
  lv_obj_set_style_bg_color(cont, lv_color_hex(0x0A1422), 0);
  lv_obj_set_style_bg_grad_color(cont, lv_color_hex(0x10263F), 0);
  lv_obj_set_style_bg_grad_dir(cont, LV_GRAD_DIR_VER, 0);
  view->ui.cont = cont;

  lv_obj_t *hud_panel = lv_obj_create(cont);
  lv_obj_set_size(hud_panel, LV_HOR_RES - 8, 24);
  lv_obj_align(hud_panel, LV_ALIGN_TOP_MID, 0, 2);
  lv_obj_set_style_radius(hud_panel, 10, 0);
  lv_obj_set_style_bg_color(hud_panel, lv_color_hex(0x15283E), 0);
  lv_obj_set_style_bg_opa(hud_panel, LV_OPA_80, 0);
  lv_obj_set_style_border_color(hud_panel, lv_color_hex(0x345778), 0);
  lv_obj_set_style_border_width(hud_panel, 1, 0);
  lv_obj_set_style_pad_all(hud_panel, 0, 0);
  lv_obj_clear_flag(hud_panel, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.hud_panel = hud_panel;

  lv_obj_t *hud_left = lv_label_create(hud_panel);
  lv_label_set_long_mode(hud_left, LV_LABEL_LONG_SCROLL_CIRCULAR);
  lv_obj_set_style_text_font(hud_left, system_get_text_font(), 0);
  lv_obj_set_style_text_color(hud_left, lv_color_hex(0xD7EEFF), 0);
  lv_obj_align(hud_left, LV_ALIGN_LEFT_MID, 6, 0);
  view->ui.hud_left_label = hud_left;

  lv_obj_t *hud_center = lv_label_create(hud_panel);
  lv_label_set_long_mode(hud_center, LV_LABEL_LONG_SCROLL_CIRCULAR);
  lv_obj_set_style_text_font(hud_center, system_get_text_font(), 0);
  lv_obj_set_style_text_color(hud_center, lv_color_hex(0xB7FCD5), 0);
  lv_obj_center(hud_center);
  view->ui.hud_center_label = hud_center;

  lv_obj_t *hud_right = lv_label_create(hud_panel);
  lv_label_set_long_mode(hud_right, LV_LABEL_LONG_SCROLL_CIRCULAR);
  lv_obj_set_style_text_font(hud_right, system_get_icon_font(), 0);
  lv_obj_set_style_text_color(hud_right, lv_color_hex(0xFFE291), 0);
  lv_obj_align(hud_right, LV_ALIGN_RIGHT_MID, -6, 0);
  view->ui.hud_right_label = hud_right;

  lv_obj_t *scene_cont = lv_obj_create(cont);
  lv_obj_set_size(scene_cont, LV_HOR_RES - 8, 104);
  lv_obj_align(scene_cont, LV_ALIGN_TOP_MID, 0, 28);
  lv_obj_set_style_radius(scene_cont, 12, 0);
  lv_obj_set_style_bg_color(scene_cont, lv_color_hex(0x3C9AD6), 0);
  lv_obj_set_style_bg_grad_color(scene_cont, lv_color_hex(0x94DAFF), 0);
  lv_obj_set_style_bg_grad_dir(scene_cont, LV_GRAD_DIR_VER, 0);
  lv_obj_set_style_border_width(scene_cont, 1, 0);
  lv_obj_set_style_border_color(scene_cont, lv_color_hex(0x6EB7E6), 0);
  lv_obj_set_style_pad_all(scene_cont, 0, 0);
  lv_obj_clear_flag(scene_cont, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.scene_cont = scene_cont;

  lv_obj_t *pet_root = lv_obj_create(scene_cont);
  lv_obj_set_size(pet_root, 180, 100);
  lv_obj_center(pet_root);
  lv_obj_set_style_bg_opa(pet_root, LV_OPA_0, 0);
  lv_obj_set_style_border_width(pet_root, 0, 0);
  lv_obj_set_style_pad_all(pet_root, 0, 0);
  lv_obj_clear_flag(pet_root, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(pet_root, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
  view->ui.pet_root = pet_root;

  lv_obj_t *pet_body = lv_obj_create(pet_root);
  lv_obj_set_style_border_width(pet_body, 2, 0);
  lv_obj_set_style_border_color(pet_body, lv_color_hex(0xC5895D), 0);
  lv_obj_set_style_bg_opa(pet_body, LV_OPA_COVER, 0);
  lv_obj_clear_flag(pet_body, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(pet_body, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
  view->ui.pet_body = pet_body;

  lv_obj_t *pet_tail = lv_obj_create(pet_root);
  lv_obj_set_style_radius(pet_tail, 12, 0);
  lv_obj_set_style_border_width(pet_tail, 2, 0);
  lv_obj_set_style_border_color(pet_tail, lv_color_hex(0xC5895D), 0);
  lv_obj_set_style_bg_opa(pet_tail, LV_OPA_COVER, 0);
  lv_obj_clear_flag(pet_tail, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(pet_tail, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
  view->ui.pet_tail = pet_tail;

  lv_obj_t *pet_tail_tip = lv_obj_create(pet_tail);
  lv_obj_set_style_radius(pet_tail_tip, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_border_width(pet_tail_tip, 0, 0);
  lv_obj_clear_flag(pet_tail_tip, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.pet_tail_tip = pet_tail_tip;

  lv_obj_t *pet_leg_left = lv_obj_create(pet_body);
  lv_obj_set_style_radius(pet_leg_left, 8, 0);
  lv_obj_set_style_border_width(pet_leg_left, 1, 0);
  lv_obj_clear_flag(pet_leg_left, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.pet_leg_left = pet_leg_left;

  lv_obj_t *pet_leg_right = lv_obj_create(pet_body);
  lv_obj_set_style_radius(pet_leg_right, 8, 0);
  lv_obj_set_style_border_width(pet_leg_right, 1, 0);
  lv_obj_clear_flag(pet_leg_right, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.pet_leg_right = pet_leg_right;

  lv_obj_t *pet_head = lv_obj_create(pet_root);
  lv_obj_set_style_border_width(pet_head, 2, 0);
  lv_obj_set_style_border_color(pet_head, lv_color_hex(0xC5895D), 0);
  lv_obj_set_style_bg_opa(pet_head, LV_OPA_COVER, 0);
  lv_obj_clear_flag(pet_head, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(pet_head, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
  view->ui.pet_head = pet_head;

  lv_obj_t *pet_ear_left = lv_obj_create(pet_head);
  lv_obj_set_style_border_width(pet_ear_left, 2, 0);
  lv_obj_set_style_border_color(pet_ear_left, lv_color_hex(0xC5895D), 0);
  lv_obj_clear_flag(pet_ear_left, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.pet_ear_left = pet_ear_left;

  lv_obj_t *pet_ear_left_inner = lv_obj_create(pet_ear_left);
  lv_obj_set_style_border_width(pet_ear_left_inner, 0, 0);
  lv_obj_set_style_radius(pet_ear_left_inner, 6, 0);
  lv_obj_clear_flag(pet_ear_left_inner, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.pet_ear_left_inner = pet_ear_left_inner;

  lv_obj_t *pet_ear_right = lv_obj_create(pet_head);
  lv_obj_set_style_border_width(pet_ear_right, 2, 0);
  lv_obj_set_style_border_color(pet_ear_right, lv_color_hex(0xC5895D), 0);
  lv_obj_clear_flag(pet_ear_right, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.pet_ear_right = pet_ear_right;

  lv_obj_t *pet_ear_right_inner = lv_obj_create(pet_ear_right);
  lv_obj_set_style_border_width(pet_ear_right_inner, 0, 0);
  lv_obj_set_style_radius(pet_ear_right_inner, 6, 0);
  lv_obj_clear_flag(pet_ear_right_inner, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.pet_ear_right_inner = pet_ear_right_inner;

  lv_obj_t *pet_eye_left = lv_obj_create(pet_head);
  lv_obj_set_style_radius(pet_eye_left, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(pet_eye_left, lv_color_hex(0xFFFFFF), 0);
  lv_obj_set_style_border_width(pet_eye_left, 1, 0);
  lv_obj_set_style_border_color(pet_eye_left, lv_color_hex(0xC2A390), 0);
  lv_obj_clear_flag(pet_eye_left, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.pet_eye_left = pet_eye_left;

  lv_obj_t *pet_pupil_left = lv_obj_create(pet_eye_left);
  lv_obj_set_style_radius(pet_pupil_left, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(pet_pupil_left, lv_color_hex(0x2B2B2B), 0);
  lv_obj_set_style_border_width(pet_pupil_left, 0, 0);
  lv_obj_clear_flag(pet_pupil_left, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.pet_pupil_left = pet_pupil_left;

  lv_obj_t *pet_eye_right = lv_obj_create(pet_head);
  lv_obj_set_style_radius(pet_eye_right, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(pet_eye_right, lv_color_hex(0xFFFFFF), 0);
  lv_obj_set_style_border_width(pet_eye_right, 1, 0);
  lv_obj_set_style_border_color(pet_eye_right, lv_color_hex(0xC2A390), 0);
  lv_obj_clear_flag(pet_eye_right, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.pet_eye_right = pet_eye_right;

  lv_obj_t *pet_pupil_right = lv_obj_create(pet_eye_right);
  lv_obj_set_style_radius(pet_pupil_right, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(pet_pupil_right, lv_color_hex(0x2B2B2B), 0);
  lv_obj_set_style_border_width(pet_pupil_right, 0, 0);
  lv_obj_clear_flag(pet_pupil_right, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.pet_pupil_right = pet_pupil_right;

  lv_obj_t *pet_muzzle = lv_obj_create(pet_head);
  lv_obj_set_style_radius(pet_muzzle, 10, 0);
  lv_obj_set_style_border_width(pet_muzzle, 1, 0);
  lv_obj_set_style_border_color(pet_muzzle, lv_color_hex(0xD7B8A1), 0);
  lv_obj_clear_flag(pet_muzzle, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.pet_muzzle = pet_muzzle;

  lv_obj_t *pet_nose = lv_obj_create(pet_head);
  lv_obj_set_style_radius(pet_nose, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_border_width(pet_nose, 0, 0);
  lv_obj_clear_flag(pet_nose, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.pet_nose = pet_nose;

  lv_obj_t *pet_mouth = lv_obj_create(pet_head);
  lv_obj_set_style_bg_opa(pet_mouth, LV_OPA_0, 0);
  lv_obj_set_style_border_width(pet_mouth, 2, 0);
  lv_obj_set_style_border_side(pet_mouth, LV_BORDER_SIDE_BOTTOM, 0);
  lv_obj_set_style_radius(pet_mouth, 8, 0);
  lv_obj_clear_flag(pet_mouth, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.pet_mouth = pet_mouth;

  lv_obj_t *pet_mark = lv_obj_create(pet_head);
  lv_obj_set_style_radius(pet_mark, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_border_width(pet_mark, 0, 0);
  lv_obj_set_style_bg_opa(pet_mark, LV_OPA_60, 0);
  lv_obj_clear_flag(pet_mark, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.pet_mark = pet_mark;

  lv_obj_t *pet_canvas = lv_canvas_create(pet_root);
  lv_obj_set_size(pet_canvas, SLIME_CANVAS_W, SLIME_CANVAS_H);
  lv_obj_align(pet_canvas, LV_ALIGN_CENTER, 0, 4);
  lv_obj_set_style_bg_opa(pet_canvas, LV_OPA_0, 0);
  lv_obj_set_style_border_width(pet_canvas, 0, 0);
  lv_obj_set_style_pad_all(pet_canvas, 0, 0);
  lv_obj_clear_flag(pet_canvas, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.pet_canvas = pet_canvas;

  size_t slime_buf_size = SLIME_CANVAS_W * SLIME_CANVAS_H * sizeof(lv_color32_t);
  view->slime_canvas_buf = (uint8_t *)malloc(slime_buf_size);
  if (view->slime_canvas_buf) {
    memset(view->slime_canvas_buf, 0, slime_buf_size);
    lv_canvas_set_buffer(view->ui.pet_canvas, view->slime_canvas_buf, SLIME_CANVAS_W,
                         SLIME_CANVAS_H, LV_COLOR_FORMAT_ARGB8888);
  }

  lv_obj_t *status_label = lv_label_create(cont);
  lv_obj_set_width(status_label, LV_HOR_RES - 8);
  lv_obj_set_height(status_label, 30);
  lv_obj_align(status_label, LV_ALIGN_BOTTOM_MID, 0, -76);
  lv_obj_set_style_text_font(status_label, system_get_text_font(), 0);
  lv_obj_set_style_text_color(status_label, lv_color_hex(0xEAF5FF), 0);
  lv_obj_set_style_text_align(status_label, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_long_mode(status_label, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_bg_color(status_label, lv_color_hex(0x132941), 0);
  lv_obj_set_style_bg_opa(status_label, LV_OPA_80, 0);
  lv_obj_set_style_radius(status_label, 8, 0);
  lv_obj_set_style_pad_hor(status_label, 8, 0);
  lv_obj_set_style_pad_ver(status_label, 4, 0);
  view->ui.status_label = status_label;

  lv_obj_t *quick_panel = lv_obj_create(cont);
  lv_obj_set_size(quick_panel, LV_HOR_RES - 8, 25);
  lv_obj_align(quick_panel, LV_ALIGN_BOTTOM_MID, 0, -48);
  lv_obj_set_style_bg_opa(quick_panel, LV_OPA_0, 0);
  lv_obj_set_style_border_width(quick_panel, 0, 0);
  lv_obj_set_style_pad_all(quick_panel, 0, 0);
  lv_obj_set_style_pad_column(quick_panel, 3, 0);
  lv_obj_set_flex_flow(quick_panel, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(quick_panel, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER);
  lv_obj_clear_flag(quick_panel, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.quick_stats_panel = quick_panel;

  for (int i = 0; i < VIRTUAL_PET_STAT_COUNT; ++i) {
    lv_obj_t *stat_label = lv_label_create(quick_panel);
    lv_obj_set_width(stat_label, 52);
    lv_obj_set_style_text_font(stat_label, system_get_text_font(), 0);
    lv_obj_set_style_text_align(stat_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_radius(stat_label, 7, 0);
    lv_obj_set_style_pad_hor(stat_label, 4, 0);
    lv_obj_set_style_pad_ver(stat_label, 1, 0);
    lv_obj_set_style_bg_opa(stat_label, LV_OPA_80, 0);
    view->ui.quick_stat_labels[i] = stat_label;
  }

  lv_obj_t *buttons_panel = lv_obj_create(cont);
  lv_obj_set_size(buttons_panel, LV_HOR_RES, 44);
  lv_obj_align(buttons_panel, LV_ALIGN_BOTTOM_MID, 0, 0);
  lv_obj_set_style_bg_color(buttons_panel, lv_color_hex(0x0C1E32), 0);
  lv_obj_set_style_bg_grad_color(buttons_panel, lv_color_hex(0x142B45), 0);
  lv_obj_set_style_bg_grad_dir(buttons_panel, LV_GRAD_DIR_VER, 0);
  lv_obj_set_style_border_width(buttons_panel, 0, 0);
  lv_obj_set_style_pad_left(buttons_panel, 6, 0);
  lv_obj_set_style_pad_right(buttons_panel, 6, 0);
  lv_obj_set_style_pad_top(buttons_panel, 6, 0);
  lv_obj_set_style_pad_bottom(buttons_panel, 6, 0);
  lv_obj_set_style_pad_column(buttons_panel, 6, 0);
  lv_obj_set_flex_flow(buttons_panel, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(buttons_panel, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER);
  lv_obj_clear_flag(buttons_panel, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.buttons_panel = buttons_panel;

  for (int i = 0; i < VIRTUAL_PET_ACTION_COUNT; ++i) {
    lv_obj_t *btn = lv_button_create(buttons_panel);
    lv_obj_set_size(btn, 38, 32);
    lv_obj_set_style_radius(btn, 10, 0);
    lv_obj_set_style_border_width(btn, 1, 0);

    lv_obj_t *btn_label = lv_label_create(btn);
    lv_label_set_text(btn_label, get_action_icon((virtual_pet_action_t)i));
    lv_obj_set_style_text_font(btn_label, system_get_icon_font(), 0);
    lv_obj_center(btn_label);

    view->ui.action_buttons[i] = btn;
    view->ui.button_labels[i] = btn_label;
  }

  lv_obj_t *stats_page = lv_obj_create(cont);
  lv_obj_set_size(stats_page, LV_HOR_RES, LV_VER_RES);
  lv_obj_align(stats_page, LV_ALIGN_CENTER, 0, 0);
  lv_obj_set_style_bg_color(stats_page, lv_color_hex(0x050C16), 0);
  lv_obj_set_style_bg_opa(stats_page, LV_OPA_90, 0);
  lv_obj_set_style_border_width(stats_page, 0, 0);
  lv_obj_set_style_pad_all(stats_page, 0, 0);
  lv_obj_clear_flag(stats_page, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.stats_page = stats_page;

  lv_obj_t *stats_panel = lv_obj_create(stats_page);
  lv_obj_set_size(stats_panel, LV_HOR_RES - 10, LV_VER_RES - 10);
  lv_obj_center(stats_panel);
  lv_obj_set_style_radius(stats_panel, 12, 0);
  lv_obj_set_style_bg_color(stats_panel, lv_color_hex(0x102337), 0);
  lv_obj_set_style_border_width(stats_panel, 1, 0);
  lv_obj_set_style_border_color(stats_panel, lv_color_hex(0x315476), 0);
  lv_obj_set_style_pad_all(stats_panel, 10, 0);
  lv_obj_set_style_pad_row(stats_panel, 7, 0);
  lv_obj_set_flex_flow(stats_panel, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(stats_panel, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START,
                        LV_FLEX_ALIGN_START);
  lv_obj_set_scroll_dir(stats_panel, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(stats_panel, LV_SCROLLBAR_MODE_AUTO);
  view->ui.stats_panel = stats_panel;

  lv_obj_t *title = lv_label_create(stats_panel);
  lv_obj_set_style_text_font(title, system_get_text_font(), 0);
  lv_obj_set_style_text_color(title, lv_color_hex(0xE6F5FF), 0);
  lv_label_set_text(title, "成长手账 / 属性 / 成就");

  lv_obj_t *stats_nav = lv_label_create(stats_panel);
  lv_obj_set_width(stats_nav, LV_PCT(100));
  lv_obj_set_style_text_font(stats_nav, system_get_text_font(), 0);
  lv_obj_set_style_text_color(stats_nav, lv_color_hex(0xE0F0FF), 0);
  lv_obj_set_style_bg_color(stats_nav, lv_color_hex(0x153450), 0);
  lv_obj_set_style_bg_grad_color(stats_nav, lv_color_hex(0x1E4C73), 0);
  lv_obj_set_style_bg_grad_dir(stats_nav, LV_GRAD_DIR_VER, 0);
  lv_obj_set_style_bg_opa(stats_nav, LV_OPA_70, 0);
  lv_obj_set_style_radius(stats_nav, 8, 0);
  lv_obj_set_style_border_width(stats_nav, 1, 0);
  lv_obj_set_style_border_color(stats_nav, lv_color_hex(0x7FB4DE), 0);
  lv_obj_set_style_pad_hor(stats_nav, 6, 0);
  lv_obj_set_style_pad_ver(stats_nav, 5, 0);
  lv_label_set_long_mode(stats_nav, LV_LABEL_LONG_WRAP);
  view->ui.stats_nav_label = stats_nav;

  for (int i = 0; i < VIRTUAL_PET_STAT_COUNT; ++i) {
    lv_obj_t *row = lv_obj_create(stats_panel);
    lv_obj_set_size(row, LV_PCT(100), 28);
    lv_obj_set_style_radius(row, 8, 0);
    lv_obj_set_style_bg_color(row, lv_color_hex(0x1B334B), 0);
    lv_obj_set_style_bg_opa(row, LV_OPA_80, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *name = lv_label_create(row);
    lv_obj_set_style_text_font(name, system_get_text_font(), 0);
    lv_obj_set_style_text_color(name, lv_color_hex(0xCBE5FA), 0);
    lv_obj_align(name, LV_ALIGN_LEFT_MID, 6, 0);
    view->ui.stats_name_labels[i] = name;

    lv_obj_t *bar = lv_bar_create(row);
    lv_obj_set_size(bar, 120, 8);
    lv_obj_align(bar, LV_ALIGN_LEFT_MID, 70, 0);
    lv_bar_set_range(bar, VIRTUAL_PET_MIN_VALUE, VIRTUAL_PET_MAX_VALUE);
    lv_bar_set_value(bar, 0, LV_ANIM_OFF);
    lv_obj_set_style_radius(bar, 4, 0);
    view->ui.stats_bars[i] = bar;

    lv_obj_t *value = lv_label_create(row);
    lv_obj_set_style_text_font(value, system_get_text_font(), 0);
    lv_obj_set_style_text_color(value, lv_color_hex(0xFFFFFF), 0);
    lv_obj_align(value, LV_ALIGN_RIGHT_MID, -8, 0);
    view->ui.stats_value_labels[i] = value;
  }

  lv_obj_t *meta_label = lv_label_create(stats_panel);
  lv_obj_set_width(meta_label, LV_PCT(100));
  lv_obj_set_style_text_font(meta_label, system_get_text_font(), 0);
  lv_obj_set_style_text_color(meta_label, lv_color_hex(0xBFD8EC), 0);
  lv_label_set_long_mode(meta_label, LV_LABEL_LONG_WRAP);
  view->ui.meta_label = meta_label;

  lv_obj_t *health_label = lv_label_create(stats_panel);
  lv_obj_set_style_text_font(health_label, system_get_text_font(), 0);
  lv_obj_set_style_text_color(health_label, lv_color_hex(0xFFB2B2), 0);
  view->ui.health_state_label = health_label;

  lv_obj_t *event_label = lv_label_create(stats_panel);
  lv_obj_set_width(event_label, LV_PCT(100));
  lv_obj_set_style_text_font(event_label, system_get_text_font(), 0);
  lv_obj_set_style_text_color(event_label, lv_color_hex(0xE1F0FF), 0);
  lv_obj_set_style_bg_color(event_label, lv_color_hex(0x1A334D), 0);
  lv_obj_set_style_bg_opa(event_label, LV_OPA_80, 0);
  lv_obj_set_style_radius(event_label, 8, 0);
  lv_obj_set_style_pad_hor(event_label, 6, 0);
  lv_obj_set_style_pad_ver(event_label, 5, 0);
  lv_label_set_long_mode(event_label, LV_LABEL_LONG_WRAP);
  view->ui.event_label = event_label;

  lv_obj_t *ach_title = lv_label_create(stats_panel);
  lv_obj_set_style_text_font(ach_title, system_get_text_font(), 0);
  lv_obj_set_style_text_color(ach_title, lv_color_hex(0xC9F5D7), 0);
  lv_label_set_text(ach_title, "成就墙");

  for (int i = 0; i < VIRTUAL_PET_ACHIEVEMENT_COUNT; ++i) {
    lv_obj_t *ach_label = lv_label_create(stats_panel);
    lv_obj_set_style_text_font(ach_label, system_get_text_font(), 0);
    lv_obj_set_style_text_color(ach_label, lv_color_hex(0x9EAFC0), 0);
    view->ui.achievement_labels[i] = ach_label;
  }

  lv_obj_t *tip_label = lv_label_create(stats_panel);
  lv_obj_set_width(tip_label, LV_PCT(100));
  lv_obj_set_style_text_font(tip_label, system_get_text_font(), 0);
  lv_obj_set_style_text_color(tip_label, lv_color_hex(0x9AB6CD), 0);
  lv_obj_set_style_text_align(tip_label, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_bg_color(tip_label, lv_color_hex(0x0F2338), 0);
  lv_obj_set_style_bg_opa(tip_label, LV_OPA_70, 0);
  lv_obj_set_style_radius(tip_label, 8, 0);
  lv_obj_set_style_pad_hor(tip_label, 6, 0);
  lv_obj_set_style_pad_ver(tip_label, 4, 0);
  lv_label_set_long_mode(tip_label, LV_LABEL_LONG_WRAP);
  view->ui.stats_tip_label = tip_label;

  view->game_timer =
      lv_timer_create(virtual_pet_timer_cb, VIRTUAL_PET_TIMER_PERIOD, view);
  view->anim_timer = lv_timer_create(virtual_pet_anim_timer_cb,
                                     VIRTUAL_PET_ANIM_TIMER_PERIOD, view);

  if (view->game_timer) {
    lv_timer_pause(view->game_timer);
  }
  if (view->anim_timer) {
    lv_timer_pause(view->anim_timer);
  }

  hide_object(view->ui.stats_page, true);
  update_button_focus(view);
  view->facing_right = true;
  view->anim_seq_kind = SLIME_SEQ_KIND_IDLE;
  set_last_event(view, "欢迎来到宠物之家");
  render_slime_canvas(view);

  return view;
}

void virtual_pet_view_delete(virtual_pet_view_t *self) {
  if (!self) {
    return;
  }

  if (self->game_timer) {
    lv_timer_delete(self->game_timer);
  }
  if (self->anim_timer) {
    lv_timer_delete(self->anim_timer);
  }
  if (self->slime_canvas_buf) {
    free(self->slime_canvas_buf);
    self->slime_canvas_buf = NULL;
  }
  free(self);
}

void virtual_pet_view_start_game(virtual_pet_view_t *self) {
  if (!self) {
    return;
  }

  self->stats.hunger = 32;
  self->stats.happiness = 72;
  self->stats.fatigue = 22;
  self->stats.health = 92;
  self->stats.cleanliness = 78;

  self->species = rng_percent(self, 50) ? VIRTUAL_PET_SPECIES_CAT
                                        : VIRTUAL_PET_SPECIES_DOG;
  self->growth_stage = VIRTUAL_PET_GROWTH_BABY;

  self->coins = 36;
  self->food_stock = 3;
  self->soap_stock = 2;
  self->medicine_stock = 1;
  self->level = 1;
  self->experience = 0;
  self->care_streak = 0;
  self->healed_count = 0;
  self->clean_streak_days = 0;

  self->timer_seconds = 0;
  self->anim_tick = 0;
  self->blink_ticks = 0;
  self->bob_offset = 0;
  self->anim_frame_tick = 0;
  self->anim_seq_index = 0;
  self->anim_seq_kind = SLIME_SEQ_KIND_IDLE;
  self->action_anim_ticks = 0;
  self->action_anim = VIRTUAL_PET_ACTION_FEED;
  self->walk_x = 0;
  self->walk_target_x = 0;
  self->walk_pause_ticks = 20;
  self->walk_dir = 1;
  self->facing_right = true;

  self->current_day = 1;
  self->age_days = 0;
  self->is_sleeping = false;
  self->is_sick = false;
  self->game_over = false;
  self->game_won = false;
  self->show_status_page = false;
  self->selected_action = VIRTUAL_PET_ACTION_FEED;
  self->notebook_cursor = NOTEBOOK_ITEM_OVERVIEW;
  self->scene_override = SLIME_SCENE_OVERRIDE_AUTO;

  for (int i = 0; i < VIRTUAL_PET_ACHIEVEMENT_COUNT; ++i) {
    self->achievements[i] = false;
  }

  hide_object(self->ui.stats_page, true);
  hide_object(self->ui.buttons_panel, false);

  apply_pet_shape(self);
  set_last_event(self, "%s加入了你的家园", get_species_name(self->species));
  set_status_message(self, "已领养%s，开始30天成长挑战", get_species_name(self->species));

  refresh_ui_state(self);

  if (self->game_timer) {
    lv_timer_resume(self->game_timer);
  }
  if (self->anim_timer) {
    lv_timer_resume(self->anim_timer);
  }
}

void virtual_pet_view_pause_game(virtual_pet_view_t *self) {
  if (!self) {
    return;
  }

  if (self->game_timer) {
    lv_timer_pause(self->game_timer);
  }
  if (self->anim_timer) {
    lv_timer_pause(self->anim_timer);
  }
}

void virtual_pet_view_resume_game(virtual_pet_view_t *self) {
  if (!self || self->game_over || self->show_status_page) {
    return;
  }

  if (self->game_timer) {
    lv_timer_resume(self->game_timer);
  }
  if (self->anim_timer) {
    lv_timer_resume(self->anim_timer);
  }
}

static void virtual_pet_view_status_nav(virtual_pet_view_t *self, int dir) {
  vp_notebook_status_nav(self, dir);
}

static void virtual_pet_view_status_take(virtual_pet_view_t *self) {
  vp_notebook_status_take(self);
}

void virtual_pet_view_execute_action(virtual_pet_view_t *self,
                                     virtual_pet_action_t action) {
  if (!self || self->game_over) {
    return;
  }
  if (self->show_status_page) {
    virtual_pet_view_status_take(self);
    return;
  }

  bool leveled_up = false;
  bool play_action_anim = false;

  switch (action) {
  case VIRTUAL_PET_ACTION_FEED:
    if (self->is_sleeping) {
      set_status_message(self, "宠物在睡觉，先叫醒再喂食");
      return;
    }

    if (!auto_restock(self, &self->food_stock, VIRTUAL_PET_PRICE_FOOD, 2, "口粮")) {
      return;
    }

    self->food_stock--;
    self->stats.hunger -= VIRTUAL_PET_FEED_VALUE;
    self->stats.happiness += 5;
    self->stats.health += 2;
    self->care_streak++;
    leveled_up = gain_experience(self, 11);
    play_action_anim = true;
    set_last_event(self, "喂食成功，宠物心情不错");
    set_status_message(self, "%s：%s", k_action_names[action], k_action_hints[action]);
    unlock_achievement(self, VIRTUAL_PET_ACH_FEED_ONCE, "第一口饭");
    break;

  case VIRTUAL_PET_ACTION_PLAY: {
    if (self->is_sleeping) {
      set_status_message(self, "宠物在睡觉，无法玩耍");
      return;
    }
    if (self->stats.fatigue > 92) {
      set_status_message(self, "宠物太累了，建议先睡觉");
      return;
    }

    int coin_reward = rng_range(self, 2, 7);
    self->stats.happiness += VIRTUAL_PET_PLAY_VALUE;
    self->stats.fatigue += 13;
    self->stats.hunger += 7;
    self->stats.cleanliness -= 5;
    self->coins += coin_reward;
    self->care_streak++;
    leveled_up = gain_experience(self, 10);
    play_action_anim = true;

    set_last_event(self, "玩耍获得 %d 金币", coin_reward);
    set_status_message(self, "%s：赚到 %d 金币", k_action_names[action], coin_reward);
    break;
  }

  case VIRTUAL_PET_ACTION_CLEAN:
    if (self->is_sleeping) {
      set_status_message(self, "宠物在睡觉，无法洗澡");
      return;
    }

    if (!auto_restock(self, &self->soap_stock, VIRTUAL_PET_PRICE_SOAP, 1, "皂液")) {
      return;
    }

    self->soap_stock--;
    self->stats.cleanliness += VIRTUAL_PET_CLEAN_VALUE;
    self->stats.health += 4;
    self->stats.happiness += 4;
    self->care_streak++;
    leveled_up = gain_experience(self, 9);
    play_action_anim = true;

    set_last_event(self, "洗澡完成，清爽度拉满");
    set_status_message(self, "%s：%s", k_action_names[action], k_action_hints[action]);
    break;

  case VIRTUAL_PET_ACTION_SLEEP:
    if (self->is_sleeping) {
      self->is_sleeping = false;
      self->stats.happiness += 2;
      self->walk_pause_ticks = 8;
      self->anim_seq_kind = SLIME_SEQ_KIND_IDLE;
      self->anim_seq_index = 0;
      self->anim_frame_tick = 0;
      set_last_event(self, "宠物醒来了，精神十足");
      set_status_message(self, "睡眠结束，继续互动");
    } else {
      self->is_sleeping = true;
      self->stats.fatigue -= VIRTUAL_PET_SLEEP_VALUE;
      self->stats.health += 4;
      self->care_streak++;
      leveled_up = gain_experience(self, 6);
      self->walk_target_x = self->walk_x;
      self->anim_seq_kind = SLIME_SEQ_KIND_SLEEP;
      self->anim_seq_index = 0;
      self->anim_frame_tick = 0;
      set_last_event(self, "进入睡眠模式");
      set_status_message(self, "%s：%s", k_action_names[action], k_action_hints[action]);
    }
    break;

  case VIRTUAL_PET_ACTION_CURE:
    if (self->is_sleeping) {
      set_status_message(self, "宠物在睡觉，先叫醒再治疗");
      return;
    }

    if (self->is_sick || self->health_state == VIRTUAL_PET_HEALTH_CRITICAL) {
      if (!auto_restock(self, &self->medicine_stock, VIRTUAL_PET_PRICE_MEDICINE, 1,
                        "药品")) {
        return;
      }

      self->medicine_stock--;
      self->is_sick = false;
      self->stats.health += VIRTUAL_PET_CURE_VALUE;
      self->stats.happiness += 6;
      self->healed_count++;
      self->care_streak++;
      leveled_up = gain_experience(self, 14);
      play_action_anim = true;

      set_last_event(self, "治疗成功，健康恢复");
      set_status_message(self, "治疗完成，药品剩余 %d", self->medicine_stock);
    } else {
      const int checkup_cost = 6;
      if (self->coins < checkup_cost) {
        set_status_message(self, "体检需要 %d 金币", checkup_cost);
        return;
      }

      self->coins -= checkup_cost;
      self->stats.health += 8;
      leveled_up = gain_experience(self, 5);
      play_action_anim = true;
      set_last_event(self, "常规体检完成");
      set_status_message(self, "体检完成，健康小幅提升");
    }
    break;

  case VIRTUAL_PET_ACTION_STATUS:
    virtual_pet_view_toggle_status_page(self);
    return;

  default:
    return;
  }

  if (play_action_anim) {
    start_action_animation(self, action);
  }
  if (self->is_sleeping) {
    self->action_anim_ticks = 0;
  }

  clamp_all_stats(self);

  if (leveled_up) {
    set_last_event(self, "升级成功，当前 Lv.%d", self->level);
    set_status_message(self, "升级了：现在是 Lv.%d", self->level);
  }

  update_achievement_progress(self);
  refresh_ui_state(self);
}

void virtual_pet_view_next_action(virtual_pet_view_t *self, int dir) {
  if (!self || self->game_over) {
    return;
  }
  if (self->show_status_page) {
    virtual_pet_view_status_nav(self, dir);
    return;
  }

  int next = self->selected_action + dir;
  if (next < 0) {
    next = VIRTUAL_PET_ACTION_COUNT - 1;
  }
  if (next >= VIRTUAL_PET_ACTION_COUNT) {
    next = 0;
  }

  self->selected_action = (virtual_pet_action_t)next;
  update_button_focus(self);

  set_status_message(self, "%s：%s", k_action_names[self->selected_action],
                     k_action_hints[self->selected_action]);
}

void virtual_pet_view_toggle_status_page(virtual_pet_view_t *self) {
  if (!self || self->game_over) {
    return;
  }

  self->show_status_page = !self->show_status_page;

  if (self->show_status_page) {
    self->notebook_cursor = clamp_int(self->notebook_cursor, 0, NOTEBOOK_ITEM_COUNT - 1);
    hide_object(self->ui.stats_page, false);
    if (self->ui.stats_panel) {
      lv_obj_scroll_to_y(self->ui.stats_panel, 0, LV_ANIM_OFF);
    }
    update_stats_display(self);
    virtual_pet_view_pause_game(self);
    set_status_message(self, "手账已打开：UP/DOWN 选择，TAKE 执行，ON/OFF 返回");
  } else {
    hide_object(self->ui.stats_page, true);
    virtual_pet_view_resume_game(self);
  }
}

void virtual_pet_view_update_display(virtual_pet_view_t *self) {
  if (!self || !self->ui.scene_cont || !self->ui.pet_canvas) {
    return;
  }

  slime_palette_t palette;
  slime_palette_get(self, &palette);
  lv_color_t scene_top = lv_color_make(palette.sky_a.red, palette.sky_a.green,
                                       palette.sky_a.blue);
  lv_color_t scene_bottom = lv_color_make(palette.sky_b.red, palette.sky_b.green,
                                          palette.sky_b.blue);

  lv_obj_set_style_bg_color(self->ui.scene_cont, scene_top, 0);
  lv_obj_set_style_bg_grad_color(self->ui.scene_cont, scene_bottom, 0);
  lv_obj_set_style_bg_grad_dir(self->ui.scene_cont, LV_GRAD_DIR_VER, 0);
  render_slime_canvas(self);
}

void virtual_pet_view_update_pet_emotion(virtual_pet_view_t *self) {
  if (!self || !self->ui.pet_canvas) {
    return;
  }
  render_slime_canvas(self);
}

static void virtual_pet_timer_cb(lv_timer_t *timer) {
  virtual_pet_view_t *view = (virtual_pet_view_t *)lv_timer_get_user_data(timer);
  if (!view || view->game_over || view->show_status_page) {
    return;
  }

  view->timer_seconds++;

  if (view->timer_seconds >= VIRTUAL_PET_DECAY_PERIOD) {
    view->timer_seconds = 0;
    view->age_days++;

    if (view->current_day < VIRTUAL_PET_DURATION_DAYS) {
      view->current_day++;
    }

    apply_decay(view);
    trigger_random_event(view);
    update_growth_stage(view);
    gain_experience(view, 2);

    if (view->current_day >= VIRTUAL_PET_DURATION_DAYS && view->stats.health > 0) {
      view->game_over = true;
      view->game_won = true;
    }
  }

  update_achievement_progress(view);
  refresh_ui_state(view);
}

static void slime_update_walk_intent(virtual_pet_view_t *view) {
  vp_render_update_walk_intent(view);
}

static void slime_update_walk_motion(virtual_pet_view_t *view,
                                     const slime_anim_sequence_t *seq) {
  vp_render_update_walk_motion(view, seq);
}

static int slime_bob_offset(const virtual_pet_view_t *view, int bob_mode) {
  return vp_render_bob_offset(view, bob_mode);
}

static void virtual_pet_anim_timer_cb(lv_timer_t *timer) {
  virtual_pet_view_t *view = (virtual_pet_view_t *)lv_timer_get_user_data(timer);
  if (!view || view->game_over || view->show_status_page) {
    return;
  }

  if (view->action_anim_ticks > 0) {
    view->action_anim_ticks--;
  }

  slime_update_walk_intent(view);

  slime_seq_kind_t seq_kind = pick_sequence_kind(view);
  if (seq_kind != (slime_seq_kind_t)view->anim_seq_kind) {
    view->anim_seq_kind = seq_kind;
    view->anim_seq_index = 0;
    view->anim_frame_tick = 0;
  }

  const slime_anim_sequence_t *seq =
      slime_sequence_from_kind((slime_seq_kind_t)view->anim_seq_kind);
  if (!seq || !seq->frames || seq->length == 0) {
    seq = &g_slime_seq_idle;
  }

  int frame_period = seq->frame_period > 0 ? seq->frame_period : 1;
  view->anim_frame_tick++;
  if (view->anim_frame_tick >= frame_period) {
    view->anim_frame_tick = 0;
    view->anim_seq_index = wrap_mod(view->anim_seq_index + 1, seq->length);
  }

  slime_update_walk_motion(view, seq);
  view->bob_offset = slime_bob_offset(view, seq->bob_mode);

  if (view->blink_ticks > 0) {
    view->blink_ticks--;
  } else if (!view->is_sleeping && view->anim_tick % 18 == 0 &&
             rng_percent(view, 34)) {
    view->blink_ticks = 2;
  }

  if (view->ui.pet_root) {
    lv_obj_set_style_translate_x(view->ui.pet_root, 0, 0);
    lv_obj_set_style_translate_y(view->ui.pet_root, 0, 0);
  }

  render_slime_canvas(view);
  view->anim_tick++;
}
