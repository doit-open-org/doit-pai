#ifndef __STARTUP_VIEW_H__
#define __STARTUP_VIEW_H__

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl/lvgl.h"
#endif

typedef struct {
  struct {
    lv_obj_t *cont;
    lv_obj_t *logo;

    lv_anim_timeline_t *anim_timeline;
  } ui;
} startup_view_t;

startup_view_t *startup_view_create(lv_obj_t *root);
void startup_view_delete(void);
void startup_view_appear_anim_start(bool reverse);

#endif