#ifndef __text_notification_VIEW_H__
#define __text_notification_VIEW_H__

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl/lvgl.h"
#endif
#include "../../utils/page_manager/inc/page_manager.h"

typedef struct {
  struct {
    lv_obj_t *cont;
    lv_obj_t *label;
  } ui;
} text_notification_view_t;

text_notification_view_t *text_notification_view_create(lv_obj_t *root);
void text_notification_view_delete(text_notification_view_t *self);

#endif