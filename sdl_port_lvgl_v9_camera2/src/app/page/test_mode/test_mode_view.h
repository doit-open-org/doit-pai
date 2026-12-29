#ifndef __TEST_MODE_VIEW_H__
#define __TEST_MODE_VIEW_H__

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl/lvgl.h"
#endif
#include "../../utils/page_manager/inc/page_manager.h"

typedef struct {
  struct {
    lv_obj_t *cont;
    lv_obj_t *image;
    lv_obj_t *label_4g_signal;
  } ui;
  lv_timer_t *update_timer;
} test_mode_view_t;

test_mode_view_t *test_mode_view_create(lv_obj_t *root);
void test_mode_view_delete(test_mode_view_t *self);

#endif