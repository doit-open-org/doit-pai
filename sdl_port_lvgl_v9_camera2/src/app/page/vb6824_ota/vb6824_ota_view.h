#ifndef __VB6824_OTA_VIEW_H__
#define __VB6824_OTA_VIEW_H__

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
} vb6824_ota_view_t;

vb6824_ota_view_t *vb6824_ota_view_create(lv_obj_t *root);
void vb6824_ota_view_delete(vb6824_ota_view_t *self);

#endif