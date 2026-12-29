#include "statusbar.h"
#include "../../app_i18n.h"
#include "../page.h"

#include "../../resource/colors.h"
#include "../../resource/font/font_awesome_symbols.h"
#include "../../resource/resource_pool.h"
#include "../../system.h"
#include "../../utils/anim_helper/anim_helper.h"
#include "../../utils/page_manager/inc/page_manager.h"
#include <src/core/lv_obj.h>
#include <src/core/lv_obj_pos.h>
#include <src/core/lv_obj_style.h>
#include <src/core/lv_obj_style_gen.h>
#include <src/core/lv_obj_tree.h>
#include <src/draw/lv_draw_rect.h>
#include <src/layouts/flex/lv_flex.h>
#include <src/layouts/lv_layout.h>
#include <src/misc/lv_anim.h>
#include <src/misc/lv_area.h>
#include <src/misc/lv_color.h>
#include <src/misc/lv_style_gen.h>
#include <src/misc/lv_text_private.h>
#include <src/stdlib/lv_mem.h>
#include <src/widgets/image/lv_image.h>
#include <src/widgets/label/lv_label.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

// static lv_style_t style_label;
// static lv_style_t style_icon;
static struct {
  lv_obj_t *cont;

  lv_obj_t *left_cont;
  lv_obj_t *label_left;

  lv_obj_t *center_cont;
  lv_obj_t *label_clock;

  lv_obj_t *right_cont;
  lv_obj_t *battery;
  lv_obj_t *wifi;
  lv_obj_t *signal_4g;

} ui;
// static bool is_last_playing = false;

