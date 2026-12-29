#ifndef __OTA_UPGRADE_VIEW_H__
#define __OTA_UPGRADE_VIEW_H__

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl/lvgl.h"
#endif
#include "../../utils/page_manager/inc/page_manager.h"

typedef struct {
  struct {
    lv_obj_t *cont;
    lv_obj_t *label_msg;
    lv_obj_t *progress_bar;
    lv_obj_t *progress_label;
  } ui;
} ota_upgrade_view_t;

ota_upgrade_view_t *ota_upgrade_view_create(lv_obj_t *root);
void ota_upgrade_view_delete(ota_upgrade_view_t *self);

#endif