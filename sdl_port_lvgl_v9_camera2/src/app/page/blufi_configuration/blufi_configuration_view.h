#ifndef __blufi_configuration_VIEW_H__
#define __blufi_configuration_VIEW_H__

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
} blufi_configuration_view_t;

blufi_configuration_view_t *blufi_configuration_view_create(lv_obj_t *root);
void blufi_configuration_view_delete(blufi_configuration_view_t *self);

#endif