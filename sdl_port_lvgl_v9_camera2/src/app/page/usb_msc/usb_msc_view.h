#ifndef __usb_msc_VIEW_H__
#define __usb_msc_VIEW_H__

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
} usb_msc_view_t;

usb_msc_view_t *usb_msc_view_create(lv_obj_t *root);
void usb_msc_view_delete(usb_msc_view_t *self);

#endif