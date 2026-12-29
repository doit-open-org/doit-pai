#include "toast.h"
#include "../../utils/page_manager/inc/page_config.h"
#include "../../system.h"
#include "lvgl.h"
#include <src/core/lv_obj.h>
#include <src/core/lv_obj_pos.h>
#include <src/core/lv_obj_style_gen.h>
#include <src/display/lv_display.h>
#include <src/draw/lv_draw_rect.h>
#include <src/misc/lv_area.h>
#include <src/misc/lv_color.h>
#include <src/misc/lv_text.h>
#include <src/misc/lv_text_private.h>
#include <src/misc/lv_timer.h>
#include <src/widgets/label/lv_label.h>
#include <stdint.h>
typedef struct toast_view_t {
  lv_obj_t *toast;
  lv_obj_t *toast_label;
  lv_timer_t *toast_timer;
} toast_view_t;

static toast_view_t view;

static void toast_timer_cb(lv_timer_t *timer) {
  lv_obj_del(view.toast);
  view.toast = NULL;
  lv_timer_delete(timer);
  view.toast_timer = NULL;
}

void toast_open(int32_t duration_ms, const char *text, ...) {
  va_list args;
  va_start(args, text);
  const char *text_fmt = lv_text_set_text_vfmt(text, args);
  va_end(args);
  PM_LOG_INFO("toast open: %s", text_fmt);
  if (view.toast == NULL) {
    lv_obj_t *toast = lv_obj_create(lv_layer_sys());
    lv_obj_align(toast, LV_ALIGN_BOTTOM_MID, 0, -30);
    lv_obj_set_style_pad_all(toast, 0, 0);
    lv_obj_set_style_border_width(toast, 0, 0);
    lv_obj_set_style_shadow_width(toast, 8, 0);
    lv_obj_set_style_shadow_opa(toast, LV_OPA_50, 0);
    lv_obj_set_style_shadow_offset_y(toast, 2, 0);
    lv_obj_set_style_radius(toast, 12, 0);
    lv_obj_set_style_bg_opa(toast, LV_OPA_90, 0);
    view.toast = toast;

    lv_obj_t *toast_label = lv_label_create(toast);
    lv_label_set_text(toast_label, "");
    lv_obj_set_style_text_font(toast_label, system_get_text_font(), 0);
    lv_obj_set_style_text_align(toast_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(toast_label, LV_LABEL_LONG_WRAP);
    lv_obj_center(toast_label);
    view.toast_label = toast_label;
  }
  lv_label_set_text(view.toast_label, text_fmt);
  lv_obj_set_style_text_font(view.toast_label, system_get_text_font(), 0);
  lv_obj_set_style_text_font(view.toast, system_get_text_font(), 0);
  lv_point_t size = {};
  const lv_font_t *font = lv_obj_get_style_text_font(view.toast, LV_PART_MAIN);
  int32_t letter_space =
      lv_obj_get_style_text_letter_space(view.toast, LV_PART_MAIN);
  int32_t line_space =
      lv_obj_get_style_text_line_space(view.toast, LV_PART_MAIN);
  lv_text_get_size(&size, text_fmt, font, letter_space, line_space,
                   LV_HOR_RES * 3 / 4, LV_TEXT_FLAG_NONE);
  lv_free((void *)text_fmt);
  lv_obj_set_width(view.toast_label, size.x);
  lv_obj_center(view.toast_label);
  lv_obj_set_size(view.toast, size.x + 12 + 16, size.y + 12);
  lv_obj_invalidate(view.toast);

  if (view.toast_timer != NULL) {
    lv_timer_delete(view.toast_timer);
    view.toast_timer = NULL;
  }
  view.toast_timer = lv_timer_create(toast_timer_cb, duration_ms, NULL);
  lv_timer_set_repeat_count(view.toast_timer, 1);
}
void toast_force_close() {
  PM_LOG_INFO("toast force close");
  if (view.toast_timer != NULL) {
    lv_timer_del(view.toast_timer);
    view.toast_timer = NULL;
  }
  if (view.toast != NULL) {
    lv_obj_del(view.toast);
    view.toast = NULL;
  }
}