#ifndef __SETTINGS_VIEW_H__
#define __SETTINGS_VIEW_H__

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl/lvgl.h"
#endif
#include "../../system.h"
#include "../../utils/page_manager/inc/page_manager.h"
#include "../../app_config.h"

#ifdef CONFIG_APP_ENABLE_GAMES
#define SETTINGS_MENU_ITEM_COUNT 6
#else
#define SETTINGS_MENU_ITEM_COUNT 5
#endif
#define SETTINGS_NETWORK_MENU_ITEM_COUNT 2
#define SETTINGS_DISPLAY_MENU_ITEM_COUNT 4
#define SETTINGS_ABOUT_MENU_ITEM_COUNT 3
#define SETTINGS_APP_MENU_ITEM_COUNT 1

typedef enum {
  SETTINGS_VIEW_MODE_MAIN,
  SETTINGS_VIEW_MODE_NETWORK_MENU,
  SETTINGS_VIEW_MODE_DISPLAY_MENU,
  SETTINGS_VIEW_MODE_SELECTION_LIST,
  SETTINGS_VIEW_MODE_ABOUT,
  SETTINGS_VIEW_MODE_VOLUME_ADJUST,
  SETTINGS_VIEW_MODE_BRIGHTNESS_ADJUST,
  SETTINGS_VIEW_MODE_APP_MENU
} settings_view_mode_t;

typedef enum {
  SETTINGS_MENU_NETWORK,
  SETTINGS_MENU_GNSS,
  SETTINGS_MENU_VOLUME,
  SETTINGS_MENU_DISPLAY,
#ifdef CONFIG_APP_ENABLE_GAMES
  SETTINGS_MENU_APP_SETTINGS,
#endif
  SETTINGS_MENU_ABOUT,
  SETTINGS_MENU_COUNT
} settings_menu_item_t;

typedef enum {
  NETWORK_MENU_MODE,
  NETWORK_MENU_WIFI_CONFIG,
  NETWORK_MENU_COUNT
} network_menu_item_t;

typedef enum {
  DISPLAY_MENU_BRIGHTNESS,
  DISPLAY_MENU_SCREEN_OFF,
  DISPLAY_MENU_SCREEN_DIM,
  DISPLAY_MENU_AUTO_POWER_OFF,
  DISPLAY_MENU_COUNT
} display_menu_item_t;

typedef enum {
  ABOUT_MENU_INFO,
  ABOUT_MENU_CHECK_UPDATE,
  ABOUT_MENU_FACTORY_RESET,
  ABOUT_MENU_COUNT
} about_menu_item_t;

typedef enum {
  APP_MENU_GAME_LIMIT,
  APP_MENU_COUNT
} app_menu_item_t;

typedef struct {
  lv_obj_t *cont;
  lv_obj_t *menu_buttons[SETTINGS_MENU_ITEM_COUNT];
  lv_obj_t *menu_labels[SETTINGS_MENU_ITEM_COUNT];
  lv_obj_t *network_menu_panel;
  lv_obj_t *network_title;
  lv_obj_t *network_menu_items[SETTINGS_NETWORK_MENU_ITEM_COUNT];
  lv_obj_t *network_menu_labels[SETTINGS_NETWORK_MENU_ITEM_COUNT];
  lv_obj_t *display_menu_panel;
  lv_obj_t *display_title;
  lv_obj_t *display_menu_items[SETTINGS_DISPLAY_MENU_ITEM_COUNT];
  lv_obj_t *display_menu_labels[SETTINGS_DISPLAY_MENU_ITEM_COUNT];
  lv_obj_t *about_panel;
  lv_obj_t *about_title;
  lv_obj_t *about_firmware_label;
  lv_obj_t *about_version_label;
  lv_obj_t *about_iccid_label;
  lv_obj_t *about_info_container;
  lv_obj_t *about_menu_items[SETTINGS_ABOUT_MENU_ITEM_COUNT];
  lv_obj_t *about_menu_labels[SETTINGS_ABOUT_MENU_ITEM_COUNT];
  lv_obj_t *volume_panel;
  lv_obj_t *volume_slider;
  lv_obj_t *volume_label;
  lv_obj_t *brightness_panel;
  lv_obj_t *brightness_slider;
  lv_obj_t *brightness_label;
  lv_obj_t *selection_list_panel;
  lv_obj_t *selection_list_title;
  lv_obj_t *selection_list_items[10];
  lv_obj_t *selection_list_labels[10];
  lv_obj_t *app_menu_panel;
  lv_obj_t *app_title;
  lv_obj_t *app_menu_items[SETTINGS_APP_MENU_ITEM_COUNT];
  lv_obj_t *app_menu_labels[SETTINGS_APP_MENU_ITEM_COUNT];
} settings_ui_t;

