#ifndef __camera_chat_VIEW_H__
#define __camera_chat_VIEW_H__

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
    lv_obj_t *label;
  } ui;
  lv_timer_t* state_check_timer;
  lv_timer_t* camera_update_timer;
  bool is_first_check;
} camera_chat_view_t;

camera_chat_view_t *camera_chat_view_create(lv_obj_t *root);
void camera_chat_view_delete(camera_chat_view_t *self);

#endif