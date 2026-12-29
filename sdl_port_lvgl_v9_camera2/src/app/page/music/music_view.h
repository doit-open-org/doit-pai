#ifndef __MUSIC_VIEW_H__
#define __MUSIC_VIEW_H__

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl/lvgl.h"
#endif
#include "../../utils/page_manager/inc/page_manager.h"

#define MUSIC_LIST_ITEMS_PER_PAGE 4

typedef enum {
  MUSIC_FOCUS_PREV,
  MUSIC_FOCUS_PLAY,
  MUSIC_FOCUS_NEXT,
  MUSIC_FOCUS_MODE,
  MUSIC_FOCUS_COUNT
} music_focus_t;

typedef enum {
  MUSIC_VIEW_MODE_PLAYER,
  MUSIC_VIEW_MODE_MENU,
  MUSIC_VIEW_MODE_LIST
} music_view_mode_t;

typedef enum {
  MENU_ITEM_BACK,
  MENU_ITEM_LIST,
  MENU_ITEM_EXIT,
  MENU_ITEM_COUNT
} menu_item_t;

typedef struct {
  lv_obj_t *cont;
  lv_obj_t *img_cover;
  lv_obj_t *img_cover_icon;
  lv_obj_t *label_title;
  lv_obj_t *slider_progress;
  lv_obj_t *btn_play;
  lv_obj_t *btn_prev;
  lv_obj_t *btn_next;
  lv_obj_t *label_play;
  lv_obj_t *label_prev;
  lv_obj_t *label_next;
  lv_obj_t *label_time_cur;
  lv_obj_t *label_time_total;
  lv_obj_t *btn_mode;
  lv_obj_t *label_mode;
  lv_obj_t *menu_panel;
  lv_obj_t *menu_items[MENU_ITEM_COUNT];
  lv_obj_t *menu_labels[MENU_ITEM_COUNT];
  lv_obj_t *list_panel;
  lv_obj_t *list_items[MUSIC_LIST_ITEMS_PER_PAGE];
  lv_obj_t *list_labels[MUSIC_LIST_ITEMS_PER_PAGE];
  lv_obj_t *list_numbers[MUSIC_LIST_ITEMS_PER_PAGE];
  // lv_obj_t *btn_exit_list;
  lv_obj_t *label_page_info;
  lv_obj_t *label_page_info_panel;
} music_ui_t;

typedef struct {
  music_ui_t ui;
  lv_timer_t *update_timer;
  lv_timer_t *volume_timer;
  lv_timer_t *page_info_timer;
  lv_timer_t *list_nav_timer;
  int volume_direction;
  int list_nav_direction;
  music_view_mode_t view_mode;
  music_focus_t focus;
  menu_item_t selected_menu_item;
  int selected_list_item;
  int current_page;
  int total_pages;
} music_view_t;

music_view_t *music_view_create(lv_obj_t *root);
void music_view_delete(music_view_t *self);
void music_view_refresh_theme(music_view_t *view);

void music_view_update_player(music_view_t *view);
void music_view_update_focus(music_view_t *view);

void music_view_open_menu(music_view_t *view);
void music_view_close_menu(music_view_t *view);
void music_view_menu_up(music_view_t *view);
void music_view_menu_down(music_view_t *view);
void music_view_menu_select(music_view_t *view);
void music_view_start_volume_adjust(music_view_t *view, int direction);
void music_view_stop_volume_adjust(music_view_t *view);

void music_view_open_list(music_view_t *view);
void music_view_close_list(music_view_t *view);
void music_view_update_list(music_view_t *view);
void music_view_list_up(music_view_t *view);
void music_view_list_down(music_view_t *view);
void music_view_list_select(music_view_t *view);
void music_view_start_list_nav(music_view_t *view, int direction);
void music_view_stop_list_nav(music_view_t *view);

#endif