static bool is_show = false;
static bool is_show_from_floating = false;
static void _statusbar_update(lv_timer_t *timer) {
  /* label_clock */
  if (ui.label_clock == NULL) {
    lv_obj_t *label = lv_label_create(ui.center_cont);
    // lv_obj_add_style(label, &style_label, 0);
    lv_label_set_text(label, "00:00");
    ui.label_clock = label;
  }
  if (true) {
    lv_label_set_text_fmt(ui.label_clock, "%02d:%02d", system_get_time_hour(),
                          system_get_time_minute());
  } else {
    int hour = system_get_time_hour() % 12;
    if (hour == 0) {
      hour = 12;
    }
    lv_label_set_text_fmt(ui.label_clock, "%02d:%02d", hour,
                          system_get_time_minute());
  }
  char *text = lv_label_get_text(ui.label_clock);
  lv_text_attributes_t attr = {
      .text_flags = LV_TEXT_FLAG_NONE,
      .letter_space = lv_obj_get_style_text_letter_space(ui.label_clock, 0),
      .line_space = lv_obj_get_style_text_line_space(ui.label_clock, 0),
      .max_width = LV_HOR_RES};
  int32_t width = lv_text_get_width(
      text, strlen(text), lv_obj_get_style_text_font(ui.label_clock, 0), &attr);
  lv_obj_set_width(ui.center_cont, width);

  /* battery */
  if (ui.battery == NULL) {
    ui.battery = lv_label_create(ui.right_cont);
    // lv_obj_add_style(ui.battery, &style_icon, 0);
  }
  lv_obj_set_style_text_font(ui.battery, system_get_icon_font(), 0);
  if (system_has_battery()) {
    if (system_is_charging()) {
      lv_label_set_text(ui.battery, FONT_AWESOME_BATTERY_BOLT);
    } else {
      int level = system_get_battery_level();
      const char *levels[] = {
          FONT_AWESOME_BATTERY_EMPTY, FONT_AWESOME_BATTERY_QUARTER,
          FONT_AWESOME_BATTERY_HALF,     FONT_AWESOME_BATTERY_THREE_QUARTERS,
          FONT_AWESOME_BATTERY_FULL,  FONT_AWESOME_BATTERY_FULL};
      lv_label_set_text(ui.battery, levels[level / 20]);
    }
  } else {
    lv_label_set_text(ui.battery, FONT_AWESOME_BATTERY_SLASH);
  }

  /* wifi */
  bool wifi_onoff = system_get_wifi_onoff();
  // if (system_get_is_connected()) {
  //   wifi_onoff = true; // 当联网时，wifi先显示开
  //   wifi_level = 3;
  // } else {
  //   wifi_onoff = false; // 当未联网时，wifi先显示关
  //   wifi_level = 0;
  // }
  if (system_get_wifi_onoff()) {
    int wifi_level = system_get_wifi_signal_level();
    if (ui.wifi == NULL) {
      ui.wifi = lv_label_create(ui.right_cont);
      // lv_obj_add_style(ui.wifi, &style_icon, 0);
    }
    lv_obj_set_style_text_font(ui.wifi, system_get_icon_font(), 0);
    if (wifi_level <= 0) {
      lv_label_set_text(ui.wifi, FONT_AWESOME_WIFI_WEAK);
    } else if (wifi_level == 1) {
      lv_label_set_text(ui.wifi, FONT_AWESOME_WIFI_WEAK);
    } else if (wifi_level == 2) {
      lv_label_set_text(ui.wifi, FONT_AWESOME_WIFI_FAIR);
    } else if (wifi_level == 3) {
      lv_label_set_text(ui.wifi, FONT_AWESOME_WIFI);
    }
  } else {
    if (ui.wifi != NULL) {
      lv_obj_delete(ui.wifi);
      ui.wifi = NULL;
    }
  }

  if (system_get_4g_onoff()) {
    if (ui.signal_4g == NULL) {
      ui.signal_4g = lv_label_create(ui.right_cont);
      // lv_obj_add_style(ui.signal_4g, &style_icon, 0);
      lv_obj_set_style_pad_bottom(ui.signal_4g, 4, 0);
    }
    lv_obj_set_style_text_font(ui.signal_4g, system_get_icon_font(), 0);
    int signal_4g_level = system_get_4g_signal_level();
    if (signal_4g_level == 0) {
      lv_label_set_text(ui.signal_4g, FONT_AWESOME_SIGNAL_WEAK);
    } else if (signal_4g_level == 1) {
      lv_label_set_text(ui.signal_4g, FONT_AWESOME_SIGNAL_FAIR);
    } else if (signal_4g_level == 2) {
      lv_label_set_text(ui.signal_4g, FONT_AWESOME_SIGNAL_GOOD);
    } else if (signal_4g_level == 3) {
      lv_label_set_text(ui.signal_4g, FONT_AWESOME_SIGNAL_STRONG);
    } else if (signal_4g_level == 4) {
      lv_label_set_text(ui.signal_4g, FONT_AWESOME_SIGNAL);
    } else if (signal_4g_level == -1) {
      lv_label_set_text(ui.signal_4g, FONT_AWESOME_SIGNAL_OFF);
    }
  } else {
    if (ui.signal_4g != NULL) {
      lv_obj_delete(ui.signal_4g);
      ui.signal_4g = NULL;
    }
  }

  /* left_label */
  if (ui.label_left == NULL) {
    ui.label_left = lv_label_create(ui.left_cont);
    // lv_obj_add_style(ui.label_left, &style_label, 0);
    lv_label_set_long_mode(ui.label_left, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(ui.label_left, "");
    lv_obj_set_flex_grow(ui.label_left, 1);
  }
  // if (system_music_is_playing() && is_last_playing == false) {
  //   if (strcmp(lv_label_get_text(ui.label_left),
  //              system_music_get_current_name()) != 0) {
  //     lv_label_set_text_fmt(ui.label_left, "正在播放:%s",
  //                           system_music_get_current_name());
  //   }
  //   is_last_playing = true;
  // } else if (system_music_is_playing() == false && is_last_playing == true) {
  //   lv_label_set_text(ui.label_left, "");
  //   is_last_playing = false;
  // }
  // if (system_music_is_playing() == false) {
  //   is_last_playing = false;
  // }

  if (system_music_is_playing()) {
    // 在播放中
    // 只有与当前播放的歌名不一致时才更新
    if (strcmp(lv_label_get_text(ui.label_left),
               system_music_get_current_name()) != 0) {
      lv_label_set_text_fmt(ui.label_left,
                            app_i18n_text(APP_I18N_STATUS_NOW_PLAYING),
                            system_music_get_current_name());
    }
  } else {
    // 不在播放
    // 只有与当前播放的歌名一致时才清空
    const char *text = lv_label_get_text(ui.label_left);
    if (text != NULL && text[0] != 0) {
      char current_music_buf[256] = {0};
      snprintf(current_music_buf, sizeof(current_music_buf),
              app_i18n_text(APP_I18N_STATUS_NOW_PLAYING),
              system_music_get_current_name());
      if (strcmp(text, current_music_buf) == 0) {
        lv_label_set_text(ui.label_left, "");
      }
    }
  }
}

static void _statusbar_style_init(lv_obj_t *cont) {
  lv_obj_set_style_bg_opa(cont, 0, 0);
  lv_obj_set_style_border_width(cont, 0, 0);
  lv_obj_set_style_transform_rotation(cont, 0, 0);
  lv_obj_set_style_pad_all(cont, 0, 0);
}

void statusbar_set_style(uint8_t style) {
  lv_obj_t *cont = ui.cont;
  switch (style) {
  case 0:
    lv_obj_add_state(cont, LV_STATE_DEFAULT);
    lv_obj_clear_state(cont, LV_STATE_USER_1);
    break;
  case 1:
    lv_obj_add_state(cont, LV_STATE_USER_1);
    break;
  default:
    break;
  }
}

static void statusbar_on_page_change_cb(const char *last_page_name,
                                        const char *current_page_name,
                                        void *user_data) {
  statusbar_refresh_theme(current_page_name);
}

lv_obj_t *statusbar_create(lv_obj_t *par) {
  lv_obj_t *cont = lv_obj_create(par);

  /* cont */
  lv_obj_set_size(cont, LV_HOR_RES, STATUS_BAR_HEIGHT);
  lv_obj_set_y(cont, -STATUS_BAR_HEIGHT);
  lv_obj_remove_flag(cont, LV_OBJ_FLAG_SCROLLABLE);
  _statusbar_style_init(cont);
  lv_obj_set_style_layout(cont, LV_LAYOUT_FLEX, 0);
  lv_obj_set_style_flex_flow(cont, LV_FLEX_FLOW_ROW, 0);
  lv_obj_set_style_pad_left(cont, 30, 0);
  lv_obj_set_style_pad_right(cont, 30, 0);
  ui.cont = cont;

  /* style label */
  // lv_style_init(&style_label);
  // lv_style_set_text_font(&style_label,
  //                        system_get_text_font());
  // lv_style_set_text_color(&style_label, lv_color_white());
  // lv_style_init(&style_icon);
  // lv_style_set_align(&style_icon, LV_ALIGN_CENTER);
  // lv_style_set_text_align(&style_icon, LV_TEXT_ALIGN_CENTER);
  // lv_style_set_text_font(&style_icon, system_get_icon_font());

  /* left cont */
  lv_obj_t *left_cont = lv_obj_create(cont);
  lv_obj_set_style_bg_opa(left_cont, 0, 0);
  lv_obj_set_style_border_width(left_cont, 0, 0);
  lv_obj_set_style_radius(left_cont, 0, 0);
  lv_obj_remove_flag(left_cont, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_height(left_cont, STATUS_BAR_HEIGHT);
  lv_obj_set_layout(left_cont, LV_LAYOUT_FLEX);
  lv_obj_set_flex_flow(left_cont, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(left_cont, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER);
  lv_obj_set_flex_grow(left_cont, 2);
  // lv_obj_set_style_pad_gap(left_cont, 8, 0);
  // lv_obj_set_style_pad_left(left_cont, 8, 0);
  ui.left_cont = left_cont;

  /* center cont */
  lv_obj_t *center_cont = lv_obj_create(cont);
  lv_obj_center(center_cont);
  lv_obj_set_style_bg_opa(center_cont, 0, 0);
  lv_obj_set_style_border_width(center_cont, 0, 0);
  lv_obj_set_style_radius(center_cont, 0, 0);
  lv_obj_remove_flag(center_cont, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_height(center_cont, STATUS_BAR_HEIGHT);
  lv_obj_set_layout(center_cont, LV_LAYOUT_FLEX);
  lv_obj_set_flex_flow(center_cont, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(center_cont, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER);
  // lv_obj_set_flex_grow(center_cont, 0);
  // lv_obj_set_width(center_cont, LV_SIZE_CONTENT);
  // lv_obj_set_style_pad_gap(center_cont, 8, 0);
  // lv_obj_set_style_pad_right(center_cont, 8, 0);
  // lv_obj_set_style_pad_left(center_cont, 8, 0);
  ui.center_cont = center_cont;

  /* rigth cont*/
  lv_obj_t *right_cont = lv_obj_create(cont);
  lv_obj_set_style_bg_opa(right_cont, 0, 0);
  lv_obj_set_style_border_width(right_cont, 0, 0);
  lv_obj_set_style_radius(right_cont, 0, 0);
  lv_obj_remove_flag(right_cont, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_height(right_cont, STATUS_BAR_HEIGHT);
  lv_obj_set_layout(right_cont, LV_LAYOUT_FLEX);
  lv_obj_set_flex_flow(right_cont, LV_FLEX_FLOW_ROW_REVERSE);
  lv_obj_set_flex_align(right_cont, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER);
  lv_obj_set_flex_grow(right_cont, 2);
  // lv_obj_set_style_pad_gap(right_cont, 6, 0);
  // lv_obj_set_style_pad_right(right_cont, 8, 0);
  ui.right_cont = right_cont;

  statusbar_set_style(0);

  lv_timer_t *timer = lv_timer_create(_statusbar_update, 1000, NULL);
  lv_timer_ready(timer);

  page_register_page_change_cb(statusbar_on_page_change_cb, NULL);

  return ui.cont;
}

void statusbar_appear(bool en) {
  uint32_t y;
  is_show = en;
  // 如果floating正在显示，则无论en是什么值都要显示
  if (is_show_from_floating) {
    y = 0;
  } else {
    // 只有floating不再显示了，en才有效
    y = en ? 0 : -STATUS_BAR_HEIGHT;
  }
  lv_obj_set_y(ui.cont, y);
}

void statusbar_appear_from_floating(bool en) {
  uint32_t y;
  is_show_from_floating = en;
  // 如果floating正在显示，则无论is_show是什么值都要显示
  if (en) {
    y = 0;
  } else {
    // floating不再显示了，恢复is_show
    y = is_show ? 0 : -STATUS_BAR_HEIGHT;
  }
  lv_obj_set_y(ui.cont, y);
}

bool statusbar_is_show() {
  if (ui.cont == NULL) {
    return false;
  }
  return lv_obj_get_y(ui.cont) == 0;
}

void statusbar_set_left_text(const char *text) {
  if (ui.label_left == NULL) {
    return;
  }
  lv_label_set_text(ui.label_left, text);
  // if (system_music_is_playing() == false) {
  //   is_last_playing = false;
  // }
}
void statusbar_set_left_text_fmt(const char *text, ...) {
  if (ui.label_left == NULL) {
    return;
  }
  va_list args;
  va_start(args, text);
  const char *text_fmt = lv_text_set_text_vfmt(text, args);
  lv_label_set_text(ui.label_left, text_fmt);
  lv_free((void *)text_fmt);
  va_end(args);
  // if (system_music_is_playing() == false) {
  //   is_last_playing = false;
  // }
}

const char *statusbar_get_left_text() {
  if (ui.label_left == NULL) {
    return NULL;
  }
  return lv_label_get_text(ui.label_left);
}

void statusbar_refresh_theme(const char* current_page_name) {
  lv_obj_t *label_left = ui.label_left;
  lv_obj_t *label_clock = ui.label_clock;
  lv_obj_t *wifi = ui.wifi;
  lv_obj_t *signal_4g = ui.signal_4g;
  lv_obj_t *battery = ui.battery;

  // 在ai_chat_text页面，使用自定义的主题。在其他页面使用默认的主题。
  if (current_page_name != NULL &&
      strcmp(current_page_name, "ai_chat_text") == 0) {
    if (label_left != NULL) {
      lv_obj_set_style_text_color(label_left, system_get_text_color(), 0);
    }
    if (label_clock != NULL) {
      lv_obj_set_style_text_color(label_clock, system_get_text_color(), 0);
    }
    if (wifi != NULL) {
      lv_obj_set_style_text_color(wifi, system_get_text_color(), 0);
    }
    if (signal_4g != NULL) {
      lv_obj_set_style_text_color(signal_4g, system_get_text_color(), 0);
    }
    if (battery != NULL) {
      lv_obj_set_style_text_color(battery, system_get_text_color(), 0);
    }
  } else {
    lv_obj_t *test_label = lv_label_create(lv_screen_active());
    lv_color_t color = lv_obj_get_style_text_color(test_label, 0);
    lv_obj_delete(test_label);
    if (label_left != NULL) {
      lv_obj_set_style_text_color(label_left, color, 0);
    }
    if (label_clock != NULL) {
      lv_obj_set_style_text_color(label_clock, color, 0);
    }
    if (wifi != NULL) {
      lv_obj_set_style_text_color(wifi, color, 0);
    }
    if (signal_4g != NULL) {
      lv_obj_set_style_text_color(signal_4g, color, 0);
    }
    if (battery != NULL) {
      lv_obj_set_style_text_color(battery, color, 0);
    }
  }
}
