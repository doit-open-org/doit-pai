#include "settings_view.h"
#include "../../app_i18n.h"
#include "../../page/page.h"
#include "../../resource/resource_pool.h"
#include "../../utils/anim_helper/anim_helper.h"
#include "../statusbar/statusbar.h"
#include "../style_utils.h"
#include "../volume_bar/volume_bar.h"
#include "settings.h"
#ifdef CONFIG_APP_ENABLE_GAMES
#include "../../anti_addiction.h"
#endif
#include <src/core/lv_obj.h>
#include <src/layouts/flex/lv_flex.h>
#include <src/misc/lv_area.h>
#include <src/widgets/label/lv_label.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  lv_color_t bg_primary;
  lv_color_t bg_secondary;
  lv_color_t bg_elevated;
  lv_color_t text_primary;
  lv_color_t text_secondary;
  lv_color_t accent_color;
  lv_color_t focus_color;
  lv_color_t card_normal;
  lv_color_t card_selected;
  lv_color_t menu_bg;
} settings_theme_colors_t;

static settings_theme_colors_t *current_theme;
static settings_theme_colors_t theme_dark;
static settings_theme_colors_t theme_light;

static bool get_theme_is_dark(void) {
  lv_obj_t *test_label = lv_label_create(lv_screen_active());
  lv_color_t text_color = lv_obj_get_style_text_color(test_label, 0);
  lv_obj_delete(test_label);

  uint8_t brightness = lv_color_brightness(text_color);
  return brightness > 128;
}

static void init_theme_colors(void) {
  theme_light.bg_primary = lv_color_hex(0xFFFFFF);
  theme_light.bg_secondary = lv_color_hex(0xF5F5F5);
  theme_light.bg_elevated = lv_color_hex(0xEEEEEE);
  theme_light.text_primary = lv_color_hex(0x000000);
  theme_light.text_secondary = lv_color_hex(0x666666);
  theme_light.focus_color = lv_color_hex(0x2196F3);
  theme_light.card_normal = lv_color_hex(0xE0E0E0);
  theme_light.card_selected = lv_color_hex(0x2196F3);
  theme_light.menu_bg = lv_color_hex(0xF0F0F0);
  theme_light.accent_color = lv_color_hex(0xFF9800);
  theme_dark.bg_primary = lv_color_hex(0x121212);
  theme_dark.bg_secondary = lv_color_hex(0x1E1E1E);
  theme_dark.bg_elevated = lv_color_hex(0x2C2C2C);
  theme_dark.text_primary = lv_color_hex(0xFFFFFF);
  theme_dark.text_secondary = lv_color_hex(0xB0B0B0);
  theme_dark.focus_color = lv_color_hex(0x64B5F6);
  theme_dark.card_normal = lv_color_hex(0x333333);
  theme_dark.card_selected = lv_color_hex(0x64B5F6);
  theme_dark.menu_bg = lv_color_hex(0x1A1A1A);
  theme_dark.accent_color = lv_color_hex(0xFF9800);
}

