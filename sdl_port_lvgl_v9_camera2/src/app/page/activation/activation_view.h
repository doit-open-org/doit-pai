#ifndef __ACTIVATION_VIEW_H__
#define __ACTIVATION_VIEW_H__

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
  } ui;
  lv_timer_t *check_timer;
} activation_view_t;

activation_view_t *activation_view_create(lv_obj_t *root);
void activation_view_delete(activation_view_t *self);

#endif