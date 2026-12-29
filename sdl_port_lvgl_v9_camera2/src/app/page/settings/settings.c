#include "settings.h"
#include "../../app_i18n.h"
#ifdef CONFIG_APP_ENABLE_GAMES
#include "../../anti_addiction.h"
#endif
#include "../../page/statusbar/statusbar.h"
#include "../../page/toast/toast.h"
#include "../../system.h"
#include "../dialog_yes_no/dialog_yes_no.h"
#include "../page.h"
#include "settings_view.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define AUTO_POWER_OFF_TIME_COUNT 4

static settings_t settings;
static network_mode_t pending_network_mode = NETWORK_MODE_WIFI;

static void handle_select_action(void);
static void onoff_select_from_list(void);
static void network_mode_confirm_callback(dialog_yes_no_result_t result,
                                          void *user_data);
static void factory_reset_confirm_callback(dialog_yes_no_result_t result,
                                           void *user_data);

static key_event_cb_t key_cbs;
static void key_any_cb(key_btn_event_t e) {}
static void key_up_cb(key_btn_event_t e) {
  key_any_cb(e);
  if (!settings.settings_view)
    return;
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    PM_LOG_INFO("up click");
    if (settings.settings_view->view_mode == SETTINGS_VIEW_MODE_MAIN) {
      settings_view_main_menu_up(settings.settings_view);
    } else if (settings.settings_view->view_mode ==
               SETTINGS_VIEW_MODE_NETWORK_MENU) {
      settings_view_network_menu_up(settings.settings_view);
    } else if (settings.settings_view->view_mode ==
               SETTINGS_VIEW_MODE_DISPLAY_MENU) {
      settings_view_display_menu_up(settings.settings_view);
    } else if (settings.settings_view->view_mode == SETTINGS_VIEW_MODE_ABOUT) {
      settings_view_about_menu_up(settings.settings_view);
    } else if (settings.settings_view->view_mode ==
               SETTINGS_VIEW_MODE_APP_MENU) {
#ifdef CONFIG_APP_ENABLE_GAMES
      settings_view_app_menu_up(settings.settings_view);
#endif
    } else if (settings.settings_view->view_mode ==
               SETTINGS_VIEW_MODE_SELECTION_LIST) {
      if (settings.settings_view->selection_list_selected_index > 0) {
        settings_view_selection_list_select(
            settings.settings_view,
            settings.settings_view->selection_list_selected_index - 1);
      } else {
        settings_view_selection_list_select(
            settings.settings_view,
            settings.settings_view->selection_list_item_count - 1);
      }
    }
    break;
  case KEY_BTN_EVENT_PRESS_DOWN:
    PM_LOG_INFO("up press down");
    if (settings.settings_view->view_mode == SETTINGS_VIEW_MODE_VOLUME_ADJUST) {
      settings_view_start_volume_adjust(settings.settings_view, 1);
    } else if (settings.settings_view->view_mode ==
               SETTINGS_VIEW_MODE_BRIGHTNESS_ADJUST) {
      settings_view_start_brightness_adjust(settings.settings_view, 1);
    }
    break;
  case KEY_BTN_EVENT_PRESS_UP:
    PM_LOG_INFO("up press up");
    if (settings.settings_view->view_mode == SETTINGS_VIEW_MODE_VOLUME_ADJUST) {
      settings_view_stop_volume_adjust(settings.settings_view);
    } else if (settings.settings_view->view_mode ==
               SETTINGS_VIEW_MODE_BRIGHTNESS_ADJUST) {
      settings_view_stop_brightness_adjust(settings.settings_view);
    }
    break;
  default:
    break;
  }
}

