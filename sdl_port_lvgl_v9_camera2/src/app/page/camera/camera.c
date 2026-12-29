#include "camera.h"
#include "../../app_i18n.h"
#include "../../system.h"
#include "../ai_chat_floating/ai_chat_floating.h"
#include "../app_floating_menu/app_floating_menu.h"
#include "../page.h"
#include "../statusbar/statusbar.h"
#include "../toast/toast.h"
#include "../volume_bar/volume_bar.h"
#include "camera_model.h"
#include "camera_view.h"
#include <src/core/lv_obj_style.h>
#include <src/misc/lv_anim.h>
#include <src/misc/lv_anim_timeline.h>
#include <src/misc/lv_timer.h>
#include <stdbool.h>
#include <stdio.h>

static camera_t camera;

#define CAMERA_SLEEP_TIMEOUT_MS (60 * 1000)
#define CAMERA_SLEEP_CHECK_PERIOD_MS 1000

static void camera_reset_activity_tick(void) {
  camera.last_activity_tick = lv_tick_get();
}

static void camera_enter_sleep(void) {
  if (camera.is_sleeping) {
    return;
  }
  if(ai_chat_floating_is_open()){
    camera_reset_activity_tick();
    return;
  }
  camera.is_sleeping = true;
  system_close_camera();
  if (camera.camera_view != NULL) {
    camera_view_show_sleep(camera.camera_view);
  }
  toast_open(1500, app_i18n_text(APP_I18N_CAMERA_SLEEP_TOAST));
}

static void camera_exit_sleep(void) {
  if (!camera.is_sleeping) {
    return;
  }
  if(ai_chat_floating_is_open()){
    camera_reset_activity_tick();
    return;
  }
  camera.is_sleeping = false;
  system_open_camera();
  camera_reset_activity_tick();
  if (camera.camera_view != NULL) {
    camera_view_hide_sleep(camera.camera_view);
    lv_image_dsc_t *img_dsc = system_get_camera_frame();
    if (img_dsc != NULL) {
      lv_image_set_src(camera.camera_view->ui.image, img_dsc);
    }
  }
  toast_open(1200, app_i18n_text(APP_I18N_CAMERA_WAKE_TOAST));
}

static bool camera_handle_activity_and_wake(void) {
  camera_reset_activity_tick();
  if (camera.is_sleeping) {
    camera_exit_sleep();
    return true;
  }
  return false;
}

static void camera_sleep_timer_cb(lv_timer_t *timer) {
  LV_UNUSED(timer);
  if (camera.is_sleeping) {
    return;
  }
  if (camera.camera_view == NULL) {
    return;
  }
  if (lv_tick_elaps(camera.last_activity_tick) >= CAMERA_SLEEP_TIMEOUT_MS) {
    camera_enter_sleep();
  }
}

