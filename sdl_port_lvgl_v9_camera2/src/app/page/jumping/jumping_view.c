#include "jumping_view.h"
#include "../../system.h"
#include "../../utils/page_manager/inc/page_config.h"
#include "../style_utils.h"
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static void jumping_timer_cb(lv_timer_t *timer);

static const char *get_main_key_name(void) {
  system_device_type_t device_type = system_get_device_type();
  if (device_type == SYSTEM_DEVICE_TYPE_GEN_5) {
    return "主按键";
  } else {
    return "拍照键";
  }
}

static float clampf(float value, float min, float max) {
  if (value < min)
    return min;
  if (value > max)
    return max;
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

static void update_pause_menu_focus(jumping_view_t *view) {
  if (!view) {
    return;
  }
  lv_obj_t *btns[2] = {view->ui.pause_continue_btn, view->ui.pause_exit_btn};
  for (int i = 0; i < 2; ++i) {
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

static void set_status_text(jumping_view_t *view, const char *text,
                            bool hidden) {
  if (!view->ui.status_label) {
    return;
  }
  if (text) {
    lv_label_set_text(view->ui.status_label, text);
  }
  hide_object(view->ui.status_label, hidden);
}

static void update_score_label(jumping_view_t *view) {
  if (!view->ui.score_label) {
    return;
  }
  char score_txt[64];
  snprintf(score_txt, sizeof(score_txt), "分数 %d | 最高 %d", view->score,
           view->high_score);
  lv_label_set_text(view->ui.score_label, score_txt);
}

static void set_charge_power(jumping_view_t *view, float power) {
  if (!view) {
    return;
  }
  view->charge_power = clampf(power, 0.0f, 1.0f);
}

static void player_zoom_anim_exec(void *obj, int32_t zoom) {
  lv_obj_set_style_transform_zoom((lv_obj_t *)obj, (lv_coord_t)zoom, 0);
}

static void player_squash_anim_exec(void *var, int32_t value) {
  jumping_view_t *view = (jumping_view_t *)var;
  if (!view) {
    return;
  }
  float squash = (float)value / 256.0f;
  view->player_squash = squash;
}

static void trail_fade_anim_exec(void *obj, int32_t opa) {
  lv_obj_set_style_bg_opa((lv_obj_t *)obj, (lv_opa_t)opa, 0);
}

static void platform_zoom_anim_exec(void *obj, int32_t zoom) {
  lv_obj_set_style_transform_zoom((lv_obj_t *)obj, (lv_coord_t)zoom, 0);
}

static void play_score_reward_anim(jumping_view_t *view) {
  if (!view || !view->ui.player) {
    return;
  }
  lv_anim_del(view->ui.player, player_zoom_anim_exec);
  int32_t boost = JUMPING_SCORE_ZOOM_STEP * 12;
  int32_t start = JUMPING_PLAYER_ZOOM_BASE + boost;
  lv_obj_set_style_transform_zoom(view->ui.player, start, 0);
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, view->ui.player);
  lv_anim_set_values(&a, start, JUMPING_PLAYER_ZOOM_BASE);
  lv_anim_set_time(&a, 260);
  lv_anim_set_path_cb(&a, lv_anim_path_overshoot);
  lv_anim_set_exec_cb(&a, player_zoom_anim_exec);
  lv_anim_start(&a);
}

static void play_squash_restore_anim(jumping_view_t *view, float from_squash) {
  if (!view) {
    return;
  }
  lv_anim_del(view, player_squash_anim_exec);
  view->player_squash = from_squash;
  int32_t start = (int32_t)(from_squash * 256.0f);
  int32_t end = 256;
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, view);
  lv_anim_set_values(&a, start, end);
  lv_anim_set_duration(&a, view->jump_duration);
  lv_anim_set_path_cb(&a, lv_anim_path_overshoot);
  lv_anim_set_exec_cb(&a, player_squash_anim_exec);
  lv_anim_start(&a);
}

static void start_player_fall(jumping_view_t *view, const char *message) {
  if (!view) {
    return;
  }
  set_charge_power(view, 0.0f);
  view->state = JUMPING_GAME_FALLING;
  view->jump_elapsed = 0.0f;
  view->jump_duration = JUMPING_FALL_DURATION;
  if (message) {
    char temp_buf[256];
    strncpy(temp_buf, message, sizeof(temp_buf) - 1);
    temp_buf[sizeof(temp_buf) - 1] = '\0';
    snprintf(view->pending_game_over_msg, sizeof(view->pending_game_over_msg),
             "%s", temp_buf);
  }
  set_status_text(view, "", true);
}

static void update_player_pose(jumping_view_t *view, float squash,
                               float elevation, float rotation_deg) {
  if (!view->ui.player) {
    return;
  }
  float clamped_squash = clampf(squash, 0.4f, 1.1f);
  float width = JUMPING_PLAYER_SIZE;
  float height = JUMPING_PLAYER_SIZE * clamped_squash;
  float bottom_y = view->player_base_y - elevation;
  lv_coord_t player_width = (lv_coord_t)width;
  lv_coord_t player_height = (lv_coord_t)height;
  lv_coord_t player_left = (lv_coord_t)(view->player_x - width / 2.0f);
  lv_coord_t player_top = (lv_coord_t)(bottom_y - height);
  lv_obj_set_size(view->ui.player, player_width, player_height);
  lv_obj_set_pos(view->ui.player, player_left, player_top);
  lv_obj_set_style_transform_pivot_x(view->ui.player, player_width / 2, 0);
  lv_obj_set_style_transform_pivot_y(view->ui.player, player_height / 2, 0);
  int16_t angle = (int16_t)(rotation_deg * 10.0f);
  lv_obj_set_style_transform_angle(view->ui.player, angle, 0);
  view->player_rotation = rotation_deg;

  if (view->ui.player_shadow) {
    float air_factor = clampf(elevation / JUMPING_MAX_JUMP_HEIGHT, 0.0f, 1.0f);
    float shadow_scale = 1.0f - air_factor * 0.55f;
    float shadow_w = JUMPING_PLAYER_SIZE *
                     (1.0f + (1.0f - clamped_squash) * 0.35f) * shadow_scale;
    float shadow_h = 8.0f * shadow_scale;
    lv_obj_set_size(view->ui.player_shadow, (lv_coord_t)shadow_w,
                    (lv_coord_t)shadow_h);
    lv_obj_set_pos(view->ui.player_shadow,
                   (lv_coord_t)(view->player_x - shadow_w / 2.0f),
                   (lv_coord_t)(view->player_base_y - shadow_h / 2.0f + 2));
    lv_opa_t shadow_opa =
        (lv_opa_t)(LV_OPA_60 * clampf(1.0f - air_factor * 0.8f, 0.2f, 1.0f));
    lv_obj_set_style_bg_opa(view->ui.player_shadow, shadow_opa, 0);
  }
}

static void show_jump_trails(jumping_view_t *view) {
  if (!view) {
    return;
  }
  float base_x = view->player_x;
  float base_y = view->player_base_y + 6.0f;
  for (int i = 0; i < 3; ++i) {
    lv_obj_t *trail = view->ui.jump_trails[i];
    if (!trail) {
      continue;
    }
    int size = 6 + i * 2;
    float offset_x = (i - 1) * 6.0f;
    lv_obj_set_size(trail, size, size);
    lv_obj_set_pos(trail, (lv_coord_t)(base_x + offset_x - size / 2),
                   (lv_coord_t)(base_y - size / 2));
    lv_obj_set_style_bg_opa(trail, LV_OPA_80 - i * 20, 0);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, trail);
    lv_anim_set_values(&a, LV_OPA_80 - i * 20, 0);
    lv_anim_set_time(&a, 320 + i * 40);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_set_exec_cb(&a, trail_fade_anim_exec);
    lv_anim_start(&a);
  }
}