static void key_down_cb(key_btn_event_t e) {
  key_any_cb(e);
  if (!settings.settings_view)
    return;
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    PM_LOG_INFO("down click");
    if (settings.settings_view->view_mode == SETTINGS_VIEW_MODE_MAIN) {
      settings_view_main_menu_down(settings.settings_view);
    } else if (settings.settings_view->view_mode ==
               SETTINGS_VIEW_MODE_NETWORK_MENU) {
      settings_view_network_menu_down(settings.settings_view);
    } else if (settings.settings_view->view_mode ==
               SETTINGS_VIEW_MODE_DISPLAY_MENU) {
      settings_view_display_menu_down(settings.settings_view);
    } else if (settings.settings_view->view_mode == SETTINGS_VIEW_MODE_ABOUT) {
      settings_view_about_menu_down(settings.settings_view);
    } else if (settings.settings_view->view_mode ==
               SETTINGS_VIEW_MODE_APP_MENU) {
#ifdef CONFIG_APP_ENABLE_GAMES
      settings_view_app_menu_down(settings.settings_view);
#endif
    } else if (settings.settings_view->view_mode ==
               SETTINGS_VIEW_MODE_SELECTION_LIST) {
      if (settings.settings_view->selection_list_selected_index <
          settings.settings_view->selection_list_item_count - 1) {
        settings_view_selection_list_select(
            settings.settings_view,
            settings.settings_view->selection_list_selected_index + 1);
      } else {
        settings_view_selection_list_select(settings.settings_view, 0);
      }
    }
    break;
  case KEY_BTN_EVENT_PRESS_DOWN:
    PM_LOG_INFO("down press down");
    if (settings.settings_view->view_mode == SETTINGS_VIEW_MODE_VOLUME_ADJUST) {
      settings_view_start_volume_adjust(settings.settings_view, -1);
    } else if (settings.settings_view->view_mode ==
               SETTINGS_VIEW_MODE_BRIGHTNESS_ADJUST) {
      settings_view_start_brightness_adjust(settings.settings_view, -1);
    }
    break;
  case KEY_BTN_EVENT_PRESS_UP:
    PM_LOG_INFO("down press up");
    if (settings.settings_view->view_mode == SETTINGS_VIEW_MODE_VOLUME_ADJUST) {
      settings_view_stop_volume_adjust(settings.settings_view);
    } else if (settings.settings_view->view_mode ==
               SETTINGS_VIEW_MODE_BRIGHTNESS_ADJUST) {
      settings_view_stop_brightness_adjust(settings.settings_view);
    }
    break;
  default:
    break;
  }
}

static void key_left_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    PM_LOG_INFO("left click");
    if (settings.settings_view) {
      if (settings.settings_view->view_mode ==
          SETTINGS_VIEW_MODE_NETWORK_MENU) {
        settings_view_close_network_menu(settings.settings_view);
      } else if (settings.settings_view->view_mode ==
                 SETTINGS_VIEW_MODE_DISPLAY_MENU) {
        settings_view_close_display_menu(settings.settings_view);
      } else if (settings.settings_view->view_mode ==
                 SETTINGS_VIEW_MODE_SELECTION_LIST) {
        settings_view_hide_selection_list(settings.settings_view);
      } else if (settings.settings_view->view_mode ==
                 SETTINGS_VIEW_MODE_ABOUT) {
        settings_view_close_about(settings.settings_view);
      } else if (settings.settings_view->view_mode ==
                 SETTINGS_VIEW_MODE_APP_MENU) {
#ifdef CONFIG_APP_ENABLE_GAMES
        settings_view_close_app_menu(settings.settings_view);
#endif
      } else if (settings.settings_view->view_mode ==
                 SETTINGS_VIEW_MODE_VOLUME_ADJUST) {
        settings_view_stop_volume_adjust(settings.settings_view);
      } else if (settings.settings_view->view_mode ==
                 SETTINGS_VIEW_MODE_BRIGHTNESS_ADJUST) {
        lv_obj_add_flag(settings.settings_view->ui.brightness_panel,
                        LV_OBJ_FLAG_HIDDEN);
        settings.settings_view->view_mode = SETTINGS_VIEW_MODE_DISPLAY_MENU;
        settings_view_update_brightness_text(settings.settings_view);
      }
    }
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("left double click");
    if (settings.settings_view->view_mode == SETTINGS_VIEW_MODE_MAIN) {
      page_back();
    } else if (settings.settings_view->view_mode ==
               SETTINGS_VIEW_MODE_NETWORK_MENU) {
      settings_view_close_network_menu(settings.settings_view);
    } else if (settings.settings_view->view_mode ==
               SETTINGS_VIEW_MODE_DISPLAY_MENU) {
      settings_view_close_display_menu(settings.settings_view);
    } else if (settings.settings_view->view_mode ==
               SETTINGS_VIEW_MODE_SELECTION_LIST) {
      settings_view_hide_selection_list(settings.settings_view);
    } else if (settings.settings_view->view_mode == SETTINGS_VIEW_MODE_ABOUT) {
      settings_view_close_about(settings.settings_view);
    } else if (settings.settings_view->view_mode ==
               SETTINGS_VIEW_MODE_APP_MENU) {
#ifdef CONFIG_APP_ENABLE_GAMES
      settings_view_close_app_menu(settings.settings_view);
#endif
    } else if (settings.settings_view->view_mode ==
               SETTINGS_VIEW_MODE_VOLUME_ADJUST) {
      if (settings.settings_view->volume_timer) {
        lv_timer_delete(settings.settings_view->volume_timer);
        settings.settings_view->volume_timer = NULL;
        settings.settings_view->volume_direction = 0;
      }
      lv_obj_add_flag(settings.settings_view->ui.volume_panel,
                      LV_OBJ_FLAG_HIDDEN);
      settings.settings_view->view_mode = SETTINGS_VIEW_MODE_MAIN;
      settings_view_update_focus(settings.settings_view);
    }
    break;
  default:
    break;
  }
}

