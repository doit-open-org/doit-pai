#ifndef __LOCK_SCREEN_VIEW_H__
#define __LOCK_SCREEN_VIEW_H__

#include <src/misc/lv_types.h>
#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl/lvgl.h"
#endif
#include "../../utils/page_manager/inc/page_manager.h"

typedef struct {
  struct {
    lv_obj_t *cont;
    // lv_anim_timeline_t *anim_timeline;
  } ui;
  lv_timer_t *update_timer;
} lock_screen_view_t;

lock_screen_view_t *lock_screen_view_create(lv_obj_t *root);
void lock_screen_view_delete(lock_screen_view_t *self);
// void lock_screen_view_appear_anim_start(lock_screen_view_t *self, bool
// reverse);

#endif