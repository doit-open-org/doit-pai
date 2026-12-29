#ifndef __WIFI_CONFIGURATION_VIEW_H__
#define __WIFI_CONFIGURATION_VIEW_H__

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
} wifi_configuration_view_t;

wifi_configuration_view_t *wifi_configuration_view_create(lv_obj_t *root);
void wifi_configuration_view_delete(wifi_configuration_view_t *self);

#endif