#include "startup.h"
#include "startup_view.h"

#include "../page.h"
#include "../statusbar/statusbar.h"
#include <src/misc/lv_timer.h>
#include <stdio.h>

static startup_t startup;

static void onTimer(lv_timer_t *timer) {
  page_base_t *page_base = (page_base_t *)lv_timer_get_user_data(timer);
  page_manager_t *manager = page_base->manager;

  statusbar_appear(true);

  page_start("ai_chat");
  lv_timer_delete(timer);
}

static void on_custom_attr_config(page_base_t *self) {
  page_set_custom_cache_enable(self, false);
  page_set_custom_load_anim_type(self, LOAD_ANIM_NONE, 0,
                                 lv_anim_path_step);
}

/* Page load */
static void on_view_load(page_base_t *self) {
  startup_view_create(self->root);
  // statusbar_set_mode(STATUS_BAR_MODE_NONE);
  lv_timer_t *timer = lv_timer_create(onTimer, STARTUP_DURATION, self);
  lv_timer_set_repeat_count(timer, 1);
}

/* Page load complete */
static void on_view_did_load(page_base_t *self) {}

/* Page will be displayed soon  */
static void on_view_will_appear(page_base_t *self) {
  startup_view_appear_anim_start(false);
}

/* The page is displayed  */
static void on_view_did_appear(page_base_t *self) {}

/* Page is about to disappear */
static void on_view_will_disappear(page_base_t *self) {}

/* Page disappeared complete  */
static void on_view_did_disappear(page_base_t *self) {}

/* Page uninstall complete  */
static void on_view_did_unload(page_base_t *self) { startup_view_delete(); }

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

page_vtable_t *startup_create(const char *name) {
  startup.page_param = &page_param;
  startup.name = name;

  return &page_param;
}
