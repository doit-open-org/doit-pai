#include "camera_chat.h"
#include "../../app_i18n.h"
#include "../../system.h"
#include "../app_floating_menu/app_floating_menu.h"
#include "../page.h"
#include "../statusbar/statusbar.h"
#include "../volume_bar/volume_bar.h"
#include "../toast/toast.h"
#include "camera_chat_view.h"
#include <src/core/lv_obj_style.h>
#include <src/misc/lv_anim.h>
#include <src/misc/lv_anim_timeline.h>
#include <src/misc/lv_timer.h>
#include <stdbool.h>
#include <stdio.h>

static camera_chat_t camera;

/* ↓↓↓按键事件回调 */
static key_event_cb_t key_cbs;
static void key_any_cb(key_btn_event_t e) {}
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
    if (app_floating_menu_is_open() == false) {
      app_floating_menu_open();
    }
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
    // 如果正在说话，则打断，但不要切换到idle状态
    if (system_get_ai_chat_state() == AI_CHAT_STATE_SPEAKING) {
      system_toggle_ai_chat_mode();
    }
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("take double click");
    page_back();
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
  camera.camera_chat_view = camera_chat_view_create(self->root);
  statusbar_appear(false);
  printf("相机页，加载:page:%p,view%p\n", self, camera.camera_chat_view);
}

/* Page load complete */
static void on_view_did_load(page_base_t *self) {}

/* Page will be displayed soon  */
static void on_view_will_appear(page_base_t *self) {
  if (system_get_ai_chat_state() == AI_CHAT_STATE_IDLE) {
    system_toggle_ai_chat_mode();
  }
  toast_open(2000, app_i18n_text(APP_I18N_CAMERA_CHAT_HELP));
}

/* The page is displayed  */
static void on_view_did_appear(page_base_t *self) {
  key_event_init();
  system_open_camera();
  lv_image_dsc_t *img_dsc = system_get_camera_frame();
  if (img_dsc != NULL) {
    lv_image_set_src(camera.camera_chat_view->ui.image, img_dsc); // 更新一帧
  }
};

/* Page is about to disappear */
static void on_view_will_disappear(page_base_t *self) {
  // lv_anim_timeline_start(camera.camera_chat_view->ui.anim_timeline);
  system_close_camera();
  key_event_deinit();
  if (system_get_ai_chat_state() != AI_CHAT_STATE_IDLE) {
    system_set_ai_chat_mode_idle();
  }
}

/* Page disappeared complete  */
static void on_view_did_disappear(page_base_t *self) {
  // system_set_ai_chat_mode_idle();
}

/* Page uninstall complete  */
static void on_view_did_unload(page_base_t *self) {
  camera_chat_view_delete(camera.camera_chat_view);
  camera.camera_chat_view = NULL;
  printf("相机页，卸载:page:%p,view%p\n", self, camera.camera_chat_view);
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

page_vtable_t *camera_chat_create(const char *name) {
  camera.page_param = &page_param;
  camera.name = name;

  return &page_param;
}

// lv_obj_t *camera_chat_get_image_obj() {
//   if (camera.camera_chat_view == NULL) {
//     return NULL;
//   }
//   return camera.camera_chat_view->ui.image;
// }