static void play_platform_pulse(jumping_view_t *view, int index) {
  if (!view || index < 0 || index >= JUMPING_MAX_PLATFORMS) {
    return;
  }
  lv_obj_t *obj = view->ui.platforms[index];
  if (!obj) {
    return;
  }
  lv_anim_del(obj, platform_zoom_anim_exec);
  int32_t start = JUMPING_PLAYER_ZOOM_BASE + 40;
  lv_obj_set_style_transform_zoom(obj, start, 0);
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, obj);
  lv_anim_set_values(&a, start, JUMPING_PLAYER_ZOOM_BASE);
  lv_anim_set_time(&a, 200);
  lv_anim_set_path_cb(&a, lv_anim_path_overshoot);
  lv_anim_set_exec_cb(&a, platform_zoom_anim_exec);
  lv_anim_start(&a);
}

static lv_color_t random_platform_color(void) {
  ensure_rand_seeded();
  static const uint32_t palette[] = {0x4B5ED7, 0x48C9B0, 0xF9A826, 0xE76F51,
                                     0x6C63FF};
  size_t palette_len = sizeof(palette) / sizeof(palette[0]);
  int index = rand() % (int)palette_len;
  return lv_color_hex(palette[index]);
}

static void update_platform_visuals(jumping_view_t *view) {
  for (int i = 0; i < JUMPING_MAX_PLATFORMS; ++i) {
    lv_obj_t *obj = view->ui.platforms[i];
    if (!obj) {
      continue;
    }
    jumping_platform_t *platform = &view->platforms[i];
    if (!platform->active) {
      lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
      continue;
    }
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_HIDDEN);
    lv_anim_del(obj, platform_zoom_anim_exec);
    lv_obj_set_size(obj, (lv_coord_t)platform->width, JUMPING_PLATFORM_HEIGHT);
    lv_obj_set_pos(obj,
                   (lv_coord_t)(platform->center_x - platform->width / 2.0f),
                   JUMPING_PLATFORM_TOP);
    lv_obj_set_style_bg_color(obj, platform->color, 0);
    lv_obj_set_style_transform_pivot_x(obj, platform->width / 2, 0);
    lv_obj_set_style_transform_pivot_y(obj, JUMPING_PLATFORM_HEIGHT / 2, 0);
    lv_obj_set_style_transform_zoom(obj, JUMPING_PLAYER_ZOOM_BASE, 0);
  }
}