typedef struct {
  settings_ui_t ui;
  settings_view_mode_t view_mode;
  settings_menu_item_t selected_main_item;
  network_menu_item_t selected_network_item;
  display_menu_item_t selected_display_item;
  about_menu_item_t selected_about_item;
  bool is_wifi_mode;
  bool gnss_available;
  int screen_off_time_seconds;
  int screen_dim_time_seconds;
  int brightness;
  int auto_power_off_time_seconds;
  lv_timer_t *volume_timer;
  int volume_direction;
  int volume_adjust_ticks;
  lv_timer_t *brightness_timer;
  int brightness_direction;
  int brightness_adjust_ticks;
  int selection_list_item_count;
  int selection_list_selected_index;
  settings_view_mode_t selection_list_parent_mode;
  app_menu_item_t selected_app_item;
} settings_view_t;

settings_view_t *settings_view_create(lv_obj_t *root);
void settings_view_delete(settings_view_t *self);
void settings_view_refresh_theme(settings_view_t *view);
void settings_view_main_menu_up(settings_view_t *view);
void settings_view_main_menu_down(settings_view_t *view);
void settings_view_main_menu_select(settings_view_t *view);
void settings_view_open_network_menu(settings_view_t *view);
void settings_view_close_network_menu(settings_view_t *view);
void settings_view_network_menu_up(settings_view_t *view);
void settings_view_network_menu_down(settings_view_t *view);
void settings_view_network_menu_select(settings_view_t *view);
void settings_view_update_network_mode_text(settings_view_t *view);
void settings_view_open_display_menu(settings_view_t *view);
void settings_view_close_display_menu(settings_view_t *view);
void settings_view_display_menu_up(settings_view_t *view);
void settings_view_display_menu_down(settings_view_t *view);
void settings_view_display_menu_select(settings_view_t *view);
void settings_view_update_brightness_text(settings_view_t *view);
void settings_view_update_screen_off_text(settings_view_t *view);
void settings_view_update_screen_dim_text(settings_view_t *view);
void settings_view_update_auto_power_off_time_text(settings_view_t *view);
void settings_view_show_selection_list(settings_view_t *view, const char *title,
                                       const char **items, int count);
void settings_view_hide_selection_list(settings_view_t *view);
void settings_view_selection_list_select(settings_view_t *view, int index);
void settings_view_start_volume_adjust(settings_view_t *view, int direction);
void settings_view_stop_volume_adjust(settings_view_t *view);
void settings_view_update_volume_display(settings_view_t *view);
void settings_view_open_about(settings_view_t *view);
void settings_view_close_about(settings_view_t *view);
void settings_view_open_volume_menu(settings_view_t *view);
void settings_view_open_brightness_menu(settings_view_t *view);
void settings_view_start_brightness_adjust(settings_view_t *view,
                                           int direction);
void settings_view_stop_brightness_adjust(settings_view_t *view);
void settings_view_update_brightness_display(settings_view_t *view);
void settings_view_update_focus(settings_view_t *view);
void settings_view_set_gnss_available(settings_view_t *view, bool available);
void settings_view_about_menu_up(settings_view_t *view);
void settings_view_about_menu_down(settings_view_t *view);
void settings_view_about_menu_select(settings_view_t *view);
#ifdef CONFIG_APP_ENABLE_GAMES
void settings_view_open_app_menu(settings_view_t *view);
void settings_view_close_app_menu(settings_view_t *view);
void settings_view_app_menu_up(settings_view_t *view);
void settings_view_app_menu_down(settings_view_t *view);
void settings_view_app_menu_select(settings_view_t *view);
void settings_view_update_game_limit_text(settings_view_t *view);
#endif

#endif