/* ↓↓↓按键事件回调 */
static key_event_cb_t key_cbs;
static void key_up_cb(key_btn_event_t e) {
  if (camera_handle_activity_and_wake()) {
    return;
  }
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
  if (camera_handle_activity_and_wake()) {
    return;
  }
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
  if (camera_handle_activity_and_wake()) {
    return;
  }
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
  if (camera_handle_activity_and_wake()) {
    return;
  }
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
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    PM_LOG_INFO("onoff click");
    if (camera_handle_activity_and_wake()) {
      return;
    }
    // if (system_get_ai_chat_state() == AI_CHAT_STATE_IDLE &&
    //     ai_chat_floating_is_open() == false) {
    //   system_toggle_ai_chat_mode();
    // }
    // system_take_photo();
    app_floating_menu_open();
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("onoff double click");
    // page_back();
    break;
  case KEY_BTN_EVENT_LONG_PRESS:
    PM_LOG_INFO("onoff long press");
    // if(page_last_has_name("menu")){
    //   page_pop_until("menu");
    // }else{
    //   page_start("menu");
    // }
    // app_floating_menu_open();
    break;
  default:
    break;
  }
}
static void key_take_cb(key_btn_event_t e) {
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    PM_LOG_INFO("take click");
    if (camera_handle_activity_and_wake()) {
      return;
    }
    // ai_chat_floating_open_with_chat_text(
    //     "现在你可以向我提问，比如：拍一张照片。现在这张照片是什么？");
    system_take_photo();
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("take double click");
    page_back();
    // if (page_last_has_name("ai_chat")) {
    //   page_pop_until("ai_chat");
    // } else {
    //   page_start("ai_chat");
    // }
    break;
  case KEY_BTN_EVENT_LONG_PRESS:
    PM_LOG_INFO("take long press");
    // if(page_last_has_name("menu")){
    //   page_pop_until("menu");
    // }else{
    //   page_start("menu");
    // }
    // app_floating_menu_open();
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
  camera.camera_view = camera_view_create(self->root);
  camera.camera_model = camera_model_init();
  // if(ai_chat_floating_is_open()){
  //   ai_chat_floating_close();
  //   system_set_ai_chat_mode_idle();
  // }
  statusbar_appear(false);
  // lv_obj_fade_in(camera.camera_view->ui.cont, 0, 500);
  printf("相机页，加载:page:%p,view%p\n", self, camera.camera_view);
  camera.sleep_timer = lv_timer_create(camera_sleep_timer_cb,
                                       CAMERA_SLEEP_CHECK_PERIOD_MS, NULL);
  lv_timer_pause(camera.sleep_timer);
}

/* Page load complete */
static void on_view_did_load(page_base_t *self) {}

/* Page will be displayed soon  */
static void on_view_will_appear(page_base_t *self) {
  // if(system_music_is_playing()){
  //   system_music_pause();
  // }
  // if (system_get_ai_chat_state() == AI_CHAT_STATE_SPEAKING ||
  //     system_get_ai_chat_state() == AI_CHAT_STATE_LISTENING) {
  //   // ai_chat_floating_open();
  //   system_set_ai_chat_mode_idle();
  // }
  if (ai_chat_floating_is_open()) {
    system_set_ai_chat_mode_idle();
    ai_chat_floating_close();
  }

  toast_open(2000, app_i18n_text(APP_I18N_CAMERA_HELP));
}

/* The page is displayed  */
static void on_view_did_appear(page_base_t *self) {
  camera.is_sleeping = false;
  if (camera.camera_view != NULL) {
    camera_view_hide_sleep(camera.camera_view);
  }
  key_event_init();
  system_open_camera();
  lv_image_dsc_t *img_dsc = system_get_camera_frame();
  if (img_dsc != NULL) {
    lv_image_set_src(camera.camera_view->ui.image, img_dsc); // 更新一帧
  }
  camera_reset_activity_tick();
  if (camera.sleep_timer != NULL) {
    lv_timer_resume(camera.sleep_timer);
  }
};

/* Page is about to disappear */
static void on_view_will_disappear(page_base_t *self) {
  // lv_anim_timeline_start(camera.camera_view->ui.anim_timeline);
  system_close_camera();
  key_event_deinit();
  if (camera.sleep_timer != NULL) {
    lv_timer_pause(camera.sleep_timer);
  }
}

/* Page disappeared complete  */
static void on_view_did_disappear(page_base_t *self) {}

/* Page uninstall complete  */
static void on_view_did_unload(page_base_t *self) {
  if (camera.sleep_timer != NULL) {
    lv_timer_delete(camera.sleep_timer);
    camera.sleep_timer = NULL;
  }
  camera_model_deinit(camera.camera_model);
  camera_view_delete(camera.camera_view);
  camera.camera_view = NULL;
  printf("相机页，卸载:page:%p,view%p\n", self, camera.camera_view);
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

page_vtable_t *camera_create(const char *name) {
  camera.page_param = &page_param;
  camera.name = name;

  return &page_param;
}

// lv_obj_t *camera_get_image_obj() {
//   if (camera.camera_view == NULL) {
//     return NULL;
//   }
//   return camera.camera_view->ui.image;
// }
