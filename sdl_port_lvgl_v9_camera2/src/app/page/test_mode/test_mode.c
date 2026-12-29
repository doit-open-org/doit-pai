#include "test_mode.h"
#include "../../app_i18n.h"
#include "../../system.h"
#include "../ai_chat_floating/ai_chat_floating.h"
#include "../dialog_yes_no/dialog_yes_no.h"
#include "../page.h"
#include "../statusbar/statusbar.h"
#include "../toast/toast.h"
#include "../volume_bar/volume_bar.h"
#include "test_mode_view.h"
#include <src/core/lv_obj_style.h>
#include <src/misc/lv_anim.h>
#include <src/misc/lv_anim_timeline.h>
#include <src/misc/lv_timer.h>
#include <stdbool.h>
#include <stdio.h>

static test_mode_t test_mode;

/* ↓↓↓按键事件回调 */
static key_event_cb_t key_cbs;
static void key_any_cb(key_btn_event_t e) {}
static void key_up_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    PM_LOG_INFO("up click");
    volume_bar_volume_up();
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("up double click");
    break;
  default:
    break;
  }
}

static void factory_dialog_cb(dialog_yes_no_result_t result, void *user_data) {
  if (result == DIALOG_YES_NO_RESULT_YES) {
    system_factory_reset();
  } else {
    toast_open(2000, app_i18n_text(APP_I18N_TEST_RESET_CANCELLED));
  }
}
static void key_down_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    PM_LOG_INFO("down click");
    volume_bar_volume_down();
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("down double click");
    break;
  case KEY_BTN_EVENT_LONG_PRESS:
    dialog_yes_no_open(app_i18n_text(APP_I18N_TEST_RESET_TITLE),
                       app_i18n_text(APP_I18N_TEST_RESET_MESSAGE),
                       factory_dialog_cb, NULL);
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
    // if (system_get_ai_chat_state() == AI_CHAT_STATE_IDLE &&
    //     ai_chat_floating_is_open() == false) {
    //   system_toggle_ai_chat_mode();
    // }
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("onoff double click");
    // page_back();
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
    // system_take_photo();
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("take double click");
    // page_back();
    toast_open(2000, app_i18n_text(APP_I18N_TOAST_REBOOTING));
    system_reboot();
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
  page_set_custom_cache_enable(self, false);
  page_set_custom_load_anim_type(self, LOAD_ANIM_NONE, 0,
                                 lv_anim_path_step);
}

/* Page load */
static void on_view_load(page_base_t *self) {
  test_mode.test_mode_view = test_mode_view_create(self->root);
  statusbar_appear(false);
  printf("test_mode，加载:page:%p,view%p\n", self, test_mode.test_mode_view);
}

/* Page load complete */
static void on_view_did_load(page_base_t *self) {}

/* Page will be displayed soon  */
static void on_view_will_appear(page_base_t *self) {
  // if(system_music_is_playing()){
  //   system_music_pause();
  // }
}

/* The page is displayed  */
static void on_view_did_appear(page_base_t *self) {
  key_event_init();
  system_open_camera();
};

/* Page is about to disappear */
static void on_view_will_disappear(page_base_t *self) {
  // lv_anim_timeline_start(test_mode.test_mode_view->ui.anim_timeline);
  key_event_deinit();
}

/* Page disappeared complete  */
static void on_view_did_disappear(page_base_t *self) { system_close_camera(); }

/* Page uninstall complete  */
static void on_view_did_unload(page_base_t *self) {
  test_mode_view_delete(test_mode.test_mode_view);
  test_mode.test_mode_view = NULL;
  printf("相机页，卸载:page:%p,view%p\n", self, test_mode.test_mode_view);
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

page_vtable_t *test_mode_create(const char *name) {
  test_mode.page_param = &page_param;
  test_mode.name = name;

  return &page_param;
}

lv_obj_t *test_mode_get_image_obj() {
  if (test_mode.test_mode_view == NULL) {
    return NULL;
  }
  return test_mode.test_mode_view->ui.image;
}