static lv_obj_t *create_menu_panel(lv_obj_t *parent) {
  lv_obj_t *panel = lv_obj_create(parent);
  lv_obj_set_size(panel, LV_PCT(100), LV_PCT(100));
  lv_obj_set_pos(panel, 0, 0);
  lv_obj_set_style_bg_color(panel, current_theme->bg_primary, 0);
  lv_obj_set_style_border_width(panel, 0, 0);
  lv_obj_set_style_pad_all(panel, 8, 0);
  lv_obj_set_flex_flow(panel, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(panel, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(panel, 8, 0);
  lv_obj_set_style_pad_top(panel, 0, 0);
  lv_obj_set_scroll_snap_y(panel, LV_SCROLL_SNAP_NONE);
  lv_obj_add_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
  return panel;
}

static void create_menu_button(lv_obj_t *parent, const char *text, int padding,
                               lv_obj_t **out_btn, lv_obj_t **out_label) {
  lv_obj_t *btn = lv_button_create(parent);
  lv_obj_set_size(btn, LV_PCT(100), 64);
  lv_obj_set_style_radius(btn, 16, 0);
  lv_obj_set_style_pad_all(btn, padding, 0);
  lv_obj_set_style_bg_color(btn, current_theme->bg_elevated, 0);
  lv_obj_t *label = lv_label_create(btn);
  lv_label_set_text(label, text);
  lv_obj_set_style_text_font(label, system_get_text_font(), 0);
  lv_obj_set_style_text_color(label, current_theme->text_primary, 0);
  lv_obj_align(label, LV_ALIGN_LEFT_MID, 16, 0);
  if (out_btn)
    *out_btn = btn;
  if (out_label)
    *out_label = label;
}

static void update_item_focus(lv_obj_t **items, lv_obj_t **labels, int count,
                              int selected_index) {
  settings_theme_colors_t *theme = current_theme;
  for (int i = 0; i < count; i++) {
    if (!items[i])
      continue;
    if (i == selected_index) {
      lv_obj_set_style_bg_color(items[i], theme->focus_color, 0);
      if (labels[i]) {
        lv_obj_set_style_text_color(labels[i], lv_color_white(), 0);
      }
      lv_obj_scroll_to_view(items[i], LV_ANIM_ON);
    } else {
      lv_obj_set_style_bg_color(items[i], theme->bg_elevated, 0);
      if (labels[i]) {
        lv_obj_set_style_text_color(labels[i], theme->text_primary, 0);
      }
    }
  }
}

static const char *format_time_text(int seconds, const char *never_text) {
  if (seconds == 0)
    return never_text;
  if (seconds == 10)
    return app_i18n_text(APP_I18N_SETTINGS_10_SECONDS);
  if (seconds == 30)
    return app_i18n_text(APP_I18N_SETTINGS_30_SECONDS);
  if (seconds == 60)
    return app_i18n_text(APP_I18N_SETTINGS_1_MINUTE);
  if (seconds == 300)
    return app_i18n_text(APP_I18N_SETTINGS_5_MINUTES);
  if (seconds == 600)
    return app_i18n_text(APP_I18N_SETTINGS_10_MINUTES);
  if (seconds == 1800)
    return app_i18n_text(APP_I18N_SETTINGS_30_MINUTES);
  if (seconds == 3600)
    return app_i18n_text(APP_I18N_SETTINGS_1_HOUR);
  if (seconds == 5400)
    return app_i18n_text(APP_I18N_SETTINGS_1_5_HOURS);
  return "";
}

static void create_selection_list_item(lv_obj_t *parent, const char *text,
                                       lv_obj_t **out_btn,
                                       lv_obj_t **out_label) {
  lv_obj_t *btn = lv_button_create(parent);
  lv_obj_set_size(btn, LV_PCT(100), 56);
  lv_obj_set_style_radius(btn, 12, 0);
  lv_obj_set_style_pad_all(btn, 12, 0);
  lv_obj_set_style_bg_color(btn, current_theme->bg_elevated, 0);
  lv_obj_t *label = lv_label_create(btn);
  lv_label_set_text(label, text);
  lv_obj_set_style_text_font(label, system_get_text_font(), 0);
  lv_obj_set_style_text_color(label, current_theme->text_primary, 0);
  lv_obj_center(label);
  if (out_btn)
    *out_btn = btn;
  if (out_label)
    *out_label = label;
}

static lv_obj_t *create_styled_label(const char *text, lv_color_t color) {
  lv_obj_t *label = lv_label_create(lv_scr_act());
  lv_label_set_text(label, text);
  lv_obj_set_style_text_font(label, system_get_text_font(), 0);
  lv_obj_set_style_text_color(label, color, 0);
  return label;
}

settings_view_t *settings_view_create(lv_obj_t *root) {
  init_theme_colors();
  bool is_dark = get_theme_is_dark();
  current_theme = is_dark ? &theme_dark : &theme_light;
  style_utils_set_root_style(root);
  settings_view_t *view = calloc(1, sizeof(settings_view_t));
  view->view_mode = SETTINGS_VIEW_MODE_MAIN;
  view->selected_main_item = SETTINGS_MENU_NETWORK;
  view->selected_network_item = NETWORK_MENU_MODE;
  view->selected_display_item = DISPLAY_MENU_SCREEN_OFF;
  view->is_wifi_mode = system_get_network_mode() == NETWORK_MODE_WIFI;
  view->gnss_available = false;
  view->screen_off_time_seconds = system_get_screen_off_time_seconds();
  view->screen_dim_time_seconds = system_get_screen_dim_time_seconds();
  view->brightness = system_get_brightness();
  view->auto_power_off_time_seconds = system_get_auto_power_off_time_seconds();
  lv_obj_t *cont = lv_obj_create(root);
  style_utils_set_main_cont_style(cont);
  lv_obj_set_style_pad_all(cont, 0, 0);
  lv_obj_set_style_pad_top(cont, STATUS_BAR_HEIGHT, 0);
  // lv_obj_add_flag(cont, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.cont = cont;
  lv_obj_t *menu_container = lv_obj_create(cont);
  lv_obj_set_size(menu_container, LV_PCT(100), LV_PCT(100));
  // lv_obj_set_pos(menu_container, 0, 40);
  lv_obj_set_style_pad_all(menu_container, 8, 0);
  lv_obj_set_style_pad_row(menu_container, 8, 0);
  lv_obj_set_style_pad_top(menu_container, 0, 0);
  lv_obj_set_flex_flow(menu_container, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(menu_container, LV_FLEX_ALIGN_START,
                        LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_bg_opa(menu_container, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(menu_container, 0, 0);
  // lv_obj_clear_flag(menu_container, LV_OBJ_FLAG_SCROLLABLE);
  const char *menu_labels[] = {
      app_i18n_text(APP_I18N_SETTINGS_NETWORK),
      "GNSS",
      app_i18n_text(APP_I18N_SETTINGS_VOLUME),
      app_i18n_text(APP_I18N_SETTINGS_DISPLAY),
#ifdef CONFIG_APP_ENABLE_GAMES
      app_i18n_text(APP_I18N_SETTINGS_APP),
#endif
      app_i18n_text(APP_I18N_SETTINGS_ABOUT)};
  const char *menu_icons[] = {
      LV_SYMBOL_WIFI, LV_SYMBOL_GPS, LV_SYMBOL_VOLUME_MAX, LV_SYMBOL_IMAGE,
#ifdef CONFIG_APP_ENABLE_GAMES
      LV_SYMBOL_HOME,
#endif
      LV_SYMBOL_SETTINGS};
  for (int i = 0; i < SETTINGS_MENU_ITEM_COUNT; i++) {
    lv_obj_t *btn = lv_button_create(menu_container);
    lv_obj_set_size(btn, LV_PCT(100), 72);
    lv_obj_set_style_radius(btn, 16, 0);
    lv_obj_set_style_border_width(btn, 0, 0);
    lv_obj_set_style_bg_color(btn, current_theme->bg_elevated, 0);
    lv_obj_set_style_shadow_width(btn, 6, 0);
    lv_obj_set_style_shadow_color(btn, current_theme->card_normal, 0);
    lv_obj_set_style_shadow_opa(btn, LV_OPA_40, 0);
    lv_obj_set_style_shadow_offset_y(btn, 3, 0);
    view->ui.menu_buttons[i] = btn;
    lv_obj_t *icon = lv_label_create(btn);
    lv_label_set_text(icon, menu_icons[i]);
    lv_obj_set_style_text_font(icon, system_get_icon_font(), 0);
    lv_obj_set_style_text_color(icon, current_theme->text_secondary, 0);
    lv_obj_align(icon, LV_ALIGN_LEFT_MID, 24, 0);
    lv_obj_t *label = lv_label_create(btn);
    lv_label_set_text(label, menu_labels[i]);
    lv_obj_set_style_text_font(label, system_get_text_font(), 0);
    lv_obj_set_style_text_color(label, current_theme->text_primary, 0);
    lv_obj_align(label, LV_ALIGN_LEFT_MID, 72, 0);
    view->ui.menu_labels[i] = label;
  }

  view->ui.network_menu_panel = NULL;
  view->ui.network_title = NULL;
  view->ui.display_menu_panel = NULL;
  view->ui.display_title = NULL;
  view->ui.volume_panel = NULL;
  view->ui.volume_slider = NULL;
  view->ui.volume_label = NULL;
  view->ui.brightness_panel = NULL;
  view->ui.brightness_slider = NULL;
  view->ui.brightness_label = NULL;
  view->ui.about_panel = NULL;
  view->ui.about_title = NULL;
  view->ui.about_info_container = NULL;
  view->ui.about_firmware_label = NULL;
  view->ui.about_version_label = NULL;
  view->ui.about_iccid_label = NULL;
  for (int i = 0; i < SETTINGS_ABOUT_MENU_ITEM_COUNT; i++) {
    view->ui.about_menu_items[i] = NULL;
    view->ui.about_menu_labels[i] = NULL;
  }
  view->ui.selection_list_panel = NULL;
  view->ui.selection_list_title = NULL;
  view->ui.app_menu_panel = NULL;
  view->ui.app_title = NULL;
  for (int i = 0; i < SETTINGS_APP_MENU_ITEM_COUNT; i++) {
    view->ui.app_menu_items[i] = NULL;
    view->ui.app_menu_labels[i] = NULL;
  }
  settings_view_update_focus(view);
  return view;
}

void settings_view_delete(settings_view_t *self) {
  if (self->volume_timer) {
    lv_timer_delete(self->volume_timer);
  }
  free(self);
}

void settings_view_refresh_theme(settings_view_t *view) {
  if (!view)
    return;
  init_theme_colors();
  bool is_dark = get_theme_is_dark();
  current_theme = is_dark ? &theme_dark : &theme_light;
  settings_view_update_focus(view);
}

void settings_view_update_focus(settings_view_t *view) {
  settings_theme_colors_t *theme = current_theme;
  for (int i = 0; i < SETTINGS_MENU_ITEM_COUNT; i++) {
    if (i == view->selected_main_item) {
      lv_obj_set_style_bg_color(view->ui.menu_buttons[i], theme->focus_color,
                                0);
      lv_obj_set_style_text_color(view->ui.menu_labels[i], lv_color_white(), 0);
      lv_obj_scroll_to_view(view->ui.menu_buttons[i], LV_ANIM_ON);
    } else {
      lv_obj_set_style_bg_color(view->ui.menu_buttons[i], theme->bg_elevated,
                                0);
      lv_obj_set_style_text_color(view->ui.menu_labels[i], theme->text_primary,
                                  0);
    }
  }
}

void settings_view_set_gnss_available(settings_view_t *view, bool available) {
  if (!view)
    return;
  view->gnss_available = available;
  if (available) {
    lv_obj_remove_flag(view->ui.menu_buttons[SETTINGS_MENU_GNSS],
                       LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_add_flag(view->ui.menu_buttons[SETTINGS_MENU_GNSS],
                    LV_OBJ_FLAG_HIDDEN);
    if (view->selected_main_item == SETTINGS_MENU_GNSS) {
      view->selected_main_item = SETTINGS_MENU_NETWORK;
    }
  }
  settings_view_update_focus(view);
}

static settings_menu_item_t next_main_item(const settings_view_t *view,
                                           int direction) {
  int index = view->selected_main_item;
  do {
    index = (index + direction + SETTINGS_MENU_COUNT) % SETTINGS_MENU_COUNT;
  } while (index == SETTINGS_MENU_GNSS && !view->gnss_available);
  return (settings_menu_item_t)index;
}

void settings_view_main_menu_up(settings_view_t *view) {
  if (!view || view->view_mode != SETTINGS_VIEW_MODE_MAIN)
    return;
  view->selected_main_item = next_main_item(view, -1);
  settings_view_update_focus(view);
}

void settings_view_main_menu_down(settings_view_t *view) {
  if (!view || view->view_mode != SETTINGS_VIEW_MODE_MAIN)
    return;
  view->selected_main_item = next_main_item(view, 1);
  settings_view_update_focus(view);
}

void settings_view_main_menu_select(settings_view_t *view) {
  if (!view || view->view_mode != SETTINGS_VIEW_MODE_MAIN)
    return;
  switch (view->selected_main_item) {
  case SETTINGS_MENU_NETWORK:
    settings_view_open_network_menu(view);
    break;
  case SETTINGS_MENU_GNSS:
    if (view->gnss_available) {
      page_start("gnss");
    }
    break;
  case SETTINGS_MENU_VOLUME:
    settings_view_open_volume_menu(view);
    break;
  case SETTINGS_MENU_DISPLAY:
    settings_view_open_display_menu(view);
    break;
#ifdef CONFIG_APP_ENABLE_GAMES
  case SETTINGS_MENU_APP_SETTINGS:
    settings_view_open_app_menu(view);
    break;
#endif
  case SETTINGS_MENU_ABOUT:
    settings_view_open_about(view);
    break;
  default:
    break;
  }
}

void settings_view_open_network_menu(settings_view_t *view) {
  if (!view || view->view_mode != SETTINGS_VIEW_MODE_MAIN)
    return;
  view->view_mode = SETTINGS_VIEW_MODE_NETWORK_MENU;
  view->selected_network_item = NETWORK_MENU_MODE;

  lv_obj_t *network_panel = lv_obj_create(view->ui.cont);
  lv_obj_set_size(network_panel, LV_PCT(100), LV_PCT(100));
  lv_obj_set_pos(network_panel, 0, 0);
  lv_obj_set_style_bg_color(network_panel, current_theme->bg_primary, 0);
  lv_obj_set_style_border_width(network_panel, 0, 0);
  lv_obj_set_style_pad_all(network_panel, 0, 0);
  lv_obj_set_flex_flow(network_panel, LV_FLEX_FLOW_COLUMN);
  view->ui.network_menu_panel = network_panel;

  lv_obj_t *title_container = lv_obj_create(network_panel);
  lv_obj_set_size(title_container, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_style_bg_color(title_container, current_theme->bg_primary, 0);
  lv_obj_set_style_border_width(title_container, 0, 0);
  lv_obj_set_style_pad_all(title_container, 0, 0);
  lv_obj_move_foreground(title_container);

  lv_obj_t *title = lv_label_create(title_container);
  lv_label_set_text(title, app_i18n_text(APP_I18N_SETTINGS_NETWORK));
  lv_obj_set_style_text_font(title, system_get_text_font(), 0);
  lv_obj_set_style_text_color(title, current_theme->text_primary, 0);
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 0);
  lv_obj_set_width(title, LV_PCT(100));
  lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
  view->ui.network_title = title;

  lv_obj_t *content_container = lv_obj_create(network_panel);
  lv_obj_set_width(content_container, LV_PCT(100));
  lv_obj_set_style_bg_color(content_container, current_theme->bg_primary, 0);
  lv_obj_set_style_border_width(content_container, 0, 0);
  lv_obj_set_style_pad_all(content_container, 8, 0);
  lv_obj_set_style_pad_top(content_container, 0, 0);
  lv_obj_set_flex_flow(content_container, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(content_container, LV_FLEX_ALIGN_START,
                        LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_flex_grow(content_container, 1);
  lv_obj_set_style_pad_row(content_container, 8, 0);
  lv_obj_set_scroll_snap_y(content_container, LV_SCROLL_SNAP_NONE);
  lv_obj_add_flag(content_container, LV_OBJ_FLAG_SCROLLABLE);

  for (int i = 0; i < SETTINGS_NETWORK_MENU_ITEM_COUNT; i++) {
    view->ui.network_menu_items[i] = NULL;
    view->ui.network_menu_labels[i] = NULL;
  }

  const char *mode_text = view->is_wifi_mode ? "WiFi" : "4G";
  char mode_buf[32];
  snprintf(mode_buf, sizeof(mode_buf), "%s: %s",
           app_i18n_text(APP_I18N_SETTINGS_NETWORK_MODE), mode_text);
  lv_obj_t *mode_btn = lv_button_create(content_container);
  lv_obj_set_size(mode_btn, LV_PCT(100), 64);
  lv_obj_set_style_radius(mode_btn, 16, 0);
  lv_obj_set_style_pad_all(mode_btn, 16, 0);
  lv_obj_set_style_bg_color(mode_btn, current_theme->bg_elevated, 0);
  lv_obj_t *mode_label = lv_label_create(mode_btn);
  lv_label_set_text(mode_label, mode_buf);
  lv_obj_set_style_text_font(mode_label, system_get_text_font(), 0);
  lv_obj_set_style_text_color(mode_label, current_theme->text_primary, 0);
  lv_obj_align(mode_label, LV_ALIGN_LEFT_MID, 16, 0);
  view->ui.network_menu_items[0] = mode_btn;
  view->ui.network_menu_labels[0] = mode_label;

  if (view->is_wifi_mode) {
    lv_obj_t *wifi_btn = lv_button_create(content_container);
    lv_obj_set_size(wifi_btn, LV_PCT(100), 64);
    lv_obj_set_style_radius(wifi_btn, 16, 0);
    lv_obj_set_style_pad_all(wifi_btn, 16, 0);
    lv_obj_set_style_bg_color(wifi_btn, current_theme->bg_elevated, 0);
    lv_obj_t *wifi_label = lv_label_create(wifi_btn);
    lv_label_set_text(wifi_label, app_i18n_text(APP_I18N_SETTINGS_WIFI_CONFIG));
    lv_obj_set_style_text_font(wifi_label, system_get_text_font(), 0);
    lv_obj_set_style_text_color(wifi_label, current_theme->text_primary, 0);
    lv_obj_align(wifi_label, LV_ALIGN_LEFT_MID, 16, 0);
    view->ui.network_menu_items[1] = wifi_btn;
    view->ui.network_menu_labels[1] = wifi_label;
  }

  settings_view_network_menu_select(view);
}

void settings_view_close_network_menu(settings_view_t *view) {
  if (!view || view->view_mode != SETTINGS_VIEW_MODE_NETWORK_MENU)
    return;
  view->view_mode = SETTINGS_VIEW_MODE_MAIN;

  if (view->ui.network_menu_panel) {
    lv_obj_delete(view->ui.network_menu_panel);
    view->ui.network_menu_panel = NULL;
  }
  view->ui.network_title = NULL;
  for (int i = 0; i < SETTINGS_NETWORK_MENU_ITEM_COUNT; i++) {
    view->ui.network_menu_items[i] = NULL;
    view->ui.network_menu_labels[i] = NULL;
  }

  settings_view_update_focus(view);
}

void settings_view_update_network_mode_text(settings_view_t *view) {
  if (!view || !view->ui.network_menu_labels[0])
    return;
  const char *mode_text = view->is_wifi_mode ? "WiFi" : "4G";
  char mode_buf[32];
  snprintf(mode_buf, sizeof(mode_buf), "%s: %s",
           app_i18n_text(APP_I18N_SETTINGS_NETWORK_MODE), mode_text);
  lv_label_set_text(view->ui.network_menu_labels[0], mode_buf);

  lv_obj_t *content_container =
      lv_obj_get_child(view->ui.network_menu_panel, -1);

  if (view->is_wifi_mode) {
    if (!view->ui.network_menu_items[1]) {
      create_menu_button(content_container,
                         app_i18n_text(APP_I18N_SETTINGS_WIFI_CONFIG), 16,
                         &view->ui.network_menu_items[1],
                         &view->ui.network_menu_labels[1]);
    }
    lv_obj_clear_flag(view->ui.network_menu_items[1], LV_OBJ_FLAG_HIDDEN);
  } else {
    if (view->ui.network_menu_items[1]) {
      lv_obj_add_flag(view->ui.network_menu_items[1], LV_OBJ_FLAG_HIDDEN);
    }
  }
  settings_view_network_menu_select(view);
}

void settings_view_network_menu_up(settings_view_t *view) {
  if (!view || view->view_mode != SETTINGS_VIEW_MODE_NETWORK_MENU)
    return;
  int max_item = view->is_wifi_mode ? 1 : 0;
  if ((int)view->selected_network_item > 0) {
    view->selected_network_item--;
  } else {
    view->selected_network_item = (network_menu_item_t)max_item;
  }
  settings_view_network_menu_select(view);
}

void settings_view_network_menu_down(settings_view_t *view) {
  if (!view || view->view_mode != SETTINGS_VIEW_MODE_NETWORK_MENU)
    return;
  int max_item = view->is_wifi_mode ? 1 : 0;
  if ((int)view->selected_network_item < max_item) {
    view->selected_network_item++;
  } else {
    view->selected_network_item = NETWORK_MENU_MODE;
  }
  settings_view_network_menu_select(view);
}

void settings_view_network_menu_select(settings_view_t *view) {
  if (!view || view->view_mode != SETTINGS_VIEW_MODE_NETWORK_MENU)
    return;
  int max_item = view->is_wifi_mode ? 1 : 0;
  update_item_focus(view->ui.network_menu_items, view->ui.network_menu_labels,
                    max_item + 1, view->selected_network_item);
}

void settings_view_open_display_menu(settings_view_t *view) {
  if (!view)
    return;
  if (view->view_mode != SETTINGS_VIEW_MODE_MAIN &&
      view->view_mode != SETTINGS_VIEW_MODE_DISPLAY_MENU)
    return;

  bool is_first_open = (view->view_mode != SETTINGS_VIEW_MODE_DISPLAY_MENU);

  if (is_first_open) {
    lv_obj_t *display_panel = lv_obj_create(view->ui.cont);
    lv_obj_set_size(display_panel, LV_PCT(100), LV_PCT(100));
    lv_obj_set_pos(display_panel, 0, 0);
    lv_obj_set_style_bg_color(display_panel, current_theme->bg_primary, 0);
    lv_obj_set_style_border_width(display_panel, 0, 0);
    lv_obj_set_style_pad_all(display_panel, 0, 0);
    lv_obj_set_flex_flow(display_panel, LV_FLEX_FLOW_COLUMN);
    view->ui.display_menu_panel = display_panel;

    lv_obj_t *title_container = lv_obj_create(display_panel);
    lv_obj_set_size(title_container, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(title_container, current_theme->bg_primary, 0);
    lv_obj_set_style_border_width(title_container, 0, 0);
    lv_obj_set_style_pad_all(title_container, 0, 0);
    lv_obj_move_foreground(title_container);

    lv_obj_t *title = lv_label_create(title_container);
    lv_label_set_text(title, app_i18n_text(APP_I18N_SETTINGS_DISPLAY));
    lv_obj_set_style_text_font(title, system_get_text_font(), 0);
    lv_obj_set_style_text_color(title, current_theme->text_primary, 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_width(title, LV_PCT(100));
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
    view->ui.display_title = title;

    lv_obj_t *content_container = lv_obj_create(display_panel);
    lv_obj_set_width(content_container, LV_PCT(100));
    lv_obj_set_style_bg_color(content_container, current_theme->bg_primary, 0);
    lv_obj_set_style_border_width(content_container, 0, 0);
    lv_obj_set_style_pad_all(content_container, 8, 0);
    lv_obj_set_style_pad_top(content_container, 0, 0);
    lv_obj_set_flex_flow(content_container, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(content_container, LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_flex_grow(content_container, 1);
    lv_obj_set_style_pad_row(content_container, 8, 0);
    lv_obj_set_scroll_snap_y(content_container, LV_SCROLL_SNAP_NONE);
    lv_obj_add_flag(content_container, LV_OBJ_FLAG_SCROLLABLE);
  }

  settings_view_mode_t previous_mode = view->view_mode;
  display_menu_item_t previous_item = view->selected_display_item;
  view->view_mode = SETTINGS_VIEW_MODE_DISPLAY_MENU;
  if (previous_mode != SETTINGS_VIEW_MODE_DISPLAY_MENU) {
    view->selected_display_item = DISPLAY_MENU_BRIGHTNESS;
  } else {
    int max_item = 3;
    if ((int)previous_item > max_item) {
      view->selected_display_item = (display_menu_item_t)max_item;
    } else {
      view->selected_display_item = previous_item;
    }
  }

  lv_obj_t *content_container =
      lv_obj_get_child(view->ui.display_menu_panel, -1);

  for (int i = 0; i < SETTINGS_DISPLAY_MENU_ITEM_COUNT; i++) {
    if (view->ui.display_menu_items[i]) {
      lv_obj_delete(view->ui.display_menu_items[i]);
      view->ui.display_menu_items[i] = NULL;
    }
  }

  char buf[64];
  snprintf(buf, sizeof(buf), "%s: %d%%",
           app_i18n_text(APP_I18N_SETTINGS_BRIGHTNESS), view->brightness);
  create_menu_button(content_container, buf, 8, &view->ui.display_menu_items[0],
                     &view->ui.display_menu_labels[0]);

  snprintf(buf, sizeof(buf), "%s: %s",
           app_i18n_text(APP_I18N_SETTINGS_SCREEN_OFF),
           format_time_text(view->screen_off_time_seconds,
                            app_i18n_text(APP_I18N_SETTINGS_NEVER)));
  create_menu_button(content_container, buf, 8, &view->ui.display_menu_items[1],
                     &view->ui.display_menu_labels[1]);

  snprintf(buf, sizeof(buf), "%s: %s",
           app_i18n_text(APP_I18N_SETTINGS_SCREEN_DIM),
           format_time_text(view->screen_dim_time_seconds,
                            app_i18n_text(APP_I18N_SETTINGS_NEVER)));
  create_menu_button(content_container, buf, 8, &view->ui.display_menu_items[2],
                     &view->ui.display_menu_labels[2]);

  snprintf(buf, sizeof(buf), "%s: %s",
           app_i18n_text(APP_I18N_SETTINGS_POWER_OFF),
           format_time_text(view->auto_power_off_time_seconds,
                            app_i18n_text(APP_I18N_SETTINGS_NEVER)));
  create_menu_button(content_container, buf, 8, &view->ui.display_menu_items[3],
                     &view->ui.display_menu_labels[3]);

  settings_view_display_menu_select(view);
}

void settings_view_close_display_menu(settings_view_t *view) {
  if (!view || view->view_mode != SETTINGS_VIEW_MODE_DISPLAY_MENU)
    return;
  view->view_mode = SETTINGS_VIEW_MODE_MAIN;

  if (view->ui.display_menu_panel) {
    lv_obj_delete(view->ui.display_menu_panel);
    view->ui.display_menu_panel = NULL;
  }
  view->ui.display_title = NULL;
  for (int i = 0; i < SETTINGS_DISPLAY_MENU_ITEM_COUNT; i++) {
    view->ui.display_menu_items[i] = NULL;
    view->ui.display_menu_labels[i] = NULL;
  }

  settings_view_update_focus(view);
}

void settings_view_update_auto_power_off_time_text(settings_view_t *view) {
  if (!view || !view->ui.display_menu_labels[3])
    return;
  char buf[64];
  snprintf(buf, sizeof(buf), "%s: %s",
           app_i18n_text(APP_I18N_SETTINGS_POWER_OFF),
           format_time_text(view->auto_power_off_time_seconds,
                            app_i18n_text(APP_I18N_SETTINGS_NEVER)));
  lv_label_set_text(view->ui.display_menu_labels[3], buf);
}

void settings_view_update_screen_off_text(settings_view_t *view) {
  if (!view || !view->ui.display_menu_labels[1])
    return;
  char buf[64];
  snprintf(buf, sizeof(buf), "%s: %s",
           app_i18n_text(APP_I18N_SETTINGS_SCREEN_OFF),
           format_time_text(view->screen_off_time_seconds,
                            app_i18n_text(APP_I18N_SETTINGS_NEVER)));
  lv_label_set_text(view->ui.display_menu_labels[1], buf);
}

void settings_view_update_screen_dim_text(settings_view_t *view) {
  if (!view || !view->ui.display_menu_labels[2])
    return;
  char buf[64];
  snprintf(buf, sizeof(buf), "%s: %s",
           app_i18n_text(APP_I18N_SETTINGS_SCREEN_DIM),
           format_time_text(view->screen_dim_time_seconds,
                            app_i18n_text(APP_I18N_SETTINGS_NEVER)));
  lv_label_set_text(view->ui.display_menu_labels[2], buf);
}

void settings_view_update_brightness_text(settings_view_t *view) {
  if (!view || !view->ui.display_menu_labels[0])
    return;
  char buf[32];
  snprintf(buf, sizeof(buf), "%s: %d%%",
           app_i18n_text(APP_I18N_SETTINGS_BRIGHTNESS), view->brightness);
  lv_label_set_text(view->ui.display_menu_labels[0], buf);
}

void settings_view_display_menu_up(settings_view_t *view) {
  if (!view || view->view_mode != SETTINGS_VIEW_MODE_DISPLAY_MENU)
    return;
  const int max_item = 3;
  if ((int)view->selected_display_item > 0) {
    view->selected_display_item--;
  } else {
    view->selected_display_item = (display_menu_item_t)max_item;
  }
  settings_view_display_menu_select(view);
}

void settings_view_display_menu_down(settings_view_t *view) {
  if (!view || view->view_mode != SETTINGS_VIEW_MODE_DISPLAY_MENU)
    return;
  const int max_item = 3;
  if ((int)view->selected_display_item < max_item) {
    view->selected_display_item++;
  } else {
    view->selected_display_item = DISPLAY_MENU_BRIGHTNESS;
  }
  settings_view_display_menu_select(view);
}

void settings_view_display_menu_select(settings_view_t *view) {
  if (!view || view->view_mode != SETTINGS_VIEW_MODE_DISPLAY_MENU)
    return;
  update_item_focus(view->ui.display_menu_items, view->ui.display_menu_labels,
                    SETTINGS_DISPLAY_MENU_ITEM_COUNT,
                    view->selected_display_item);
}

void settings_view_show_selection_list(settings_view_t *view, const char *title,
                                       const char **items, int count) {
  if (!view)
    return;
  if (view->view_mode != SETTINGS_VIEW_MODE_DISPLAY_MENU &&
      view->view_mode != SETTINGS_VIEW_MODE_APP_MENU)
    return;
  view->selection_list_parent_mode = view->view_mode;
  view->view_mode = SETTINGS_VIEW_MODE_SELECTION_LIST;
  view->selection_list_item_count = count;
  view->selection_list_selected_index = 0;

  lv_obj_t *selection_list_panel = lv_obj_create(view->ui.cont);
  lv_obj_set_size(selection_list_panel, LV_PCT(100), LV_PCT(100));
  lv_obj_align(selection_list_panel, LV_ALIGN_CENTER, 0, 0);
  lv_obj_set_style_radius(selection_list_panel, 0, 0);
  lv_obj_set_style_border_width(selection_list_panel, 0, 0);
  lv_obj_set_style_pad_all(selection_list_panel, 0, 0);
  lv_obj_set_flex_flow(selection_list_panel, LV_FLEX_FLOW_COLUMN);
  view->ui.selection_list_panel = selection_list_panel;

  lv_obj_t *title_container = lv_obj_create(selection_list_panel);
  lv_obj_set_size(title_container, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_style_bg_color(title_container, current_theme->bg_primary, 0);
  lv_obj_set_style_border_width(title_container, 0, 0);
  lv_obj_set_style_pad_all(title_container, 0, 0);
  lv_obj_move_foreground(title_container);

  lv_obj_t *selection_list_title = lv_label_create(title_container);
  lv_label_set_text(selection_list_title, title);
  lv_obj_set_style_text_font(selection_list_title, system_get_text_font(), 0);
  lv_obj_set_style_text_color(selection_list_title, current_theme->text_primary,
                              0);
  lv_obj_align(selection_list_title, LV_ALIGN_TOP_MID, 0, 0);
  lv_obj_set_width(selection_list_title, LV_PCT(100));
  lv_obj_set_style_text_align(selection_list_title, LV_TEXT_ALIGN_CENTER, 0);
  view->ui.selection_list_title = selection_list_title;

  lv_obj_t *content_container = lv_obj_create(selection_list_panel);
  lv_obj_set_width(content_container, LV_PCT(100));
  lv_obj_set_style_bg_color(content_container, current_theme->bg_primary, 0);
  lv_obj_set_style_border_width(content_container, 0, 0);
  lv_obj_set_style_pad_all(content_container, 8, 0);
  lv_obj_set_style_pad_top(content_container, 0, 0);
  lv_obj_set_flex_flow(content_container, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(content_container, LV_FLEX_ALIGN_START,
                        LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_flex_grow(content_container, 1);
  lv_obj_set_style_pad_row(content_container, 8, 0);
  lv_obj_set_scroll_snap_y(content_container, LV_SCROLL_SNAP_NONE);
  lv_obj_add_flag(content_container, LV_OBJ_FLAG_SCROLLABLE);

  for (int i = 0; i < 10; i++) {
    view->ui.selection_list_items[i] = NULL;
    view->ui.selection_list_labels[i] = NULL;
  }

  for (int i = 0; i < count; i++) {
    create_selection_list_item(content_container, items[i],
                               &view->ui.selection_list_items[i],
                               &view->ui.selection_list_labels[i]);
  }
  settings_view_selection_list_select(view, 0);
}

void settings_view_hide_selection_list(settings_view_t *view) {
  if (!view || view->view_mode != SETTINGS_VIEW_MODE_SELECTION_LIST)
    return;
  view->view_mode = view->selection_list_parent_mode;

  if (view->ui.selection_list_panel) {
    lv_obj_delete(view->ui.selection_list_panel);
    view->ui.selection_list_panel = NULL;
  }
  view->ui.selection_list_title = NULL;
  for (int i = 0; i < 10; i++) {
    view->ui.selection_list_items[i] = NULL;
    view->ui.selection_list_labels[i] = NULL;
  }

  if (view->view_mode == SETTINGS_VIEW_MODE_DISPLAY_MENU) {
    settings_view_display_menu_select(view);
#ifdef CONFIG_APP_ENABLE_GAMES
  } else if (view->view_mode == SETTINGS_VIEW_MODE_APP_MENU) {
    settings_view_app_menu_select(view);
#endif
  }
}

void settings_view_selection_list_select(settings_view_t *view, int index) {
  if (!view || view->view_mode != SETTINGS_VIEW_MODE_SELECTION_LIST)
    return;
  view->selection_list_selected_index = index;
  update_item_focus(view->ui.selection_list_items,
                    view->ui.selection_list_labels,
                    view->selection_list_item_count, index);
}

static void volume_timer_cb(lv_timer_t *tm) {
  settings_view_t *view = (settings_view_t *)lv_timer_get_user_data(tm);
  if (view->volume_direction == 0)
    return;
  view->volume_adjust_ticks++;

  /* Acceleration: decrease interval & increase step as hold time grows */
  int ticks = view->volume_adjust_ticks;
  uint32_t new_period;
  int step;
  if (ticks <= 3) {
    new_period = 100;
    step = 1;
  } else if (ticks <= 8) {
    new_period = 70;
    step = 1;
  } else if (ticks <= 15) {
    new_period = 50;
    step = 2;
  } else {
    new_period = 40;
    step = 3;
  }
  lv_timer_set_period(tm, new_period);

  int dir = view->volume_direction;
  int current = system_get_volume();
  if (dir > 0) {
    int next = current + step;
    if (next > 100)
      next = 100;
    if (next != current)
      system_set_volume(next);
  } else if (dir < 0) {
    int next = current - step;
    if (next < 0)
      next = 0;
    if (next != current)
      system_set_volume(next);
  }
  settings_view_update_volume_display(view);
}

static void brightness_timer_cb(lv_timer_t *tm) {
  settings_view_t *view = (settings_view_t *)lv_timer_get_user_data(tm);
  if (view->brightness_direction == 0)
    return;
  view->brightness_adjust_ticks++;

  int ticks = view->brightness_adjust_ticks;
  uint32_t new_period;
  int step;
  if (ticks <= 3) {
    new_period = 100;
    step = 1;
  } else if (ticks <= 8) {
    new_period = 70;
    step = 1;
  } else if (ticks <= 15) {
    new_period = 50;
    step = 2;
  } else {
    new_period = 40;
    step = 3;
  }
  lv_timer_set_period(tm, new_period);

  int dir = view->brightness_direction;
  int current = system_get_brightness();
  if (dir > 0) {
    int next = current + step;
    if (next > 100)
      next = 100;
    if (next != current) {
      system_set_brightness(next);
      view->brightness = next;
    }
  } else if (dir < 0) {
    int next = current - step;
    if (next < 1)
      next = 1;
    if (next != current) {
      system_set_brightness(next);
      view->brightness = next;
    }
  }
  settings_view_update_brightness_display(view);
}

static void hide_volume_panel_timer_cb(lv_timer_t *tm) {
  settings_view_t *view = (settings_view_t *)lv_timer_get_user_data(tm);
  lv_obj_add_flag(view->ui.volume_panel, LV_OBJ_FLAG_HIDDEN);
}

void settings_view_start_volume_adjust(settings_view_t *view, int direction) {
  if (!view)
    return;
  bool already_running = (view->volume_timer != NULL && view->volume_direction == direction);
  view->volume_direction = direction;
  if (!already_running) {
    view->volume_adjust_ticks = 0;
    if (!view->volume_timer) {
      view->volume_timer = lv_timer_create(volume_timer_cb, 100, view);
      lv_timer_set_repeat_count(view->volume_timer, -1);
    } else {
      lv_timer_set_period(view->volume_timer, 100);
    }
  }
}

void settings_view_stop_volume_adjust(settings_view_t *view) {
  if (!view)
    return;
  if (view->volume_timer) {
    lv_timer_delete(view->volume_timer);
    view->volume_timer = NULL;
  }
  view->volume_direction = 0;
  view->volume_adjust_ticks = 0;
}

void settings_view_update_volume_display(settings_view_t *view) {
  if (!view)
    return;
  int volume = system_get_volume();
  char buf[16];
  snprintf(buf, sizeof(buf), "%d%%", volume);
  lv_label_set_text(view->ui.volume_label, buf);
  lv_slider_set_value(view->ui.volume_slider, volume, LV_ANIM_OFF);
}

void settings_view_open_about(settings_view_t *view) {
  if (!view || view->view_mode != SETTINGS_VIEW_MODE_MAIN)
    return;
  view->view_mode = SETTINGS_VIEW_MODE_ABOUT;
  view->selected_about_item = ABOUT_MENU_INFO;
  view->is_wifi_mode = system_get_network_mode() == NETWORK_MODE_WIFI;

  lv_obj_t *about_panel = lv_obj_create(view->ui.cont);
  lv_obj_set_size(about_panel, LV_PCT(100), LV_PCT(100));
  lv_obj_set_pos(about_panel, 0, 0);
  lv_obj_set_style_bg_color(about_panel, current_theme->bg_primary, 0);
  lv_obj_set_style_border_width(about_panel, 0, 0);
  lv_obj_set_style_pad_all(about_panel, 0, 0);
  lv_obj_set_flex_flow(about_panel, LV_FLEX_FLOW_COLUMN);
  view->ui.about_panel = about_panel;

  lv_obj_t *about_title_container = lv_obj_create(about_panel);
  lv_obj_set_size(about_title_container, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_style_bg_color(about_title_container, current_theme->bg_primary,
                            0);
  lv_obj_set_style_border_width(about_title_container, 0, 0);
  lv_obj_set_style_pad_all(about_title_container, 0, 0);
  lv_obj_move_foreground(about_title_container);

  lv_obj_t *about_title = lv_label_create(about_title_container);
  lv_label_set_text(about_title, app_i18n_text(APP_I18N_SETTINGS_ABOUT));
  lv_obj_set_style_text_font(about_title, system_get_text_font(), 0);
  lv_obj_set_style_text_color(about_title, current_theme->text_primary, 0);
  lv_obj_align(about_title, LV_ALIGN_TOP_MID, 0, 0);
  lv_obj_set_width(about_title, LV_PCT(100));
  lv_obj_set_style_text_align(about_title, LV_TEXT_ALIGN_CENTER, 0);
  view->ui.about_title = about_title;

  lv_obj_t *about_content_container = lv_obj_create(view->ui.about_panel);
  lv_obj_set_width(about_content_container, LV_PCT(100));
  lv_obj_set_style_bg_color(about_content_container, current_theme->bg_primary,
                            0);
  lv_obj_set_style_border_width(about_content_container, 0, 0);
  lv_obj_set_style_pad_all(about_content_container, 8, 0);
  lv_obj_set_style_pad_top(about_content_container, 0, 0);
  lv_obj_set_flex_flow(about_content_container, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(about_content_container, LV_FLEX_ALIGN_START,
                        LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_flex_grow(about_content_container, 1);
  lv_obj_set_style_pad_row(about_content_container, 8, 0);
  lv_obj_set_scroll_snap_y(about_content_container, LV_SCROLL_SNAP_NONE);
  lv_obj_add_flag(about_content_container, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.about_info_container = about_content_container;

  char buf[128];
  snprintf(buf, sizeof(buf), "%s: %s",
           app_i18n_text(APP_I18N_SETTINGS_FIRMWARE_NAME),
           system_get_firmware_name());
  view->ui.about_firmware_label =
      create_styled_label(buf, current_theme->text_secondary);

  snprintf(buf, sizeof(buf), "%s: %s",
           app_i18n_text(APP_I18N_SETTINGS_FIRMWARE_VERSION),
           system_get_firmware_version());
  view->ui.about_version_label =
      create_styled_label(buf, current_theme->text_secondary);

  const char *iccid = system_get_4g_iccid();
  if (!view->is_wifi_mode && iccid != NULL && iccid[0] != '\0') {
    snprintf(buf, sizeof(buf), "ICCID: %s", iccid);
    view->ui.about_iccid_label =
        create_styled_label(buf, current_theme->text_secondary);
    lv_obj_set_width(view->ui.about_iccid_label, LV_PCT(100));
    lv_label_set_long_mode(view->ui.about_iccid_label, LV_LABEL_LONG_SCROLL);
    lv_obj_set_style_text_align(view->ui.about_iccid_label, LV_TEXT_ALIGN_LEFT,
                                0);
    lv_obj_set_height(view->ui.about_iccid_label, LV_SIZE_CONTENT);
  } else {
    view->ui.about_iccid_label = NULL;
  }

  lv_obj_t *info_container = lv_obj_create(about_content_container);
  lv_obj_set_size(info_container, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_style_pad_all(info_container, 16, 0);
  lv_obj_set_style_radius(info_container, 16, 0);
  lv_obj_set_style_bg_color(info_container, current_theme->bg_elevated, 0);
  lv_obj_set_style_border_width(info_container, 0, 0);
  lv_obj_set_style_pad_row(info_container, 8, 0);
  lv_obj_set_flex_flow(info_container, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(info_container, LV_FLEX_ALIGN_START,
                        LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  view->ui.about_menu_items[0] = info_container;
  view->ui.about_menu_labels[0] = NULL;

  lv_obj_set_parent(view->ui.about_firmware_label, info_container);
  lv_obj_set_parent(view->ui.about_version_label, info_container);
  if (view->ui.about_iccid_label) {
    lv_obj_set_parent(view->ui.about_iccid_label, info_container);
  }

  create_menu_button(about_content_container,
                     app_i18n_text(APP_I18N_SETTINGS_CHECK_UPDATE), 16,
                     &view->ui.about_menu_items[1],
                     &view->ui.about_menu_labels[1]);
  create_menu_button(about_content_container,
                     app_i18n_text(APP_I18N_SETTINGS_FACTORY_RESET), 16,
                     &view->ui.about_menu_items[2],
                     &view->ui.about_menu_labels[2]);

  settings_view_about_menu_select(view);
}

void settings_view_close_about(settings_view_t *view) {
  if (!view || view->view_mode != SETTINGS_VIEW_MODE_ABOUT)
    return;
  view->view_mode = SETTINGS_VIEW_MODE_MAIN;

  if (view->ui.about_panel) {
    lv_obj_delete(view->ui.about_panel);
    view->ui.about_panel = NULL;
  }
  view->ui.about_title = NULL;
  view->ui.about_info_container = NULL;
  view->ui.about_firmware_label = NULL;
  view->ui.about_version_label = NULL;
  view->ui.about_iccid_label = NULL;

  for (int i = 0; i < SETTINGS_ABOUT_MENU_ITEM_COUNT; i++) {
    view->ui.about_menu_items[i] = NULL;
    view->ui.about_menu_labels[i] = NULL;
  }

  settings_view_update_focus(view);
}

void settings_view_open_volume_menu(settings_view_t *view) {
  if (!view)
    return;
  view->view_mode = SETTINGS_VIEW_MODE_VOLUME_ADJUST;

  lv_obj_t *volume_panel = lv_obj_create(view->ui.cont);
  lv_obj_set_size(volume_panel, LV_PCT(100), LV_PCT(100));
  lv_obj_set_pos(volume_panel, 0, 0);
  lv_obj_set_style_bg_color(volume_panel, current_theme->bg_primary, 0);
  lv_obj_set_style_border_width(volume_panel, 0, 0);
  lv_obj_set_style_pad_all(volume_panel, 24, 0);
  lv_obj_set_flex_flow(volume_panel, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(volume_panel, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  view->ui.volume_panel = volume_panel;

  lv_obj_t *volume_label_title = lv_label_create(volume_panel);
  lv_label_set_text(volume_label_title,
                    app_i18n_text(APP_I18N_SETTINGS_VOLUME_ADJUST));
  lv_obj_set_style_text_font(volume_label_title, system_get_text_font(), 0);
  lv_obj_set_style_text_color(volume_label_title, current_theme->text_primary,
                              0);
  lv_obj_align(volume_label_title, LV_ALIGN_TOP_MID, 0, 80);

  lv_obj_t *volume_slider = lv_slider_create(volume_panel);
  lv_obj_set_width(volume_slider, 200);
  lv_obj_align_to(volume_slider, volume_label_title, LV_ALIGN_OUT_BOTTOM_MID, 0,
                  30);
  lv_obj_set_style_bg_color(volume_slider, current_theme->card_normal, 0);
  lv_obj_set_style_bg_color(volume_slider, current_theme->focus_color,
                            LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(volume_slider, current_theme->focus_color,
                            LV_PART_KNOB);
  lv_slider_set_range(volume_slider, 0, 100);
  lv_slider_set_value(volume_slider, system_get_volume(), LV_ANIM_OFF);
  view->ui.volume_slider = volume_slider;

  view->ui.volume_label =
      create_styled_label("", current_theme->text_secondary);
  lv_obj_set_parent(view->ui.volume_label, volume_panel);
  lv_obj_align_to(view->ui.volume_label, volume_slider, LV_ALIGN_OUT_BOTTOM_MID,
                  0, 16);

  settings_view_update_volume_display(view);
}

void settings_view_open_brightness_menu(settings_view_t *view) {
  if (!view)
    return;
  view->view_mode = SETTINGS_VIEW_MODE_BRIGHTNESS_ADJUST;

  lv_obj_t *brightness_panel = lv_obj_create(view->ui.cont);
  lv_obj_set_size(brightness_panel, LV_PCT(100), LV_PCT(100));
  lv_obj_set_pos(brightness_panel, 0, 0);
  lv_obj_set_style_bg_color(brightness_panel, current_theme->bg_primary, 0);
  lv_obj_set_style_border_width(brightness_panel, 0, 0);
  lv_obj_set_style_pad_all(brightness_panel, 24, 0);
  lv_obj_set_flex_flow(brightness_panel, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(brightness_panel, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  view->ui.brightness_panel = brightness_panel;

  lv_obj_t *brightness_label_title = lv_label_create(brightness_panel);
  lv_label_set_text(brightness_label_title,
                    app_i18n_text(APP_I18N_SETTINGS_BRIGHTNESS_ADJUST));
  lv_obj_set_style_text_font(brightness_label_title, system_get_text_font(), 0);
  lv_obj_set_style_text_color(brightness_label_title,
                              current_theme->text_primary, 0);
  lv_obj_align(brightness_label_title, LV_ALIGN_TOP_MID, 0, 80);

  lv_obj_t *brightness_slider = lv_slider_create(brightness_panel);
  lv_obj_set_width(brightness_slider, 200);
  lv_obj_align_to(brightness_slider, brightness_label_title,
                  LV_ALIGN_OUT_BOTTOM_MID, 0, 30);
  lv_obj_set_style_bg_color(brightness_slider, current_theme->card_normal, 0);
  lv_obj_set_style_bg_color(brightness_slider, current_theme->focus_color,
                            LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(brightness_slider, current_theme->focus_color,
                            LV_PART_KNOB);
  lv_slider_set_range(brightness_slider, 0, 100);
  lv_slider_set_value(brightness_slider, view->brightness, LV_ANIM_OFF);
  view->ui.brightness_slider = brightness_slider;

  view->ui.brightness_label =
      create_styled_label("", current_theme->text_secondary);
  lv_obj_set_parent(view->ui.brightness_label, brightness_panel);
  lv_obj_align_to(view->ui.brightness_label, brightness_slider,
                  LV_ALIGN_OUT_BOTTOM_MID, 0, 16);

  settings_view_update_brightness_display(view);
}

void settings_view_update_brightness_display(settings_view_t *view) {
  if (!view)
    return;
  int brightness = system_get_brightness();
  char buf[16];
  snprintf(buf, sizeof(buf), "%d%%", brightness);
  lv_label_set_text(view->ui.brightness_label, buf);
  lv_slider_set_value(view->ui.brightness_slider, brightness, LV_ANIM_OFF);
}

void settings_view_start_brightness_adjust(settings_view_t *view,
                                            int direction) {
  if (!view)
    return;
  bool already_running = (view->brightness_timer != NULL && view->brightness_direction == direction);
  view->brightness_direction = direction;
  if (!already_running) {
    view->brightness_adjust_ticks = 0;
    if (!view->brightness_timer) {
      view->brightness_timer = lv_timer_create(brightness_timer_cb, 100, view);
      lv_timer_set_repeat_count(view->brightness_timer, -1);
    } else {
      lv_timer_set_period(view->brightness_timer, 100);
    }
  }
}

void settings_view_stop_brightness_adjust(settings_view_t *view) {
  if (!view)
    return;
  if (view->brightness_timer) {
    lv_timer_delete(view->brightness_timer);
    view->brightness_timer = NULL;
  }
  view->brightness_direction = 0;
  view->brightness_adjust_ticks = 0;
}

void settings_view_about_menu_up(settings_view_t *view) {
  if (!view || view->view_mode != SETTINGS_VIEW_MODE_ABOUT)
    return;
  if ((int)view->selected_about_item > 0) {
    view->selected_about_item--;
  } else {
    view->selected_about_item =
        (about_menu_item_t)(SETTINGS_ABOUT_MENU_ITEM_COUNT - 1);
  }
  settings_view_about_menu_select(view);
}

void settings_view_about_menu_down(settings_view_t *view) {
  if (!view || view->view_mode != SETTINGS_VIEW_MODE_ABOUT)
    return;
  if ((int)view->selected_about_item < SETTINGS_ABOUT_MENU_ITEM_COUNT - 1) {
    view->selected_about_item++;
  } else {
    view->selected_about_item = ABOUT_MENU_INFO;
  }
  settings_view_about_menu_select(view);
}

void settings_view_about_menu_select(settings_view_t *view) {
  if (!view || view->view_mode != SETTINGS_VIEW_MODE_ABOUT)
    return;
  settings_theme_colors_t *theme = current_theme;
  for (int i = 0; i < SETTINGS_ABOUT_MENU_ITEM_COUNT; i++) {
    if (!view->ui.about_menu_items[i])
      continue;
    if (i == view->selected_about_item) {
      if (i == ABOUT_MENU_INFO) {
        lv_obj_set_style_border_color(view->ui.about_menu_items[i],
                                      theme->focus_color, 0);
        lv_obj_set_style_border_width(view->ui.about_menu_items[i], 3, 0);
        lv_obj_set_style_border_side(view->ui.about_menu_items[i],
                                     LV_BORDER_SIDE_FULL, 0);
      } else {
        lv_obj_set_style_bg_color(view->ui.about_menu_items[i],
                                  theme->focus_color, 0);
        if (view->ui.about_menu_labels[i]) {
          lv_obj_set_style_text_color(view->ui.about_menu_labels[i],
                                      lv_color_white(), 0);
        }
      }
      lv_obj_scroll_to_view(view->ui.about_menu_items[i], LV_ANIM_ON);
    } else {
      if (i == ABOUT_MENU_INFO) {
        lv_obj_set_style_border_width(view->ui.about_menu_items[i], 0, 0);
      } else {
        lv_obj_set_style_bg_color(view->ui.about_menu_items[i],
                                  theme->bg_elevated, 0);
        if (view->ui.about_menu_labels[i]) {
          lv_obj_set_style_text_color(view->ui.about_menu_labels[i],
                                      theme->text_primary, 0);
        }
      }
    }
  }
}

#ifdef CONFIG_APP_ENABLE_GAMES
void settings_view_open_app_menu(settings_view_t *view) {
  if (!view || view->view_mode != SETTINGS_VIEW_MODE_MAIN)
    return;
  view->view_mode = SETTINGS_VIEW_MODE_APP_MENU;
  view->selected_app_item = APP_MENU_GAME_LIMIT;

  lv_obj_t *app_panel = lv_obj_create(view->ui.cont);
  lv_obj_set_size(app_panel, LV_PCT(100), LV_PCT(100));
  lv_obj_set_pos(app_panel, 0, 0);
  lv_obj_set_style_bg_color(app_panel, current_theme->bg_primary, 0);
  lv_obj_set_style_border_width(app_panel, 0, 0);
  lv_obj_set_style_pad_all(app_panel, 0, 0);
  lv_obj_set_flex_flow(app_panel, LV_FLEX_FLOW_COLUMN);
  view->ui.app_menu_panel = app_panel;

  lv_obj_t *title_container = lv_obj_create(app_panel);
  lv_obj_set_size(title_container, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_style_bg_color(title_container, current_theme->bg_primary, 0);
  lv_obj_set_style_border_width(title_container, 0, 0);
  lv_obj_set_style_pad_all(title_container, 0, 0);
  lv_obj_move_foreground(title_container);

  lv_obj_t *title = lv_label_create(title_container);
  lv_label_set_text(title, app_i18n_text(APP_I18N_SETTINGS_APP));
  lv_obj_set_style_text_font(title, system_get_text_font(), 0);
  lv_obj_set_style_text_color(title, current_theme->text_primary, 0);
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 0);
  lv_obj_set_width(title, LV_PCT(100));
  lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
  view->ui.app_title = title;

  lv_obj_t *content_container = lv_obj_create(app_panel);
  lv_obj_set_width(content_container, LV_PCT(100));
  lv_obj_set_style_bg_color(content_container, current_theme->bg_primary, 0);
  lv_obj_set_style_border_width(content_container, 0, 0);
  lv_obj_set_style_pad_all(content_container, 8, 0);
  lv_obj_set_style_pad_top(content_container, 0, 0);
  lv_obj_set_flex_flow(content_container, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(content_container, LV_FLEX_ALIGN_START,
                        LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_flex_grow(content_container, 1);
  lv_obj_set_style_pad_row(content_container, 8, 0);
  lv_obj_set_scroll_snap_y(content_container, LV_SCROLL_SNAP_NONE);
  lv_obj_add_flag(content_container, LV_OBJ_FLAG_SCROLLABLE);

  char buf[64];
  snprintf(buf, sizeof(buf), "%s: %s",
           app_i18n_text(APP_I18N_SETTINGS_GAME_LIMIT),
           anti_addiction_get_limit_display_text());
  create_menu_button(content_container, buf, 8,
                     &view->ui.app_menu_items[0],
                     &view->ui.app_menu_labels[0]);

  settings_view_app_menu_select(view);
}

void settings_view_close_app_menu(settings_view_t *view) {
  if (!view || view->view_mode != SETTINGS_VIEW_MODE_APP_MENU)
    return;
  view->view_mode = SETTINGS_VIEW_MODE_MAIN;

  if (view->ui.app_menu_panel) {
    lv_obj_delete(view->ui.app_menu_panel);
    view->ui.app_menu_panel = NULL;
  }
  view->ui.app_title = NULL;
  for (int i = 0; i < SETTINGS_APP_MENU_ITEM_COUNT; i++) {
    view->ui.app_menu_items[i] = NULL;
    view->ui.app_menu_labels[i] = NULL;
  }

  settings_view_update_focus(view);
}

void settings_view_update_game_limit_text(settings_view_t *view) {
  if (!view || !view->ui.app_menu_labels[0])
    return;
  char buf[64];
  snprintf(buf, sizeof(buf), "%s: %s",
           app_i18n_text(APP_I18N_SETTINGS_GAME_LIMIT),
           anti_addiction_get_limit_display_text());
  lv_label_set_text(view->ui.app_menu_labels[0], buf);
}

void settings_view_app_menu_up(settings_view_t *view) {
  if (!view || view->view_mode != SETTINGS_VIEW_MODE_APP_MENU)
    return;
  if ((int)view->selected_app_item > 0) {
    view->selected_app_item--;
  } else {
    view->selected_app_item =
        (app_menu_item_t)(SETTINGS_APP_MENU_ITEM_COUNT - 1);
  }
  settings_view_app_menu_select(view);
}

void settings_view_app_menu_down(settings_view_t *view) {
  if (!view || view->view_mode != SETTINGS_VIEW_MODE_APP_MENU)
    return;
  if ((int)view->selected_app_item < SETTINGS_APP_MENU_ITEM_COUNT - 1) {
    view->selected_app_item++;
  } else {
    view->selected_app_item = APP_MENU_GAME_LIMIT;
  }
  settings_view_app_menu_select(view);
}

void settings_view_app_menu_select(settings_view_t *view) {
  if (!view || view->view_mode != SETTINGS_VIEW_MODE_APP_MENU)
    return;
  update_item_focus(view->ui.app_menu_items, view->ui.app_menu_labels,
                    SETTINGS_APP_MENU_ITEM_COUNT, view->selected_app_item);
}
#endif