static void key_right_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    PM_LOG_INFO("right click");
    break;
  default:
    break;
  }
}

static void key_onoff_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    PM_LOG_INFO("onoff click");
    if (settings.settings_view->view_mode ==
        SETTINGS_VIEW_MODE_SELECTION_LIST) {
      onoff_select_from_list();
    } else {
      handle_select_action();
    }
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("onoff double click");
    if (settings.settings_view->view_mode == SETTINGS_VIEW_MODE_MAIN) {
      page_back();
    } else if (settings.settings_view->view_mode ==
               SETTINGS_VIEW_MODE_NETWORK_MENU) {
      settings_view_close_network_menu(settings.settings_view);
    } else if (settings.settings_view->view_mode ==
               SETTINGS_VIEW_MODE_DISPLAY_MENU) {
      settings_view_close_display_menu(settings.settings_view);
    } else if (settings.settings_view->view_mode ==
               SETTINGS_VIEW_MODE_SELECTION_LIST) {
      settings_view_hide_selection_list(settings.settings_view);
    } else if (settings.settings_view->view_mode == SETTINGS_VIEW_MODE_ABOUT) {
      settings_view_close_about(settings.settings_view);
    } else if (settings.settings_view->view_mode ==
               SETTINGS_VIEW_MODE_APP_MENU) {
#ifdef CONFIG_APP_ENABLE_GAMES
      settings_view_close_app_menu(settings.settings_view);
#endif
    } else if (settings.settings_view->view_mode ==
               SETTINGS_VIEW_MODE_VOLUME_ADJUST) {
      if (settings.settings_view->volume_timer) {
        lv_timer_delete(settings.settings_view->volume_timer);
        settings.settings_view->volume_timer = NULL;
        settings.settings_view->volume_direction = 0;
      }
      lv_obj_add_flag(settings.settings_view->ui.volume_panel,
                      LV_OBJ_FLAG_HIDDEN);
      settings.settings_view->view_mode = SETTINGS_VIEW_MODE_MAIN;
      settings_view_update_focus(settings.settings_view);
    } else if (settings.settings_view->view_mode ==
               SETTINGS_VIEW_MODE_BRIGHTNESS_ADJUST) {
      if (settings.settings_view->brightness_timer) {
        lv_timer_delete(settings.settings_view->brightness_timer);
        settings.settings_view->brightness_timer = NULL;
        settings.settings_view->brightness_direction = 0;
      }
      lv_obj_add_flag(settings.settings_view->ui.brightness_panel,
                      LV_OBJ_FLAG_HIDDEN);
      settings.settings_view->view_mode = SETTINGS_VIEW_MODE_DISPLAY_MENU;
      settings_view_update_brightness_text(settings.settings_view);
    }
    break;
  default:
    break;
  }
}

static void key_take_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    PM_LOG_INFO("take click");
    if (settings.settings_view->view_mode ==
        SETTINGS_VIEW_MODE_SELECTION_LIST) {
      onoff_select_from_list();
    } else {
      handle_select_action();
    }
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("take double click");
    break;
  default:
    break;
  }
}

static void key_event_init() {
  key_cbs.key_up_cb = key_up_cb;
  key_cbs.key_down_cb = key_down_cb;
  key_cbs.key_left_cb = key_left_cb;
  key_cbs.key_right_cb = key_right_cb;
  key_cbs.key_onoff_cb = key_onoff_cb;
  key_cbs.key_take_cb = key_take_cb;
  page_set_key_event_cb_normal(&key_cbs);
}