static void append_platform(jumping_view_t *view, int index) {
  if (index <= 0 || index >= JUMPING_MAX_PLATFORMS) {
    return;
  }
  jumping_platform_t *prev = &view->platforms[index - 1];
  jumping_platform_t *p = &view->platforms[index];
  p->width = rand_range(JUMPING_MIN_PLATFORM_WIDTH, JUMPING_MAX_PLATFORM_WIDTH);
  float random_delta = rand_range(JUMPING_MIN_DISTANCE, JUMPING_MAX_DISTANCE);
  float min_delta =
      (prev->width + p->width) * 0.5f + JUMPING_PLATFORM_MIN_EDGE_GAP;
  float center_delta = random_delta;
  if (center_delta < min_delta) {
    center_delta = min_delta;
  }
  if (center_delta > JUMPING_MAX_DISTANCE) {
    center_delta = JUMPING_MAX_DISTANCE;
  }
  p->center_x = prev->center_x + center_delta;
  p->active = true;
  p->color = random_platform_color();
}

static void fill_platforms(jumping_view_t *view) {
  for (int i = 0; i < JUMPING_MAX_PLATFORMS; ++i) {
    view->platforms[i].active = false;
  }

  view->platforms[0].center_x = JUMPING_BASE_CENTER;
  view->platforms[0].width = JUMPING_BASE_PLATFORM_WIDTH;
  view->platforms[0].active = true;
  view->platforms[0].color = random_platform_color();

  for (int i = 1; i < JUMPING_MAX_PLATFORMS; ++i) {
    append_platform(view, i);
  }
}

static void shift_world_to_center(jumping_view_t *view, float offset) {
  for (int i = 0; i < JUMPING_MAX_PLATFORMS; ++i) {
    if (!view->platforms[i].active) {
      continue;
    }
    view->platforms[i].center_x -= offset;
  }
  view->player_x -= offset;
  view->jump_target_x -= offset;
}

static void recycle_platforms(jumping_view_t *view) {
  memmove(view->platforms, view->platforms + 1,
          sizeof(jumping_platform_t) * (JUMPING_MAX_PLATFORMS - 1));
  view->platforms[JUMPING_MAX_PLATFORMS - 1].active = false;
  append_platform(view, JUMPING_MAX_PLATFORMS - 1);
}

