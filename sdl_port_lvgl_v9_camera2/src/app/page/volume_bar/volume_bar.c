#include "../../resource/resource_pool.h"
#include "../../system.h"
#include "../statusbar/statusbar.h"
#include <src/misc/lv_anim_timeline.h>
#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl/lvgl.h"
#endif
#include "../../utils/page_manager/inc/page_config.h"
#include <src/core/lv_obj.h>
#include <src/core/lv_obj_event.h>
#include <src/core/lv_obj_style_gen.h>
#include <src/core/lv_obj_tree.h>
#include <src/display/lv_display.h>
#include <src/misc/lv_anim.h>
#include <src/misc/lv_color.h>
#include <src/misc/lv_event.h>
#include <src/misc/lv_palette.h>
#include <src/misc/lv_text.h>
#include <src/misc/lv_timer.h>
#include <src/widgets/slider/lv_slider.h>
#include <stdio.h>

static lv_obj_t *cont;
static lv_obj_t *slider_volume;
// static lv_obj_t *label_value;
static lv_timer_t *auto_close_timer;
static lv_anim_timeline_t *timeline = NULL;

static void volume_slider_event_cb(lv_event_t *e) {
  int value = lv_slider_get_value(slider_volume);
  char buf[8];
  snprintf(buf, sizeof(buf), "%d", value);
  // lv_label_set_text(label_value, buf);
  PM_LOG_INFO("audio sync:%d", value);
  // 可在此处同步系统音量
  system_set_volume(value);
}

static void close_timer_cb(lv_timer_t *tm) {
  lv_obj_delete(cont);
  cont = NULL;
  slider_volume = NULL;
  auto_close_timer = NULL;
  // label_value = NULL;
  lv_timer_delete(tm);
}

