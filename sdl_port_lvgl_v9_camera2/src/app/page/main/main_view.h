#ifndef __MAIN_VIEW_H__
#define __MAIN_VIEW_H__

#include <stddef.h>
#include <stdint.h>
#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl/lvgl.h"
#endif
#include "main_config.h"

typedef struct {
  struct {
    lv_obj_t *cont;
    lv_obj_t *cont_1;
    lv_obj_t *cont_2;
    lv_obj_t *cont_3;
    lv_obj_t *cont_1_sub;
    lv_obj_t *cont_2_sub;
    lv_obj_t *cont_3_sub;
    lv_obj_t *cont_1_image;
    lv_obj_t *cont_2_image;
    lv_obj_t *cont_3_image;
    lv_obj_t *cont_1_label;
    lv_obj_t *cont_2_label;
    lv_obj_t *cont_3_label;
  } ui;
  lv_anim_timeline_t *anim_timeline;
  // lv_timer_t *update_timer;
  int32_t last_anim_value;
  int32_t current_select_index;
  const lv_image_dsc_t *imgs[ITEM_SIZE];
  const char *texts[ITEM_SIZE];
} main_view_t;

main_view_t *main_view_create(lv_obj_t *root);
void main_view_delete(main_view_t *self);

#endif