static void reset_player(jumping_view_t *view) {
  view->player_x = JUMPING_BASE_CENTER;
  view->player_y = view->player_base_y;
  view->player_height = JUMPING_PLAYER_SIZE;
  view->player_squash = 1.0f;
  update_player_pose(view, 1.0f, 0.0f, 0.0f);
}

static void set_game_over(jumping_view_t *view, const char *message) {
  view->state = JUMPING_GAME_OVER;
  set_charge_power(view, 0.0f);
  view->pause_menu_visible = false;
  hide_object(view->ui.pause_layer, true);
  if (view->score > view->high_score) {
    view->high_score = view->score;
    system_set_preference_int(JUMPING_HIGH_SCORE_KEY, view->high_score);
  }
  update_score_label(view);
  if (message) {
    set_status_text(view, message, false);
  } else {
    const char *main_key = get_main_key_name();
    char buf[64];
    snprintf(buf, sizeof(buf), "游戏结束, 按%s重来", main_key);
    set_status_text(view, buf, false);
  }
}

static void handle_jump_result(jumping_view_t *view) {
  float half_player = JUMPING_PLAYER_SIZE * 0.35f;
  float landing_x = view->jump_target_x;
  int landing_index = -1;
  for (int i = 0; i < JUMPING_MAX_PLATFORMS; ++i) {
    jumping_platform_t *platform = &view->platforms[i];
    if (!platform->active) {
      continue;
    }
    float width = platform->width;
    float platform_left = platform->center_x - width / 2.0f - half_player;
    float platform_right = platform->center_x + width / 2.0f + half_player;
    if (landing_x >= platform_left && landing_x <= platform_right) {
      landing_index = i;
      break;
    }
  }

  if (landing_index < 0) {
    view->player_x = landing_x;
    view->player_y = view->player_base_y;
    const char *main_key = get_main_key_name();
    snprintf(view->pending_game_over_msg, sizeof(view->pending_game_over_msg),
             "跳空啦! 按%s重试", main_key);
    start_player_fall(view, view->pending_game_over_msg);
    return;
  }

  jumping_platform_t *target_platform = &view->platforms[landing_index];
  float actual_target = target_platform->center_x;
  float width = target_platform->width;
  float visual_left = actual_target - width / 2.0f + half_player;
  float visual_right = actual_target + width / 2.0f - half_player;
  view->player_x = clampf(landing_x, visual_left, visual_right);
  view->player_y = view->player_base_y;
  play_platform_pulse(view, landing_index);

  if (landing_index > 0) {
    float recentre_offset = view->player_x - JUMPING_BASE_CENTER;
    if (fabsf(recentre_offset) > 0.5f) {
      shift_world_to_center(view, recentre_offset);
    }
    view->player_x = JUMPING_BASE_CENTER;
  }

  view->state = JUMPING_GAME_READY;
  set_charge_power(view, 0.0f);

  if (landing_index > 0) {
    view->score += 1;
    if (fabsf(actual_target - landing_x) <= width * 0.15f) {
      view->score += 1;
      set_status_text(view, "完美落地 +2", false);
    } else {
      set_status_text(view, "漂亮! 接着跳", false);
    }
    bool broke_high_score = view->score > view->high_score;
    if (broke_high_score) {
      view->high_score = view->score;
    }
    update_score_label(view);
    if (broke_high_score) {
      play_score_reward_anim(view);
    }

    for (int i = 0; i < landing_index; ++i) {
      recycle_platforms(view);
    }
    update_platform_visuals(view);
  } else {
    set_status_text(view, "再用点力，跳远些", false);
  }
  update_player_pose(view, 1.0f, 0.0f, 0.0f);
}