static void key_event_deinit() { page_set_key_event_cb_normal(NULL); }

static void handle_select_action(void) {
  if (!settings.settings_view)
    return;
  if (settings.settings_view->view_mode == SETTINGS_VIEW_MODE_MAIN) {
    switch (settings.settings_view->selected_main_item) {
    case SETTINGS_MENU_NETWORK:
      settings_view_open_network_menu(settings.settings_view);
      break;
    case SETTINGS_MENU_GNSS:
      if (settings.settings_view->gnss_available) {
        page_start("gnss");
      }
      break;
    case SETTINGS_MENU_VOLUME:
      settings_view_open_volume_menu(settings.settings_view);
      break;
    case SETTINGS_MENU_DISPLAY:
      settings_view_open_display_menu(settings.settings_view);
      break;
#ifdef CONFIG_APP_ENABLE_GAMES
    case SETTINGS_MENU_APP_SETTINGS:
      settings_view_open_app_menu(settings.settings_view);
      break;
#endif
    case SETTINGS_MENU_ABOUT:
      settings_view_open_about(settings.settings_view);
      break;
    default:
      break;
    }
  } else if (settings.settings_view->view_mode ==
             SETTINGS_VIEW_MODE_NETWORK_MENU) {
    settings_view_network_menu_select(settings.settings_view);
    switch (settings.settings_view->selected_network_item) {
    case NETWORK_MENU_MODE: {
      bool is_wifi = settings.settings_view->is_wifi_mode;
      if (is_wifi && !system_is_4g_supported()) {
        toast_open(3000, app_i18n_text(APP_I18N_TOAST_4G_UNSUPPORTED));
        PM_LOG_INFO("4G not supported, network mode switch blocked");
        break;
      }
      network_mode_t new_mode = is_wifi ? NETWORK_MODE_4G : NETWORK_MODE_WIFI;
      const char *target_mode = is_wifi ? "4G" : "WiFi";
      char message[128];
      snprintf(message, sizeof(message),
               app_i18n_text(APP_I18N_DIALOG_SWITCH_NETWORK_MESSAGE),
               target_mode);
      pending_network_mode = new_mode;
      dialog_yes_no_open(app_i18n_text(APP_I18N_DIALOG_SWITCH_NETWORK_TITLE),
                         message, network_mode_confirm_callback, NULL);
      break;
    }
    case NETWORK_MENU_WIFI_CONFIG:
      if (settings.settings_view->is_wifi_mode) {
        toast_open(3000, app_i18n_text(APP_I18N_TOAST_WIFI_CONFIG));
        system_enter_wifi_config_mode();
        PM_LOG_INFO("Enter WiFi config mode");
      }
      break;
    default:
      break;
    }
  } else if (settings.settings_view->view_mode ==
             SETTINGS_VIEW_MODE_DISPLAY_MENU) {
    settings_view_display_menu_select(settings.settings_view);
    switch (settings.settings_view->selected_display_item) {
    case DISPLAY_MENU_SCREEN_OFF: {
      const char *items[] = {
          app_i18n_text(APP_I18N_SETTINGS_1_MINUTE),
          app_i18n_text(APP_I18N_SETTINGS_5_MINUTES),
          app_i18n_text(APP_I18N_SETTINGS_10_MINUTES),
          app_i18n_text(APP_I18N_SETTINGS_NEVER)};
      settings_view_show_selection_list(
          settings.settings_view, app_i18n_text(APP_I18N_SETTINGS_SCREEN_OFF),
          items, 4);
      break;
    }
    case DISPLAY_MENU_SCREEN_DIM: {
      const char *items[] = {
          app_i18n_text(APP_I18N_SETTINGS_10_SECONDS),
          app_i18n_text(APP_I18N_SETTINGS_30_SECONDS),
          app_i18n_text(APP_I18N_SETTINGS_1_MINUTE),
          app_i18n_text(APP_I18N_SETTINGS_NEVER)};
      settings_view_show_selection_list(
          settings.settings_view, app_i18n_text(APP_I18N_SETTINGS_SCREEN_DIM),
          items, 4);
      break;
    }
    case DISPLAY_MENU_BRIGHTNESS:
      settings_view_open_brightness_menu(settings.settings_view);
      break;
    case DISPLAY_MENU_AUTO_POWER_OFF: {
      const char *items[] = {
          app_i18n_text(APP_I18N_SETTINGS_10_MINUTES),
          app_i18n_text(APP_I18N_SETTINGS_30_MINUTES),
          app_i18n_text(APP_I18N_SETTINGS_1_HOUR),
          app_i18n_text(APP_I18N_SETTINGS_1_5_HOURS),
          app_i18n_text(APP_I18N_SETTINGS_NEVER)};
      settings_view_show_selection_list(
          settings.settings_view, app_i18n_text(APP_I18N_SETTINGS_POWER_OFF),
          items, 5);
      break;
    }
    default:
      break;
    }
  } else if (settings.settings_view->view_mode ==
             SETTINGS_VIEW_MODE_VOLUME_ADJUST) {
    PM_LOG_INFO("Volume adjust: %d", system_get_volume());
  }
#ifdef CONFIG_APP_ENABLE_GAMES
  else if (settings.settings_view->view_mode == SETTINGS_VIEW_MODE_APP_MENU) {
    settings_view_app_menu_select(settings.settings_view);
    switch (settings.settings_view->selected_app_item) {
    case APP_MENU_GAME_LIMIT: {
      const char *items[] = {
          app_i18n_text(APP_I18N_SETTINGS_GAME_BANNED),
          app_i18n_text(APP_I18N_SETTINGS_10_MINUTES),
          app_i18n_text(APP_I18N_SETTINGS_20_MINUTES),
          app_i18n_text(APP_I18N_SETTINGS_30_MINUTES),
          app_i18n_text(APP_I18N_SETTINGS_1_HOUR),
          app_i18n_text(APP_I18N_SETTINGS_1_5_HOURS),
          app_i18n_text(APP_I18N_SETTINGS_2_HOURS),
          app_i18n_text(APP_I18N_SETTINGS_4_HOURS),
          app_i18n_text(APP_I18N_SETTINGS_GAME_UNLIMITED)};
      settings_view_show_selection_list(
          settings.settings_view, app_i18n_text(APP_I18N_SETTINGS_GAME_LIMIT),
          items, AA_LIMIT_OPTION_COUNT);
      break;
    }
    default:
      break;
    }
  }
#endif
  else if (settings.settings_view->view_mode == SETTINGS_VIEW_MODE_ABOUT) {
    switch (settings.settings_view->selected_about_item) {
    case ABOUT_MENU_INFO:
      break;
    case ABOUT_MENU_CHECK_UPDATE:
      PM_LOG_INFO("Check update triggered by key press");
      system_check_for_update();
      toast_open(3000, app_i18n_text(APP_I18N_TOAST_CHECK_UPDATE));
      break;
    case ABOUT_MENU_FACTORY_RESET:
      dialog_yes_no_open(
          app_i18n_text(APP_I18N_DIALOG_FACTORY_RESET_TITLE),
          app_i18n_text(APP_I18N_DIALOG_FACTORY_RESET_MESSAGE),
          factory_reset_confirm_callback, NULL);
      break;
    default:
      break;
    }
  }
}

