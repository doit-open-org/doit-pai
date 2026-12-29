#ifndef __STATUSBAR_H__
#define __STATUSBAR_H__

#include "stdbool.h"
#include "stdint.h"

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl/lvgl.h"
#endif

#define STATUS_BAR_HEIGHT 35

typedef enum {
  STATUS_BAR_MODE_NONE,
  STATUS_BAR_MODE_ERROR,
  STATUS_BAR_MODE_BASIC,
  STATUS_BAR_MODE_HEATING,
  STATUS_BAR_MODE_COOKING,
  STATUS_BAR_MODE_ADJUST,
  STATUS_BAR_MODE_HOLDING,
  STATUS_BAR_MODE_SCHEDULE,
  STATUS_BAR_MODE_MENU,
  STATUS_BAR_MODE_TIME,
  STATUS_BAR_MODE_UNIT,
  STATUS_BAR_MODE_HOLD_SETTING,
  STATUS_BAR_MODE_CALIBRATE,
  STATUS_BAR_MODE_PRESETS,
  STATUS_BAR_MODE_FAVORITE,
  STATUS_BAR_MODE_B_HOME,
  STATUS_BAR_MODE_B_AJUST_HEATING,
  STATUS_BAR_MODE_B_AJUST_COOKING,
} statusbar_mode_t;

lv_obj_t *statusbar_create(lv_obj_t *par);

void statusbar_set_style(uint8_t style);
void statusbar_appear(bool en);
bool statusbar_is_show();

void statusbar_appear_from_floating(bool en);

void statusbar_set_mode(statusbar_mode_t mode);
void statusbar_set_left_text(const char *text);
void statusbar_set_left_text_fmt(const char *text, ...);

const char *statusbar_get_left_text();

void statusbar_refresh_theme(const char* current_page_name); // 刷新主题

#endif