jumping_view_t *jumping_view_create(lv_obj_t *root) {
  style_utils_set_root_style(root);
  jumping_view_t *view = (jumping_view_t *)calloc(1, sizeof(jumping_view_t));
  LV_ASSERT_MALLOC(view);

  view->player_base_y = JUMPING_PLATFORM_TOP;

  lv_obj_t *cont = lv_obj_create(root);
  style_utils_set_main_cont_style(cont);
  lv_obj_set_size(cont, LV_HOR_RES, LV_VER_RES);
  lv_obj_set_style_pad_all(cont, 0, 0);
  lv_obj_set_style_border_width(cont, 0, 0);
  lv_obj_set_style_radius(cont, 0, 0);
  lv_obj_set_style_bg_color(cont, lv_color_hex(0x0E1526), 0);
  lv_obj_clear_flag(cont, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.cont = cont;

  lv_obj_t *game_area = lv_obj_create(cont);
  lv_obj_set_size(game_area, LV_HOR_RES, LV_VER_RES);
  lv_obj_center(game_area);
  lv_obj_set_style_border_width(game_area, 0, 0);
  lv_obj_set_style_radius(game_area, 0, 0);
  lv_obj_set_style_pad_all(game_area, 0, 0);
  lv_obj_set_style_bg_color(game_area, lv_color_hex(0xE9EEF4), 0);
  lv_obj_clear_flag(game_area, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.game_area = game_area;

  lv_obj_t *platform_layer = lv_obj_create(game_area);
  lv_obj_set_size(platform_layer, LV_HOR_RES, LV_VER_RES);
  lv_obj_set_style_bg_opa(platform_layer, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(platform_layer, 0, 0);
  lv_obj_set_style_pad_all(platform_layer, 0, 0);
  lv_obj_clear_flag(platform_layer, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.platform_layer = platform_layer;

  for (int i = 0; i < JUMPING_MAX_PLATFORMS; ++i) {
    lv_obj_t *platform = lv_obj_create(platform_layer);
    lv_obj_set_style_radius(platform, 12, 0);
    lv_obj_set_style_border_width(platform, 0, 0);
    lv_obj_set_style_bg_opa(platform, LV_OPA_COVER, 0);
    lv_obj_set_size(platform, 0, 0);
    lv_obj_clear_flag(platform, LV_OBJ_FLAG_SCROLLABLE);
    view->ui.platforms[i] = platform;
  }

  lv_obj_t *player_shadow = lv_obj_create(platform_layer);
  lv_obj_set_style_radius(player_shadow, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(player_shadow, lv_color_hex(0x0C1324), 0);
  lv_obj_set_style_bg_opa(player_shadow, LV_OPA_60, 0);
  lv_obj_set_size(player_shadow, JUMPING_PLAYER_SIZE, 8);
  lv_obj_set_style_border_width(player_shadow, 0, 0);
  lv_obj_set_style_pad_all(player_shadow, 0, 0);
  lv_obj_clear_flag(player_shadow, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.player_shadow = player_shadow;

  lv_obj_t *player = lv_obj_create(platform_layer);
  lv_obj_set_style_bg_color(player, lv_color_hex(0xF9DD35), 0);
  lv_obj_set_style_border_color(player, lv_color_hex(0xB96601), 0);
  lv_obj_set_style_border_width(player, 2, 0);
  lv_obj_set_style_radius(player, 10, 0);
  lv_obj_set_style_transform_zoom(player, JUMPING_PLAYER_ZOOM_BASE, 0);
  lv_obj_set_style_shadow_width(player, 8, 0);
  lv_obj_set_style_shadow_opa(player, LV_OPA_40, 0);
  lv_obj_set_style_shadow_color(player, lv_color_hex(0xD6921A), 0);
  lv_obj_clear_flag(player, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.player = player;

  for (int i = 0; i < 3; ++i) {
    lv_obj_t *trail = lv_obj_create(platform_layer);
    lv_obj_set_style_radius(trail, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(trail, lv_color_hex(0xFBCB5B), 0);
    lv_obj_set_style_bg_opa(trail, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(trail, 0, 0);
    lv_obj_set_style_pad_all(trail, 0, 0);
    lv_obj_set_size(trail, 0, 0);
    lv_obj_clear_flag(trail, LV_OBJ_FLAG_SCROLLABLE);
    view->ui.jump_trails[i] = trail;
  }

  lv_obj_t *score_panel = lv_obj_create(cont);
  lv_obj_set_size(score_panel, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_align(score_panel, LV_ALIGN_TOP_LEFT, 10, 10);
  lv_obj_set_style_bg_color(score_panel, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(score_panel, LV_OPA_60, 0);
  lv_obj_set_style_radius(score_panel, 10, 0);
  lv_obj_set_style_border_width(score_panel, 0, 0);
  lv_obj_set_style_pad_hor(score_panel, 12, 0);
  lv_obj_set_style_pad_ver(score_panel, 6, 0);

  lv_obj_t *score_label = lv_label_create(score_panel);
  lv_obj_set_style_text_font(score_label, system_get_text_font(), 0);
  lv_obj_set_style_text_color(score_label, lv_color_hex(0xFFFFFF), 0);
  lv_obj_center(score_label);
  view->ui.score_label = score_label;

  lv_obj_t *status_label = lv_label_create(cont);
  lv_obj_set_style_text_font(status_label, system_get_text_font(), 0);
  lv_obj_set_style_text_color(status_label, lv_color_hex(0xFFFFFF), 0);
  lv_obj_set_style_bg_color(status_label, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(status_label, LV_OPA_70, 0);
  lv_obj_set_style_radius(status_label, 10, 0);
  lv_obj_set_style_pad_hor(status_label, 14, 0);
  lv_obj_set_style_pad_ver(status_label, 8, 0);
  lv_obj_align(status_label, LV_ALIGN_BOTTOM_MID, 0, -16);
  view->ui.status_label = status_label;

  lv_obj_t *pause_layer = lv_obj_create(cont);
  lv_obj_set_size(pause_layer, LV_HOR_RES, LV_VER_RES);
  lv_obj_set_style_bg_color(pause_layer, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(pause_layer, LV_OPA_60, 0);
  lv_obj_set_style_border_width(pause_layer, 0, 0);
  lv_obj_set_style_pad_all(pause_layer, 0, 0);
  lv_obj_clear_flag(pause_layer, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.pause_layer = pause_layer;

  lv_obj_t *pause_panel = lv_obj_create(pause_layer);
  lv_obj_set_size(pause_panel, LV_HOR_RES * 3 / 4, LV_VER_RES * 2 / 3);
  lv_obj_center(pause_panel);
  lv_obj_set_style_radius(pause_panel, 16, 0);
  lv_obj_set_style_pad_all(pause_panel, 14, 0);
  lv_obj_set_style_pad_row(pause_panel, 10, 0);
  lv_obj_set_style_pad_column(pause_panel, 10, 0);
  lv_obj_set_style_border_width(pause_panel, 0, 0);
  lv_obj_set_style_bg_color(pause_panel, lv_color_hex(0x1A2030), 0);
  lv_obj_set_style_bg_opa(pause_panel, LV_OPA_90, 0);
  lv_obj_set_flex_flow(pause_panel, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(pause_panel, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER);
  view->ui.pause_panel = pause_panel;

  lv_obj_t *pause_title = lv_label_create(pause_panel);
  lv_label_set_text(pause_title, "暂停");
  lv_obj_set_style_text_font(pause_title, system_get_text_font(), 0);
  lv_obj_set_style_text_color(pause_title, lv_color_hex(0xFFFFFF), 0);

  lv_obj_t *pause_hint = lv_label_create(pause_panel);
  lv_label_set_text(pause_hint, "选择继续或退出");
  lv_obj_set_style_text_font(pause_hint, system_get_text_font(), 0);
  lv_obj_set_style_text_color(pause_hint, lv_color_hex(0xB0BEC5), 0);

  lv_obj_t *btn_row = lv_obj_create(pause_panel);
  lv_obj_set_width(btn_row, lv_pct(100));
  lv_obj_set_height(btn_row, LV_SIZE_CONTENT);
  lv_obj_set_style_pad_all(btn_row, 0, 0);
  lv_obj_set_style_border_width(btn_row, 0, 0);
  lv_obj_set_style_bg_opa(btn_row, LV_OPA_TRANSP, 0);
  lv_obj_set_flex_flow(btn_row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(btn_row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER);

  lv_obj_t *continue_btn = lv_button_create(btn_row);
  lv_obj_set_size(continue_btn, LV_HOR_RES / 4, 48);
  lv_obj_t *continue_label = lv_label_create(continue_btn);
  lv_label_set_text(continue_label, "继续");
  lv_obj_center(continue_label);
  view->ui.pause_continue_btn = continue_btn;

  lv_obj_t *exit_btn = lv_button_create(btn_row);
  lv_obj_set_size(exit_btn, LV_HOR_RES / 4, 48);
  lv_obj_t *exit_label = lv_label_create(exit_btn);
  lv_label_set_text(exit_label, "退出");
  lv_obj_center(exit_label);
  view->ui.pause_exit_btn = exit_btn;

  view->game_timer =
      lv_timer_create(jumping_timer_cb, JUMPING_TIMER_PERIOD, view);

  jumping_view_start_game(view);
  hide_object(pause_layer, true);
  update_pause_menu_focus(view);

  view->high_score = system_get_preference_int(JUMPING_HIGH_SCORE_KEY, 0);
  return view;
}

void jumping_view_delete(jumping_view_t *self) {
  if (!self) {
    return;
  }
  if (self->game_timer) {
    lv_timer_delete(self->game_timer);
  }
  free(self);
}

void jumping_view_start_game(jumping_view_t *self) {
  if (!self) {
    return;
  }
  self->score = 0;
  set_charge_power(self, 0.0f);
  self->jump_elapsed = 0.0f;
  self->jump_duration = 0.0f;
  self->jump_target_x = JUMPING_BASE_CENTER;
  self->pending_game_over_msg[0] = '\0';
  self->state = JUMPING_GAME_READY;
  self->pause_menu_index = 0;
  self->pause_menu_visible = false;
  fill_platforms(self);
  update_platform_visuals(self);
  reset_player(self);
  update_score_label(self);
  hide_object(self->ui.pause_layer, true);
  update_pause_menu_focus(self);
  set_status_text(self, "按住按键蓄力, 松开跳", false);
}

void jumping_view_begin_charge(jumping_view_t *self) {
  if (!self || self->pause_menu_visible) {
    return;
  }
  if (self->state == JUMPING_GAME_JUMPING || self->state == JUMPING_GAME_OVER ||
      self->state == JUMPING_GAME_FALLING ||
      self->state == JUMPING_GAME_CHARGING ||
      self->state == JUMPING_GAME_PAUSED) {
    return;
  }
  self->state = JUMPING_GAME_CHARGING;
  set_charge_power(self, 0.0f);
  self->jump_elapsed = 0.0f;
  set_status_text(self, "蓄力中...", false);
}

void jumping_view_release_jump(jumping_view_t *self) {
  if (!self || self->state != JUMPING_GAME_CHARGING) {
    return;
  }

  self->state = JUMPING_GAME_JUMPING;
  self->jump_start_x = self->player_x;

  float min_jump = (float)JUMPING_MIN_DISTANCE;
  float max_jump = (float)JUMPING_MAX_DISTANCE;
  float distance = min_jump + (max_jump - min_jump) * self->charge_power;
  self->jump_target_x = self->player_x + distance;
  self->jump_elapsed = 0.0f;
  self->jump_duration =
      JUMPING_MIN_JUMP_DURATION +
      (JUMPING_MAX_JUMP_DURATION - JUMPING_MIN_JUMP_DURATION) *
          clampf(self->charge_power, 0.0f, 1.0f);
  self->jump_peak_height =
      JUMPING_MAX_JUMP_HEIGHT * (0.55f + 0.45f * self->charge_power);

  float start_squash = 1.0f - self->charge_power * 0.25f;
  play_squash_restore_anim(self, start_squash);

  set_status_text(self, "", true);
  show_jump_trails(self);
}

void jumping_view_cancel_jump(jumping_view_t *self) {
  if (!self || self->state != JUMPING_GAME_CHARGING) {
    return;
  }
  self->state = JUMPING_GAME_READY;
  set_charge_power(self, 0.0f);
  update_player_pose(self, 1.0f, 0.0f, 0.0f);
  set_status_text(self, "按住按键蓄力, 松开跳", false);
}

void jumping_view_pause_game(jumping_view_t *self) {
  if (!self || self->state == JUMPING_GAME_OVER ||
      self->state == JUMPING_GAME_PAUSED) {
    return;
  }
  self->state = JUMPING_GAME_PAUSED;
  set_status_text(self, "游戏已暂停", false);
}

void jumping_view_resume_game(jumping_view_t *self) {
  if (!self || self->state != JUMPING_GAME_PAUSED) {
    return;
  }
  self->state = JUMPING_GAME_READY;
  set_status_text(self, "按住按键蓄力, 松开跳", false);
}

void jumping_view_show_pause_menu(jumping_view_t *self) {
  if (!self) {
    return;
  }
  self->pause_menu_visible = true;
  hide_object(self->ui.pause_layer, false);
  jumping_view_pause_game(self);
  update_pause_menu_focus(self);
}

void jumping_view_hide_pause_menu(jumping_view_t *self) {
  if (!self) {
    return;
  }
  hide_object(self->ui.pause_layer, true);
  self->pause_menu_visible = false;
  if (self->state == JUMPING_GAME_PAUSED) {
    jumping_view_resume_game(self);
  }
}

void jumping_view_pause_menu_next(jumping_view_t *self, int dir) {
  if (!self || !self->pause_menu_visible) {
    return;
  }
  int next = self->pause_menu_index + dir;
  if (next < 0) {
    next = 1;
  }
  if (next > 1) {
    next = 0;
  }
  self->pause_menu_index = next;
  update_pause_menu_focus(self);
}

bool jumping_view_pause_menu_confirm(jumping_view_t *self) {
  if (!self || !self->pause_menu_visible) {
    return false;
  }
  if (self->pause_menu_index == 0) {
    jumping_view_hide_pause_menu(self);
    return false;
  }
  jumping_view_hide_pause_menu(self);
  return true;
}

static void jumping_timer_cb(lv_timer_t *timer) {
  jumping_view_t *view = (jumping_view_t *)lv_timer_get_user_data(timer);
  if (!view) {
    return;
  }

  switch (view->state) {
  case JUMPING_GAME_CHARGING: {
    set_charge_power(view, view->charge_power + JUMPING_CHARGE_SPEED);
    float squash = 1.0f - view->charge_power * 0.6f;
    update_player_pose(view, squash, 0.0f, 0.0f);
  } break;
  case JUMPING_GAME_PAUSED: {
    return;
  }
  case JUMPING_GAME_READY: {
    float bob = sinf(lv_tick_get() / 220.0f) * 1.5f;
    update_player_pose(view, 1.0f, bob, 0.0f);
  } break;
  case JUMPING_GAME_JUMPING: {
    view->jump_elapsed += (float)JUMPING_TIMER_PERIOD;
    float progress = view->jump_duration > 0.0f
                         ? view->jump_elapsed / view->jump_duration
                         : 1.0f;
    if (progress > 1.0f) {
      progress = 1.0f;
    }
    float eased = sinf(progress * 3.1415926f * 0.5f);
    float new_x =
        view->jump_start_x + (view->jump_target_x - view->jump_start_x) * eased;
    float jump_height = sinf(progress * 3.1415926f) * view->jump_peak_height;
    float rotation = 360.0f * progress;
    view->player_x = new_x;
    update_player_pose(view, view->player_squash, jump_height, rotation);
    if (progress >= 1.0f) {
      handle_jump_result(view);
    }
  } break;
  case JUMPING_GAME_FALLING: {
    view->jump_elapsed += (float)JUMPING_TIMER_PERIOD;
    float progress = view->jump_duration > 0.0f
                         ? view->jump_elapsed / view->jump_duration
                         : 1.0f;
    if (progress > 1.0f) {
      progress = 1.0f;
    }
    float drop = JUMPING_FALL_DEPTH * progress;
    float rotation = view->player_rotation + 360.0f * progress;
    update_player_pose(view, 1.0f, -drop, rotation);
    if (progress >= 1.0f) {
      const char *message = view->pending_game_over_msg;
      const char *main_key = get_main_key_name();
      snprintf(view->pending_game_over_msg, sizeof(view->pending_game_over_msg),
               "掉下去了! 按%s重试", main_key);
      set_game_over(view, view->pending_game_over_msg);
    }
    break;
  case JUMPING_GAME_OVER: {
    // keep a subtle idle animation when game over
    float bob = sinf(lv_tick_get() / 180.0f) * 2.0f;
    update_player_pose(view, 1.0f, bob, 0.0f);
  } break;
  default:
    break;
  }
  }
}
