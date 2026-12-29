#include "ota_upgrade.h"
#include "../../app_i18n.h"
#include "../../system.h"
#include "../page.h"
#include "../statusbar/statusbar.h"
#include "../toast/toast.h"
#include "../volume_bar/volume_bar.h"
#include "ota_upgrade_view.h"
#include <src/core/lv_obj.h>
#include <src/core/lv_obj_style.h>
#include <src/misc/lv_anim.h>
#include <src/misc/lv_anim_timeline.h>
#include <src/misc/lv_text_private.h>
#include <src/misc/lv_timer.h>
#include <stdbool.h>
#include <stdio.h>

static ota_upgrade_t ota_upgrade;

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
    toast_open(2000, app_i18n_text(APP_I18N_TOAST_REBOOTING));
    system_reboot();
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
    // page_back();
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
  ota_upgrade.ota_upgrade_view = ota_upgrade_view_create(self->root);
  statusbar_appear(true);
}

/* Page load complete */
static void on_view_did_load(page_base_t *self) {}

/* Page will be displayed soon  */
static void on_view_will_appear(page_base_t *self) {}

/* The page is displayed  */
static void on_view_did_appear(page_base_t *self) { key_event_init(); };

/* Page is about to disappear */
static void on_view_will_disappear(page_base_t *self) {
  // lv_anim_timeline_start(ota_upgrade.ota_upgrade_view->ui.anim_timeline);
  key_event_deinit();
}

/* Page disappeared complete  */
static void on_view_did_disappear(page_base_t *self) {}

/* Page uninstall complete  */
static void on_view_did_unload(page_base_t *self) {
  ota_upgrade_view_delete(ota_upgrade.ota_upgrade_view);
  ota_upgrade.ota_upgrade_view = NULL;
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

page_vtable_t *ota_upgrade_create(const char *name) {
  ota_upgrade.page_param = &page_param;
  ota_upgrade.name = name;

  return &page_param;
}

void ota_upgrade_set_msg_fmt(const char *msg, ...) {
  if (ota_upgrade.ota_upgrade_view == NULL ||
      ota_upgrade.ota_upgrade_view->ui.label_msg == NULL) {
    return;
  }
  lv_obj_remove_flag(ota_upgrade.ota_upgrade_view->ui.label_msg,
                     LV_OBJ_FLAG_HIDDEN);

  va_list args;
  va_start(args, msg);
  const char *text_fmt = lv_text_set_text_vfmt(msg, args);
  va_end(args);
  lv_label_set_text(ota_upgrade.ota_upgrade_view->ui.label_msg, text_fmt);
  lv_free((void *)text_fmt);
}
void ota_upgrade_update_progress(uint8_t progress) {
  if (progress > 100 || ota_upgrade.ota_upgrade_view == NULL ||
      ota_upgrade.ota_upgrade_view->ui.progress_bar == NULL ||
      ota_upgrade.ota_upgrade_view->ui.progress_label == NULL) {
    return;
  }
  lv_obj_remove_flag(ota_upgrade.ota_upgrade_view->ui.progress_bar,
                     LV_OBJ_FLAG_HIDDEN);
  lv_obj_remove_flag(ota_upgrade.ota_upgrade_view->ui.progress_label,
                     LV_OBJ_FLAG_HIDDEN);

  lv_bar_set_value(ota_upgrade.ota_upgrade_view->ui.progress_bar, progress,
                   LV_ANIM_ON);
  lv_label_set_text_fmt(ota_upgrade.ota_upgrade_view->ui.progress_label, "%d%%",
                        progress);
}
