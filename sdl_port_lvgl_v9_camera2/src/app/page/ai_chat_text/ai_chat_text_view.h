#ifndef __AI_CHAT_TEXT_VIEW_H__
#define __AI_CHAT_TEXT_VIEW_H__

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
    lv_obj_t *label_emoji;
    lv_obj_t *image_emoji;
    lv_obj_t *gif_emoji;
    lv_obj_t *preview_image;
    lv_obj_t *background_image;
    lv_obj_t *background_gif;
    lv_obj_t *label;
    lv_obj_t *floating_label;
    lv_obj_t *label_scroll;
    lv_obj_t *floating_label_scroll;
  } ui;
} ai_chat_text_view_t;

ai_chat_text_view_t *ai_chat_text_view_create(lv_obj_t *root);
void ai_chat_text_view_delete(ai_chat_text_view_t *self);

#endif
