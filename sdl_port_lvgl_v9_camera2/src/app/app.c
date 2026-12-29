#include "app.h"
#include "app_config.h"
#include "page/ai_chat_text/ai_chat_text.h"
#include "page/dialog_yes_no/dialog_yes_no.h"
#include "page/music/music.h"
#include "page/gnss/gnss.h"
#include "page/settings/settings.h"
#include "page/text_notification/text_notification.h"
#ifdef CONFIG_APP_ENABLE_GAMES
#include "anti_addiction.h"
#include "page/virtual_pet/virtual_pet.h"
#endif
#include "resource/colors.h"
#include <src/core/lv_obj_event.h>
#include <src/display/lv_display.h>
#include <src/lv_conf_internal.h>
#include <src/misc/lv_async.h>
#include <src/misc/lv_event.h>
#include <src/misc/lv_timer.h>
#include <src/misc/lv_types.h>
#include <src/themes/lv_theme.h>
#include <stdint.h>
#include <string.h>

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl/lvgl.h"
#endif

#include "page/page.h"
#include "page/statusbar/statusbar.h"

#include "resource/resource_pool.h"

static bool is_page_initialized = false;

void app_init(void) {
  resource_pool_init();

  app_set_theme_dark(LV_THEME_DEFAULT_DARK);
  lv_obj_set_style_text_font(lv_layer_top(), system_get_text_font(), 0);
  lv_obj_set_style_text_font(lv_layer_sys(), system_get_text_font(), 0);

  lv_obj_t *scr = lv_screen_active();
  lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(scr, color_background, 0);

  page_init();
  is_page_initialized = true;

  statusbar_create(lv_layer_sys());

  page_install("startup");
  // page_install("lock_screen");
  // page_install("main");
  page_install("ai_chat");
  page_install("camera");
  page_install("camera_chat");
  page_install("music");
  page_install("settings");
  page_install("activation");
  page_install("wifi_configuration");
  page_install("gallery");
  page_install("gnss");
  page_install("ai_chat_text");
  page_install("test_mode");
  page_install("vb6824_ota");
  page_install("ota_upgrade");
  page_install("text_notification");
  page_install("blufi_configuration");

#ifdef CONFIG_APP_ENABLE_GAMES
  page_install("flappy_bird");
  page_install("jumping");
  page_install("plane_shooter");
  page_install("mastermind");
  // page_install("virtual_pet");
  page_install("tetris");
  page_install("brick_breaker");
#endif

  page_install("usb_msc");

#ifdef CONFIG_APP_ENABLE_GAMES
  anti_addiction_init();
#endif

  page_start("startup");
}

void app_deinit(void) {}

void app_set_theme_dark(bool is_dark) {
  lv_display_t *display = lv_display_get_default();
  lv_theme_t *theme = lv_theme_default_init(
      display, lv_palette_main(LV_PALETTE_BLUE),
      lv_palette_main(LV_PALETTE_RED), is_dark, system_get_text_font());
  lv_display_set_theme(display, theme);
  if (is_page_initialized) {
    const char *current_page = page_get_current_name();
    if (current_page != NULL) {
      if (strcmp(current_page, "ai_chat_text") == 0) {
        ai_chat_refresh_style();
      }
      if (strcmp(current_page, "music") == 0) {
        music_page_refresh_theme();
      }
      if (strcmp(current_page, "settings") == 0) {
        settings_page_refresh_theme();
      }
      statusbar_refresh_theme(current_page);
    }
  }
}
