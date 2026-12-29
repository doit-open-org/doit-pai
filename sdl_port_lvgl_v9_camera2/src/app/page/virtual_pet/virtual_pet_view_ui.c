#include "virtual_pet_view_ui.h"
#include "../../resource/font/font_awesome_symbols.h"
#include <stdio.h>

static const char *k_quick_stat_names[VIRTUAL_PET_STAT_COUNT] = {
    "饿", "乐", "困", "健", "洁"};

static const bool k_reverse_stat[VIRTUAL_PET_STAT_COUNT] = {
    true, false, true, false, false};

static int vp_ui_clamp_int(int value, int min, int max) {
  if (value < min) {
    return min;
  }
  if (value > max) {
    return max;
  }
  return value;
}

static const char *vp_ui_get_species_name(virtual_pet_species_t species) {
  (void)species;
  return "史莱姆";
}

static const char *vp_ui_get_stage_name(virtual_pet_growth_stage_t stage) {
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

static int vp_ui_get_stat_value(const virtual_pet_view_t *view, int index) {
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

static int vp_ui_get_stat_quality(int index, int value) {
  value = vp_ui_clamp_int(value, VIRTUAL_PET_MIN_VALUE, VIRTUAL_PET_MAX_VALUE);
  return k_reverse_stat[index] ? (100 - value) : value;
}

static lv_color_t vp_ui_quality_to_color(int quality) {
  if (quality >= 70) {
    return lv_color_hex(0x2ECC71);
  }
  if (quality >= 40) {
    return lv_color_hex(0xF4B400);
  }
  return lv_color_hex(0xFF6B6B);
}

void vp_ui_update_hud_display(virtual_pet_view_t *view) {
  if (!view) {
    return;
  }

  if (view->ui.hud_left_label) {
    char buf[64];
    snprintf(buf, sizeof(buf), "天%d %s", view->current_day,
             vp_ui_get_stage_name(view->growth_stage));
    lv_label_set_text(view->ui.hud_left_label, buf);
  }

  if (view->ui.hud_center_label) {
    char buf[64];
    snprintf(buf, sizeof(buf), "%sLv.%d", vp_ui_get_species_name(view->species),
             view->level);
    lv_label_set_text(view->ui.hud_center_label, buf);
  }

  if (view->ui.hud_right_label) {
    char buf[48];
    snprintf(buf, sizeof(buf), "%s %d", FONT_AWESOME_SACK_DOLLAR, view->coins);
    lv_label_set_text(view->ui.hud_right_label, buf);
  }
}

void vp_ui_update_quick_stats_display(virtual_pet_view_t *view) {
  if (!view) {
    return;
  }

  for (int i = 0; i < VIRTUAL_PET_STAT_COUNT; ++i) {
    lv_obj_t *label = view->ui.quick_stat_labels[i];
    if (!label) {
      continue;
    }

    int value = vp_ui_get_stat_value(view, i);
    int quality = vp_ui_get_stat_quality(i, value);

    char buf[32];
    snprintf(buf, sizeof(buf), "%s%d", k_quick_stat_names[i], value);
    lv_label_set_text(label, buf);

    lv_obj_set_style_bg_color(label, vp_ui_quality_to_color(quality), 0);
    lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), 0);
  }
}

void vp_ui_update_button_focus(virtual_pet_view_t *view) {
  if (!view) {
    return;
  }

  for (int i = 0; i < VIRTUAL_PET_ACTION_COUNT; ++i) {
    lv_obj_t *btn = view->ui.action_buttons[i];
    lv_obj_t *label = view->ui.button_labels[i];
    if (!btn) {
      continue;
    }

    bool selected = (i == view->selected_action);

    lv_obj_set_style_bg_color(btn,
                              selected ? lv_color_hex(0x20B8FF)
                                       : lv_color_hex(0x273A52),
                              0);
    lv_obj_set_style_bg_grad_color(btn,
                                   selected ? lv_color_hex(0x2E6EEA)
                                            : lv_color_hex(0x1C2838),
                                   0);
    lv_obj_set_style_bg_grad_dir(btn, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_border_width(btn, selected ? 2 : 1, 0);
    lv_obj_set_style_border_color(btn,
                                  selected ? lv_color_hex(0xA9E5FF)
                                           : lv_color_hex(0x4B617A),
                                  0);
    lv_obj_set_style_shadow_width(btn, selected ? 8 : 0, 0);
    lv_obj_set_style_shadow_opa(btn, selected ? LV_OPA_40 : LV_OPA_0, 0);
    lv_obj_set_style_shadow_color(btn, lv_color_hex(0x2EA7FF), 0);

    if (label) {
      lv_obj_set_style_text_color(label,
                                  selected ? lv_color_hex(0xFFFFFF)
                                           : lv_color_hex(0xBFD3E6),
                                  0);
    }
  }
}
