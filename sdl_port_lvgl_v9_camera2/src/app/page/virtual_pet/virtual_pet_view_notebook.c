#include "virtual_pet_view_notebook.h"
#include "virtual_pet_view_scene.h"
#include "../page.h"
#include <stdarg.h>
#include <stdio.h>

#define STATUS_MSG_BUF 160
#define EVENT_MSG_BUF 96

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

static const char *k_stat_names[VIRTUAL_PET_STAT_COUNT] = {
    "饥饿度", "开心度", "疲劳度", "健康度", "清洁度"};

static const bool k_reverse_stat[VIRTUAL_PET_STAT_COUNT] = {
    true, false, true, false, false};

static const char *k_achievement_names[VIRTUAL_PET_ACHIEVEMENT_COUNT] = {
    "第一口饭", "陪伴专家", "清洁达人", "护理能手", "成年进化", "30天毕业",
};

static int vp_notebook_clamp_int(int value, int min, int max) {
  if (value < min) {
    return min;
  }
  if (value > max) {
    return max;
  }
  return value;
}

static int vp_notebook_exp_goal_for_level(int level) {
  int lv = level < 1 ? 1 : level;
  return 22 + lv * 14;
}

static int vp_notebook_get_stat_value(const virtual_pet_view_t *view, int index) {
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

static int vp_notebook_get_stat_quality(int index, int value) {
  value = vp_notebook_clamp_int(value, VIRTUAL_PET_MIN_VALUE, VIRTUAL_PET_MAX_VALUE);
  return k_reverse_stat[index] ? (100 - value) : value;
}

static lv_color_t vp_notebook_quality_to_color(int quality) {
  if (quality >= 70) {
    return lv_color_hex(0x2ECC71);
  }
  if (quality >= 40) {
    return lv_color_hex(0xF4B400);
  }
  return lv_color_hex(0xFF6B6B);
}

static const char *vp_notebook_get_species_name(virtual_pet_species_t species) {
  (void)species;
  return "史莱姆";
}

static const char *vp_notebook_get_stage_name(virtual_pet_growth_stage_t stage) {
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

static const char *vp_notebook_get_health_state_name(
    virtual_pet_health_state_t state) {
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

static void vp_notebook_set_status_message(virtual_pet_view_t *view,
                                           const char *fmt, ...) {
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

static void vp_notebook_set_last_event(virtual_pet_view_t *view, const char *fmt,
                                       ...) {
  if (!view || !fmt) {
    return;
  }

  va_list args;
  va_start(args, fmt);
  vsnprintf(view->last_event, sizeof(view->last_event), fmt, args);
  va_end(args);
}

static void vp_notebook_hide_object(lv_obj_t *obj, bool hidden) {
  if (!obj) {
    return;
  }
  if (hidden) {
    lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_HIDDEN);
  }
}

static const char *vp_notebook_item_name(notebook_item_t item) {
  switch (item) {
  case NOTEBOOK_ITEM_OVERVIEW:
    return "总览";
  case NOTEBOOK_ITEM_ACHIEVEMENTS:
    return "成就墙";
  case NOTEBOOK_ITEM_BAG_FOOD:
    return "口粮";
  case NOTEBOOK_ITEM_BAG_SOAP:
    return "皂液";
  case NOTEBOOK_ITEM_BAG_MEDICINE:
    return "药品";
  case NOTEBOOK_ITEM_SCENE:
    return "场景";
  case NOTEBOOK_ITEM_BACK:
    return "返回";
  case NOTEBOOK_ITEM_EXIT_GAME:
    return "退出游戏";
  default:
    return "未知";
  }
}

static const char *vp_notebook_item_action_desc(notebook_item_t item) {
  switch (item) {
  case NOTEBOOK_ITEM_OVERVIEW:
    return "浏览基础状态和成长信息";
  case NOTEBOOK_ITEM_ACHIEVEMENTS:
    return "查看成就进度";
  case NOTEBOOK_ITEM_BAG_FOOD:
    return "使用口粮喂食";
  case NOTEBOOK_ITEM_BAG_SOAP:
    return "使用皂液清洁";
  case NOTEBOOK_ITEM_BAG_MEDICINE:
    return "使用药品治疗";
  case NOTEBOOK_ITEM_SCENE:
    return "切换场景主题";
  case NOTEBOOK_ITEM_BACK:
    return "关闭手账返回主界面";
  case NOTEBOOK_ITEM_EXIT_GAME:
    return "退出宠物页";
  default:
    return "无操作";
  }
}

static lv_color_t vp_notebook_item_accent(notebook_item_t item) {
  switch (item) {
  case NOTEBOOK_ITEM_BAG_FOOD:
    return lv_color_hex(0x73D98C);
  case NOTEBOOK_ITEM_BAG_SOAP:
    return lv_color_hex(0x73C9FF);
  case NOTEBOOK_ITEM_BAG_MEDICINE:
    return lv_color_hex(0xFFB773);
  case NOTEBOOK_ITEM_SCENE:
    return lv_color_hex(0xD7A3FF);
  case NOTEBOOK_ITEM_BACK:
    return lv_color_hex(0x8BC0E8);
  case NOTEBOOK_ITEM_EXIT_GAME:
    return lv_color_hex(0xFF8F8F);
  case NOTEBOOK_ITEM_ACHIEVEMENTS:
    return lv_color_hex(0x91E6C2);
  case NOTEBOOK_ITEM_OVERVIEW:
  default:
    return lv_color_hex(0x8FCBFF);
  }
}

void vp_notebook_update_stats_display(virtual_pet_view_t *view) {
  if (!view || !view->ui.stats_panel) {
    return;
  }

  for (int i = 0; i < VIRTUAL_PET_STAT_COUNT; ++i) {
    int value = vp_notebook_get_stat_value(view, i);
    int quality = vp_notebook_get_stat_quality(i, value);

    if (view->ui.stats_name_labels[i]) {
      lv_label_set_text(view->ui.stats_name_labels[i], k_stat_names[i]);
    }

    if (view->ui.stats_bars[i]) {
      lv_bar_set_value(view->ui.stats_bars[i], value, LV_ANIM_OFF);
      lv_obj_set_style_bg_color(view->ui.stats_bars[i], lv_color_hex(0x2A3F56), 0);
      lv_obj_set_style_bg_color(view->ui.stats_bars[i],
                                vp_notebook_quality_to_color(quality),
                                LV_PART_INDICATOR);
    }

    if (view->ui.stats_value_labels[i]) {
      char buf[16];
      snprintf(buf, sizeof(buf), "%d", value);
      lv_label_set_text(view->ui.stats_value_labels[i], buf);
      lv_obj_set_style_text_color(view->ui.stats_value_labels[i],
                                  vp_notebook_quality_to_color(quality), 0);
    }
  }

  if (view->ui.meta_label) {
    char buf[220];
    snprintf(buf, sizeof(buf),
             "物种:%s  阶段:%s\n金币:%d  口粮:%d  皂液:%d  药品:%d\n等级:%d  经验:%d/%d  连续照料:%d  存活:%d天",
             vp_notebook_get_species_name(view->species),
             vp_notebook_get_stage_name(view->growth_stage), view->coins,
             view->food_stock, view->soap_stock, view->medicine_stock, view->level,
             view->experience, vp_notebook_exp_goal_for_level(view->level),
             view->care_streak, view->age_days);
    lv_label_set_text(view->ui.meta_label, buf);
  }

  if (view->ui.health_state_label) {
    char buf[96];
    snprintf(buf, sizeof(buf), "健康状态: %s",
             vp_notebook_get_health_state_name(view->health_state));
    lv_label_set_text(view->ui.health_state_label, buf);
  }

  if (view->ui.event_label) {
    char buf[EVENT_MSG_BUF + 24];
    snprintf(buf, sizeof(buf), "最近事件: %s", view->last_event);
    lv_label_set_text(view->ui.event_label, buf);
  }

  for (int i = 0; i < VIRTUAL_PET_ACHIEVEMENT_COUNT; ++i) {
    if (!view->ui.achievement_labels[i]) {
      continue;
    }

    char buf[72];
    snprintf(buf, sizeof(buf), "%s %s", view->achievements[i] ? "[x]" : "[ ]",
             k_achievement_names[i]);
    lv_label_set_text(view->ui.achievement_labels[i], buf);
    lv_obj_set_style_text_color(view->ui.achievement_labels[i],
                                view->achievements[i] ? lv_color_hex(0x76E2A6)
                                                      : lv_color_hex(0x95A7B8),
                                0);
  }

  if (view->ui.stats_nav_label) {
    notebook_item_t cursor = (notebook_item_t)vp_notebook_clamp_int(
        view->notebook_cursor, 0, NOTEBOOK_ITEM_COUNT - 1);
    int scene_now = vp_scene_effective_kind(view);
    char value_line[80];
    int unlocked = 0;
    for (int i = 0; i < VIRTUAL_PET_ACHIEVEMENT_COUNT; ++i) {
      if (view->achievements[i]) {
        unlocked++;
      }
    }

    switch (cursor) {
    case NOTEBOOK_ITEM_OVERVIEW:
      snprintf(value_line, sizeof(value_line), "Lv.%d | Day %d | 存活 %d 天", view->level,
               view->current_day, view->age_days);
      break;
    case NOTEBOOK_ITEM_ACHIEVEMENTS:
      snprintf(value_line, sizeof(value_line), "已解锁 %d/%d", unlocked,
               VIRTUAL_PET_ACHIEVEMENT_COUNT);
      break;
    case NOTEBOOK_ITEM_BAG_FOOD:
      snprintf(value_line, sizeof(value_line), "库存: 口粮 x%d", view->food_stock);
      break;
    case NOTEBOOK_ITEM_BAG_SOAP:
      snprintf(value_line, sizeof(value_line), "库存: 皂液 x%d", view->soap_stock);
      break;
    case NOTEBOOK_ITEM_BAG_MEDICINE:
      snprintf(value_line, sizeof(value_line), "库存: 药品 x%d", view->medicine_stock);
      break;
    case NOTEBOOK_ITEM_SCENE:
      snprintf(value_line, sizeof(value_line), "模式: %s | 当前: %s",
               vp_scene_override_name(view), vp_scene_name(scene_now));
      break;
    case NOTEBOOK_ITEM_BACK:
      snprintf(value_line, sizeof(value_line), "返回到主互动界面");
      break;
    case NOTEBOOK_ITEM_EXIT_GAME:
      snprintf(value_line, sizeof(value_line), "离开宠物游戏页面");
      break;
    default:
      snprintf(value_line, sizeof(value_line), "-");
      break;
    }

    char buf[768];
    snprintf(
        buf, sizeof(buf),
        "手账操作面板\n"
        "[%d/%d] %s\n"
        "%s\n"
        "动作: %s\n"
        "%s总览  %s成就  %s口粮  %s皂液\n"
        "%s药品  %s场景  %s返回  %s退出",
        cursor + 1, NOTEBOOK_ITEM_COUNT, vp_notebook_item_name(cursor), value_line,
        vp_notebook_item_action_desc(cursor),
        cursor == NOTEBOOK_ITEM_OVERVIEW ? "> " : "  ",
        cursor == NOTEBOOK_ITEM_ACHIEVEMENTS ? "> " : "  ",
        cursor == NOTEBOOK_ITEM_BAG_FOOD ? "> " : "  ",
        cursor == NOTEBOOK_ITEM_BAG_SOAP ? "> " : "  ",
        cursor == NOTEBOOK_ITEM_BAG_MEDICINE ? "> " : "  ",
        cursor == NOTEBOOK_ITEM_SCENE ? "> " : "  ",
        cursor == NOTEBOOK_ITEM_BACK ? "> " : "  ",
        cursor == NOTEBOOK_ITEM_EXIT_GAME ? "> " : "  ");
    lv_label_set_text(view->ui.stats_nav_label, buf);
    lv_obj_set_style_border_width(view->ui.stats_nav_label, 1, 0);
    lv_obj_set_style_border_color(view->ui.stats_nav_label,
                                  vp_notebook_item_accent(cursor), 0);
    lv_obj_set_style_shadow_width(view->ui.stats_nav_label, 8, 0);
    lv_obj_set_style_shadow_color(view->ui.stats_nav_label,
                                  vp_notebook_item_accent(cursor), 0);
    lv_obj_set_style_shadow_opa(view->ui.stats_nav_label, LV_OPA_30, 0);
  }

  if (view->ui.stats_tip_label) {
    lv_label_set_text(view->ui.stats_tip_label,
                      "UP/DOWN 选项切换 | TAKE 执行当前项 | ON/OFF 返回主界面");
  }
}

static void vp_notebook_execute_action_from_notebook(virtual_pet_view_t *self,
                                                     virtual_pet_action_t action) {
  if (!self) {
    return;
  }

  bool reopen_notebook = self->show_status_page;
  self->show_status_page = false;
  virtual_pet_view_execute_action(self, action);
  self->show_status_page = reopen_notebook;

  if (reopen_notebook) {
    vp_notebook_hide_object(self->ui.stats_page, false);
    virtual_pet_view_pause_game(self);
    vp_notebook_update_stats_display(self);
  }
}

void vp_notebook_status_nav(virtual_pet_view_t *self, int dir) {
  if (!self || !self->show_status_page) {
    return;
  }

  int next = self->notebook_cursor + dir;
  if (next < 0) {
    next = NOTEBOOK_ITEM_COUNT - 1;
  } else if (next >= NOTEBOOK_ITEM_COUNT) {
    next = 0;
  }
  self->notebook_cursor = next;

  vp_notebook_update_stats_display(self);
  if (self->ui.stats_nav_label) {
    lv_obj_scroll_to_view(self->ui.stats_nav_label, LV_ANIM_OFF);
  }
  vp_notebook_set_status_message(
      self, "手账: %s | TAKE: %s",
      vp_notebook_item_name((notebook_item_t)self->notebook_cursor),
      vp_notebook_item_action_desc((notebook_item_t)self->notebook_cursor));
}

void vp_notebook_status_take(virtual_pet_view_t *self) {
  if (!self || !self->show_status_page || self->game_over) {
    return;
  }

  notebook_item_t cursor = (notebook_item_t)vp_notebook_clamp_int(
      self->notebook_cursor, 0, NOTEBOOK_ITEM_COUNT - 1);

  switch (cursor) {
  case NOTEBOOK_ITEM_OVERVIEW:
    if (self->ui.stats_panel) {
      lv_obj_scroll_to_y(self->ui.stats_panel, 0, LV_ANIM_OFF);
    }
    vp_notebook_set_status_message(self, "总览：查看当前养成状态");
    vp_notebook_set_last_event(self, "手账查看：总览页");
    break;
  case NOTEBOOK_ITEM_ACHIEVEMENTS: {
    if (self->ui.achievement_labels[0]) {
      lv_obj_scroll_to_view(self->ui.achievement_labels[0], LV_ANIM_OFF);
    }
    int unlocked = 0;
    for (int i = 0; i < VIRTUAL_PET_ACHIEVEMENT_COUNT; ++i) {
      if (self->achievements[i]) {
        unlocked++;
      }
    }
    vp_notebook_set_status_message(self, "成就进度：%d/%d", unlocked,
                                   VIRTUAL_PET_ACHIEVEMENT_COUNT);
    vp_notebook_set_last_event(self, "手账查看：成就墙");
    break;
  }
  case NOTEBOOK_ITEM_BAG_FOOD:
    vp_notebook_execute_action_from_notebook(self, VIRTUAL_PET_ACTION_FEED);
    return;
  case NOTEBOOK_ITEM_BAG_SOAP:
    vp_notebook_execute_action_from_notebook(self, VIRTUAL_PET_ACTION_CLEAN);
    return;
  case NOTEBOOK_ITEM_BAG_MEDICINE:
    vp_notebook_execute_action_from_notebook(self, VIRTUAL_PET_ACTION_CURE);
    return;
  case NOTEBOOK_ITEM_SCENE:
    vp_scene_cycle_override(self);
    vp_notebook_set_last_event(self, "场景切换：%s", vp_scene_override_name(self));
    vp_notebook_set_status_message(self, "场景模式：%s",
                                   vp_scene_override_name(self));
    virtual_pet_view_update_display(self);
    break;
  case NOTEBOOK_ITEM_BACK:
    virtual_pet_view_toggle_status_page(self);
    return;
  case NOTEBOOK_ITEM_EXIT_GAME:
    page_back();
    return;
  default:
    break;
  }

  vp_notebook_update_stats_display(self);
}