static void onoff_select_from_list(void) {
  if (!settings.settings_view ||
      settings.settings_view->view_mode != SETTINGS_VIEW_MODE_SELECTION_LIST)
    return;
  int selected = settings.settings_view->selection_list_selected_index;
  if (settings.settings_view->selection_list_parent_mode ==
          SETTINGS_VIEW_MODE_DISPLAY_MENU &&
      settings.settings_view->selected_display_item == DISPLAY_MENU_SCREEN_OFF) {
    int seconds_values[] = {60, 300, 600, 0};
    settings.settings_view->screen_off_time_seconds = seconds_values[selected];
    system_set_screen_off_time_seconds(
        settings.settings_view->screen_off_time_seconds);
    settings_view_update_screen_off_text(settings.settings_view);
  } else if (settings.settings_view->selection_list_parent_mode ==
                 SETTINGS_VIEW_MODE_DISPLAY_MENU &&
             settings.settings_view->selected_display_item ==
                 DISPLAY_MENU_SCREEN_DIM) {
    int seconds_values[] = {10, 30, 60, 0};
    settings.settings_view->screen_dim_time_seconds = seconds_values[selected];
    system_set_screen_dim_time_seconds(
        settings.settings_view->screen_dim_time_seconds);
    settings_view_update_screen_dim_text(settings.settings_view);
  } else if (settings.settings_view->selection_list_parent_mode ==
                 SETTINGS_VIEW_MODE_DISPLAY_MENU &&
             settings.settings_view->selected_display_item ==
                 DISPLAY_MENU_AUTO_POWER_OFF) {
    int seconds_values[] = {600, 1800, 3600, 5400, 0};
    settings.settings_view->auto_power_off_time_seconds =
        seconds_values[selected];
    system_set_auto_power_off_time_seconds(
        settings.settings_view->auto_power_off_time_seconds);
    settings_view_update_auto_power_off_time_text(settings.settings_view);
  }
#ifdef CONFIG_APP_ENABLE_GAMES
  else if (settings.settings_view->selection_list_parent_mode ==
               SETTINGS_VIEW_MODE_APP_MENU &&
           settings.settings_view->selected_app_item == APP_MENU_GAME_LIMIT) {
    anti_addiction_set_limit((anti_addiction_limit_t)selected);
    settings_view_update_game_limit_text(settings.settings_view);
  }
#endif
  settings_view_hide_selection_list(settings.settings_view);
}

