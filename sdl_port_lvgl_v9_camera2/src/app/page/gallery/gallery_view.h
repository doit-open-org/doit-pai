#ifndef __GALLERY_VIEW_H__
#define __GALLERY_VIEW_H__

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl/lvgl.h"
#endif
#include "../../utils/page_manager/inc/page_manager.h"

typedef struct {
  struct {
    lv_obj_t *cont;
    lv_obj_t *image_cont;
    lv_obj_t *top_cont;
    lv_obj_t *image;
    lv_obj_t *index_label;
    lv_obj_t *pre_btn;
    lv_obj_t *next_btn;
    lv_obj_t *no_picture_label;
    lv_obj_t *menu_layer;
    lv_obj_t *menu_panel;
    lv_obj_t *menu_delete_btn;
    lv_obj_t *menu_back_btn;
    lv_obj_t *menu_exit_btn;
  } ui;
  lv_timer_t *index_label_timer;
  bool menu_visible;
  int menu_index;
} gallery_view_t;

gallery_view_t *gallery_view_create(lv_obj_t *root);
void gallery_view_delete(gallery_view_t *self);
void gallery_view_show_index_label_with_timer(gallery_view_t *self);
void gallery_view_show_menu(gallery_view_t *self);
void gallery_view_hide_menu(gallery_view_t *self);
void gallery_view_menu_next(gallery_view_t *self, int dir);
int gallery_view_menu_confirm(gallery_view_t *self);

#endif