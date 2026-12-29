#include "usb_msc.h"
#include "../../system.h"
#include "../page.h"
#include "../statusbar/statusbar.h"
#include "../volume_bar/volume_bar.h"
#include "usb_msc_view.h"
#include <src/core/lv_obj_style.h>
#include <src/misc/lv_anim.h>
#include <src/misc/lv_anim_timeline.h>
#include <src/misc/lv_timer.h>
#include <stdbool.h>
#include <stdio.h>

static usb_msc_t usb_msc;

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
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("onoff double click");
    // page_back();
    system_exit_usb_msc_mode();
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
  page_set_custom_cache_enable(self, false);
  page_set_custom_load_anim_type(self, LOAD_ANIM_NONE, 0,
                                 lv_anim_path_step);
}

/* Page load */
static void on_view_load(page_base_t *self) {
  usb_msc.usb_msc_view = usb_msc_view_create(self->root);
  statusbar_appear(true);
  system_set_ai_chat_state(AI_CHAT_STATE_GAME_MODE);
}

/* Page load complete */
static void on_view_did_load(page_base_t *self) {}

/* Page will be displayed soon  */
static void on_view_will_appear(page_base_t *self) {}

/* The page is displayed  */
static void on_view_did_appear(page_base_t *self) {
  key_event_init();
  bool is_success = system_enter_usb_msc_mode();
  if (is_success == false) {
    system_exit_usb_msc_mode();
  }
};

/* Page is about to disappear */
static void on_view_will_disappear(page_base_t *self) {
  // lv_anim_timeline_start(usb_msc.usb_msc_view->ui.anim_timeline);
  key_event_deinit();
}

/* Page disappeared complete  */
static void on_view_did_disappear(page_base_t *self) {
  system_exit_usb_msc_mode();
}

/* Page uninstall complete  */
static void on_view_did_unload(page_base_t *self) {
  usb_msc_view_delete(usb_msc.usb_msc_view);
  usb_msc.usb_msc_view = NULL;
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

page_vtable_t *usb_msc_create(const char *name) {
  usb_msc.page_param = &page_param;
  usb_msc.name = name;

  return &page_param;
}

// void usb_msc_set_text(const char *text) {
//   if (!usb_msc.usb_msc_view) {
//     return;
//   }
//   lv_label_set_text(usb_msc.usb_msc_view->ui.label, text);
// }

// void usb_msc_set_text_fmt(const char *text, ...) {
//   if (!usb_msc.usb_msc_view) {
//     return;
//   }
//   va_list args;
//   va_start(args, text);
//   lv_label_set_text_fmt(usb_msc.usb_msc_view->ui.label,
//                         text, args);
//   va_end(args);
// }