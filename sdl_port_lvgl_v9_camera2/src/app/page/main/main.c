#include "main.h"
#include "../../app_i18n.h"
#include "../../system.h"
#include "main_config.h"
#include "main_model.h"
#include "main_view.h"

#include "../../resource/resource_pool.h"
#include "../page.h"
#include "../statusbar/statusbar.h"
#include "../volume_bar/volume_bar.h"
#include <src/misc/lv_anim_timeline.h>
#include <src/misc/lv_timer.h>
#include <stdio.h>
#include <string.h>

static main_t main;

/* ↓↓↓按键事件回调 */
static key_event_cb_t key_cbs;
static void key_any_cb(key_btn_event_t e) {
  //  PM_LOG_INFO("any");
}
static void key_up_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    PM_LOG_INFO("up press");
    volume_bar_volume_up();
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("up double click");
    break;
  default:
    break;
  }
}
static void key_down_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    PM_LOG_INFO("down press");
    volume_bar_volume_down();
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("down double click");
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
    if (main.main_view != NULL &&
        (lv_anim_timeline_get_progress(main.main_view->anim_timeline) == 0 ||
         lv_anim_timeline_get_progress(main.main_view->anim_timeline) ==
             LV_ANIM_TIMELINE_PROGRESS_MAX)) {
      main.main_view->last_anim_value = CONT_WIDTH * 3 / 2;
      lv_anim_timeline_pause(main.main_view->anim_timeline);
      lv_anim_timeline_set_progress(main.main_view->anim_timeline,
                                    LV_ANIM_TIMELINE_PROGRESS_MAX);
      lv_anim_timeline_set_reverse(main.main_view->anim_timeline, true);
      lv_anim_timeline_start(main.main_view->anim_timeline);
    }
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("left double click");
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
    if (main.main_view != NULL &&
        (lv_anim_timeline_get_progress(main.main_view->anim_timeline) == 0 ||
         lv_anim_timeline_get_progress(main.main_view->anim_timeline) ==
             LV_ANIM_TIMELINE_PROGRESS_MAX)) {
      main.main_view->last_anim_value = 0;
      lv_anim_timeline_pause(main.main_view->anim_timeline);
      lv_anim_timeline_set_progress(main.main_view->anim_timeline, 0);
      lv_anim_timeline_set_reverse(main.main_view->anim_timeline, false);
      lv_anim_timeline_start(main.main_view->anim_timeline);
    }
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("right double click");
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
    const char *current_select_text =
        main.main_view->texts[main.main_view->current_select_index];
    PM_LOG_INFO("%s", current_select_text);
    if (strcmp(current_select_text, app_i18n_text(APP_I18N_MAIN_AI_CHAT)) == 0) {
      PM_LOG_INFO("ai对话");
      page_start("ai_chat");
    } else if (strcmp(current_select_text, app_i18n_text(APP_I18N_MAIN_AI_CAMERA)) == 0) {
      PM_LOG_INFO("AI相机");
      page_start("camera");
      // } else if (strcmp(current_select_text, "AI视觉提问") == 0) {
      //   PM_LOG_INFO("AI视觉提问");
      //   page_start("camera_realtime");
    } else if (strcmp(current_select_text, app_i18n_text(APP_I18N_MAIN_MUSIC)) == 0) {
      PM_LOG_INFO("音乐");
      page_start("music");
    } else if (strcmp(current_select_text, app_i18n_text(APP_I18N_MAIN_GALLERY)) == 0) {
      PM_LOG_INFO("相册");
      page_start("gallery");
#ifdef CONFIG_APP_ENABLE_GAMES
    } else if (strcmp(current_select_text, app_i18n_text(APP_I18N_MAIN_GAME)) == 0) {
      PM_LOG_INFO("游戏");
      page_start("flappy_bird");
#endif
    } else if (strcmp(current_select_text, app_i18n_text(APP_I18N_MAIN_SETTINGS)) == 0) {
      PM_LOG_INFO("设置");
      page_start("settings");
    }
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("onoff double click");
    page_back();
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
    page_start("camera");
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
/* ↑↑↑按键事件回调 */

static void on_custom_attr_config(page_base_t *self) {
  page_set_custom_cache_enable(self, true);
  page_set_custom_load_anim_type(self, LOAD_ANIM_MOVE_TOP, 400,
                                 lv_anim_path_ease_in);
}

/* Page load */
static void on_view_load(page_base_t *self) {
  main_model_init();
  main.main_view = main_view_create(self->root);
}

/* Page load complete */
static void on_view_did_load(page_base_t *self) {}

/* Page will be displayed soon  */
static void on_view_will_appear(page_base_t *self) {}

/* The page is displayed  */
static void on_view_did_appear(page_base_t *self) {
  statusbar_appear(true);
  key_event_init();
  // lv_timer_resume(main.main_view->update_timer);
}

/* Page is about to disappear */
static void on_view_will_disappear(page_base_t *self) { key_event_deinit(); }

/* Page disappeared complete  */
static void on_view_did_disappear(page_base_t *self) {
  // lv_timer_pause(main.main_view->update_timer);
}

/* Page uninstall complete  */
static void on_view_did_unload(page_base_t *self) {
  main_model_deinit();
  main_view_delete(main.main_view);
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

page_vtable_t *main_create(const char *name) {
  main.page_param = &page_param;
  main.name = name;

  return &page_param;
}
