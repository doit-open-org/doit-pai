#ifndef __CAMERA_VIEW_H__
#define __CAMERA_VIEW_H__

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
    lv_obj_t *sleep_label;
  } ui;
  lv_timer_t *update_timer;
} camera_view_t;

camera_view_t *camera_view_create(lv_obj_t *root);
void camera_view_delete(camera_view_t *self);
void camera_view_show_sleep(camera_view_t *self);
void camera_view_hide_sleep(camera_view_t *self);

#endif
