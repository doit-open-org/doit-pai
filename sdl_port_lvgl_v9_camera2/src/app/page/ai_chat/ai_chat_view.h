#ifndef __AI_CHAT_VIEW_H__
#define __AI_CHAT_VIEW_H__

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl/lvgl.h"
#endif
#include "../../utils/page_manager/inc/page_manager.h"

typedef struct {
  struct {
    lv_obj_t *cont;
    lv_obj_t *cont_center;
    // lv_obj_t *label_emoji;
    lv_obj_t *face;
    lv_obj_t *preview_image;
    lv_obj_t *icon_label;
    lv_obj_t *label;
  } ui;
  lv_timer_t* update_timer;
} ai_chat_view_t;

ai_chat_view_t *ai_chat_view_create(lv_obj_t *root);
void ai_chat_view_delete(ai_chat_view_t *self);

#endif