void volume_bar_create(lv_obj_t *parent) {
  // 右侧整体容器
  cont = lv_obj_create(parent);
  if (statusbar_is_show()) {
    lv_obj_align(cont, LV_ALIGN_RIGHT_MID, -16, STATUS_BAR_HEIGHT / 2 - 6);
  } else {
    lv_obj_align(cont, LV_ALIGN_RIGHT_MID, -16, STATUS_BAR_HEIGHT / 2 - 16);
  }
  lv_obj_set_size(cont, 44, 140);

  lv_obj_set_style_border_width(cont, 0, 0);
  lv_obj_set_style_pad_all(cont, 4, 0);
  lv_obj_set_style_radius(cont, 20, 0);
  lv_obj_set_style_shadow_width(cont, 8, 0);
  lv_obj_set_style_shadow_color(cont, lv_color_black(), 0);
  lv_obj_set_style_shadow_opa(cont, LV_OPA_70, 0);
  lv_obj_remove_flag(cont, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_opa(cont, LV_OPA_70, 0);

  timeline = lv_anim_timeline_create();
  lv_anim_t cont_anim_x;
  lv_anim_init(&cont_anim_x);
  lv_anim_set_var(&cont_anim_x, cont);
  lv_anim_set_values(&cont_anim_x, 44, lv_obj_get_x(cont) - 16);
  lv_anim_set_duration(&cont_anim_x, 200);
  lv_anim_set_path_cb(&cont_anim_x, lv_anim_path_bounce);
  lv_anim_set_exec_cb(&cont_anim_x, (lv_anim_exec_xcb_t)lv_obj_set_x);
  lv_anim_timeline_add(timeline, 0, &cont_anim_x);

  lv_anim_t cont_anim_height;
  lv_anim_init(&cont_anim_height);
  lv_anim_set_var(&cont_anim_height, cont);
  lv_anim_set_values(&cont_anim_height, 10, 140);
  lv_anim_set_duration(&cont_anim_height, 200);
  lv_anim_set_path_cb(&cont_anim_height, lv_anim_path_bounce);
  lv_anim_set_exec_cb(&cont_anim_height, (lv_anim_exec_xcb_t)lv_obj_set_height);
  lv_anim_timeline_add(timeline, 0, &cont_anim_height);

  lv_anim_t cont_anim_width;
  lv_anim_init(&cont_anim_width);
  lv_anim_set_var(&cont_anim_width, cont);
  lv_anim_set_values(&cont_anim_width, 2, 44);
  lv_anim_set_duration(&cont_anim_width, 200);
  lv_anim_set_path_cb(&cont_anim_width, lv_anim_path_bounce);
  lv_anim_set_exec_cb(&cont_anim_width, (lv_anim_exec_xcb_t)lv_obj_set_width);
  lv_anim_timeline_add(timeline, 0, &cont_anim_width);

  // // 音量图标
  // lv_obj_t *icon = lv_label_create(cont);
  // lv_obj_set_style_text_font(icon, system_get_icon_font(), 0);
  // lv_label_set_text(icon, LV_SYMBOL_AUDIO);
  // lv_obj_align(icon, LV_ALIGN_TOP_MID, 0, 6);

  // 竖向音量条
  slider_volume = lv_slider_create(cont);
  lv_obj_set_size(slider_volume, 36, 132);
  lv_obj_align(slider_volume, LV_ALIGN_TOP_MID, 0, 0);
  lv_slider_set_range(slider_volume, 0, 100);
  lv_slider_set_value(slider_volume, system_get_volume(), LV_ANIM_OFF);
  lv_obj_set_style_opa(slider_volume, LV_OPA_100, 0);

  lv_obj_t *icon = lv_label_create(cont);
  lv_label_set_text(icon, LV_SYMBOL_AUDIO);
  lv_obj_set_style_text_font(icon, system_get_icon_font(), 0);
  lv_obj_set_style_text_color(icon, lv_color_white(), 0);
  lv_obj_align_to(icon, slider_volume, LV_ALIGN_BOTTOM_MID, -1, -14);

  // 优化样式
  lv_obj_set_style_bg_color(slider_volume,
                            lv_palette_lighten(LV_PALETTE_GREY, 1), 0);
  lv_obj_set_style_radius(slider_volume, 17, 0);
  // lv_obj_set_style_bg_grad_color(
  //     slider_volume, lv_palette_main(LV_PALETTE_BLUE), LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(slider_volume, lv_palette_main(LV_PALETTE_BLUE),
                            LV_PART_INDICATOR);
  // lv_obj_set_style_bg_grad_dir(slider_volume, LV_GRAD_DIR_VER,
  //                              LV_PART_INDICATOR);
  lv_obj_set_style_radius(slider_volume, 1, LV_PART_INDICATOR);
  lv_obj_set_style_width(slider_volume, 36, LV_PART_INDICATOR);
  lv_obj_set_style_height(slider_volume, 132, LV_PART_INDICATOR);

  // 隐藏knob
  lv_obj_set_style_bg_opa(slider_volume, LV_OPA_TRANSP, LV_PART_KNOB);
  lv_obj_set_style_outline_width(slider_volume, 0, LV_PART_KNOB);
  lv_obj_set_style_width(slider_volume, 0, LV_PART_KNOB);
  lv_obj_set_style_height(slider_volume, 0, LV_PART_KNOB);

  // // 音量数值放在进度条下方
  // label_value = lv_label_create(cont);
  // lv_label_set_text_fmt(label_value, "%d", system_get_volume());
  // lv_obj_set_style_text_align(label_value, LV_TEXT_ALIGN_CENTER, 0);
  // lv_obj_align(label_value, LV_ALIGN_BOTTOM_MID, 0, 0);

  lv_obj_add_event_cb(slider_volume, volume_slider_event_cb,
                      LV_EVENT_VALUE_CHANGED, NULL);
}

static void volume_bar_ensure_open() {
  if (cont == NULL) {
    volume_bar_create(lv_layer_sys());
    lv_anim_timeline_start(timeline);
    auto_close_timer = lv_timer_create(close_timer_cb, 2000, NULL);
    lv_timer_set_repeat_count(auto_close_timer, 1);
  }
  lv_timer_reset(auto_close_timer);
}

void volume_bar_volume_up() {
  volume_bar_ensure_open();
  int volume = system_get_volume() + 6;
  volume = volume > 100 ? 100 : volume;
  lv_slider_set_value(slider_volume, volume, LV_ANIM_ON);
  lv_obj_send_event(slider_volume, LV_EVENT_VALUE_CHANGED, NULL);
}

void volume_bar_volume_down() {
  volume_bar_ensure_open();
  int volume = system_get_volume() - 6;
  volume = volume < 0 ? 0 : volume;
  lv_slider_set_value(slider_volume, volume, LV_ANIM_ON);
  lv_obj_send_event(slider_volume, LV_EVENT_VALUE_CHANGED, NULL);
}

void volume_bar_show() { volume_bar_ensure_open(); }