static void network_mode_confirm_callback(dialog_yes_no_result_t result,
                                          void *user_data) {
  if (result == DIALOG_YES_NO_RESULT_YES) {
    settings.settings_view->is_wifi_mode =
        (pending_network_mode == NETWORK_MODE_WIFI);
    toast_open(3000, app_i18n_text(APP_I18N_TOAST_SWITCH_NETWORK));
    settings_view_update_network_mode_text(settings.settings_view);
    system_set_network_mode(pending_network_mode);
    PM_LOG_INFO("Network mode switched to: %s",
                settings.settings_view->is_wifi_mode ? "WiFi" : "4G");
  }
}

static void factory_reset_confirm_callback(dialog_yes_no_result_t result,
                                           void *user_data) {
  if (result == DIALOG_YES_NO_RESULT_YES) {
    PM_LOG_INFO("Factory reset confirmed");
    toast_open(3000, app_i18n_text(APP_I18N_TOAST_FACTORY_RESETTING));
    if (system_factory_reset()) {
      PM_LOG_INFO("Factory reset successful, system will reboot");
      // toast_open(2000, "恢复成功，即将重启...");
    } else {
      PM_LOG_ERROR("Factory reset failed");
      toast_open(3000, app_i18n_text(APP_I18N_TOAST_FACTORY_RESET_FAILED));
    }
  } else {
    PM_LOG_INFO("Factory reset cancelled");
  }
}

static void on_view_load(page_base_t *self) {
  settings.settings_view = settings_view_create(self->root);
  const bool gnss_available = system_get_network_mode() == NETWORK_MODE_4G &&
                              system_gnss_is_supported();
  settings_view_set_gnss_available(settings.settings_view, gnss_available);
  statusbar_appear(true);
}

static void on_view_did_load(page_base_t *self) {}

static void on_view_will_appear(page_base_t *self) {}

static void on_view_did_appear(page_base_t *self) {
  key_event_init();
  toast_open(3000, app_i18n_text(APP_I18N_TOAST_DOUBLE_POWER_BACK));
}

static void on_view_will_disappear(page_base_t *self) { key_event_deinit(); }

static void on_view_did_disappear(page_base_t *self) {}

static void on_view_did_unload(page_base_t *self) {
  settings_view_delete(settings.settings_view);
}

static void on_custom_attr_config(page_base_t *self) {
  page_set_custom_cache_enable(self, false);
  page_set_custom_load_anim_type(self, LOAD_ANIM_MOVE_TOP, 0,
                                 lv_anim_path_step);
}

static page_vtable_t page_param = {
    .on_custom_attr_config = on_custom_attr_config,
    .on_view_load = on_view_load,
    .on_view_did_load = on_view_did_load,
    .on_view_will_appear = on_view_will_appear,
    .on_view_did_appear = on_view_did_appear,
    .on_view_will_disappear = on_view_will_disappear,
    .on_view_did_disappear = on_view_did_disappear,
    .on_view_did_unload = on_view_did_unload,
};

page_vtable_t *settings_create(const char *name) {
  settings.page_param = &page_param;
  settings.name = name;
  return &page_param;
}

void settings_page_refresh_theme(void) {
  if (settings.settings_view) {
    settings_view_refresh_theme(settings.settings_view);
  }
}
