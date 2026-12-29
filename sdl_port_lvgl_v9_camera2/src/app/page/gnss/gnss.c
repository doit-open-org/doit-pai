#include "gnss.h"

#include "../../system.h"
#include "../page.h"
#include "../statusbar/statusbar.h"
#include "gnss_view.h"

#ifdef ESP_PLATFORM
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#endif

static struct {
  const char *name;
  gnss_view_t *view;
} gnss;

static key_event_cb_t key_cbs;

#ifdef ESP_PLATFORM
static TaskHandle_t location_poll_task;
static volatile bool location_polling;
static volatile bool restart_location_polling;

static void location_poll_task_entry(void *arg) {
  (void)arg;
  while (location_polling) {
    system_gnss_refresh();
    if (!location_polling) {
      break;
    }
    system_lbs_refresh();
    for (int i = 0; i < 5 && location_polling; ++i) {
      vTaskDelay(pdMS_TO_TICKS(1000));
    }
  }
  location_poll_task = NULL;
  if (restart_location_polling) {
    restart_location_polling = false;
    location_polling = true;
    xTaskCreate(location_poll_task_entry, "location_poll", 4096, NULL, 5,
                &location_poll_task);
  }
  vTaskDelete(NULL);
}

static void start_location_polling(void) {
  if (location_poll_task == NULL) {
    location_polling = true;
    xTaskCreate(location_poll_task_entry, "location_poll", 4096, NULL, 5,
                &location_poll_task);
  } else if (!location_polling) {
    restart_location_polling = true;
  }
}

static void stop_location_polling(void) {
  restart_location_polling = false;
  location_polling = false;
}
#else
static void start_location_polling(void) {}
static void stop_location_polling(void) {}
#endif

static void key_up_cb(key_btn_event_t event) {
  if (event == KEY_BTN_EVENT_CLICK) {
    gnss_view_page_up(gnss.view);
  }
}

static void key_down_cb(key_btn_event_t event) {
  if (event == KEY_BTN_EVENT_CLICK) {
    gnss_view_page_down(gnss.view);
  }
}

static void key_left_cb(key_btn_event_t event) {
  if (event == KEY_BTN_EVENT_CLICK || event == KEY_BTN_EVENT_DOUBLE_CLICK) {
    page_back();
  }
}

static void key_right_cb(key_btn_event_t event) {
  if (event == KEY_BTN_EVENT_CLICK) {
    gnss_view_refresh(gnss.view);
  }
}

static void key_onoff_cb(key_btn_event_t event) {
  if (event == KEY_BTN_EVENT_CLICK) {
    gnss_view_toggle_power(gnss.view);
  } else if (event == KEY_BTN_EVENT_DOUBLE_CLICK) {
    page_back();
  }
}

static void key_take_cb(key_btn_event_t event) {
  if (event == KEY_BTN_EVENT_CLICK) {
    gnss_view_refresh(gnss.view);
  }
}

static void on_custom_attr_config(page_base_t *self) {
  page_set_custom_cache_enable(self, false);
  page_set_custom_load_anim_type(self, LOAD_ANIM_MOVE_TOP, 0,
                                 lv_anim_path_step);
}

static void on_view_load(page_base_t *self) {
  // GNSS is a dense, read-only monitor; use the status bar's space for data.
  statusbar_appear(false);
  gnss.view = gnss_view_create(self->root);
}

static void on_view_did_load(page_base_t *self) { (void)self; }

static void on_view_will_appear(page_base_t *self) { (void)self; }

static void on_view_did_appear(page_base_t *self) {
  (void)self;
  key_cbs.key_up_cb = key_up_cb;
  key_cbs.key_down_cb = key_down_cb;
  key_cbs.key_left_cb = key_left_cb;
  key_cbs.key_right_cb = key_right_cb;
  key_cbs.key_onoff_cb = key_onoff_cb;
  key_cbs.key_take_cb = key_take_cb;
  page_set_key_event_cb_normal(&key_cbs);
  system_gnss_start();
  system_gnss_monitor_start();
  start_location_polling();
  gnss_view_update(gnss.view);
}

static void on_view_will_disappear(page_base_t *self) {
  (void)self;
  page_set_key_event_cb_normal(NULL);
  stop_location_polling();
  system_gnss_monitor_stop();
}

static void on_view_did_disappear(page_base_t *self) { (void)self; }

static void on_view_did_unload(page_base_t *self) {
  (void)self;
  gnss_view_delete(gnss.view);
  gnss.view = NULL;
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

page_vtable_t *gnss_create(const char *name) {
  gnss.name = name;
  return &page_param;
}
