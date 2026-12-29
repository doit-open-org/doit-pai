#include "test_mode_view.h"

#include "../../page/ai_chat_floating/ai_chat_floating.h"
#include "../../page/page.h"
#include "../../resource/font/font_awesome_symbols.h"
#include "../../resource/resource_pool.h"
#include "../../utils/anim_helper/anim_helper.h"

#include "../style_utils.h"
#include "test_mode.h"
#include <src/core/lv_obj.h>
#include <src/core/lv_obj_pos.h>
#include <src/core/lv_obj_style_gen.h>
#include <src/display/lv_display.h>
#include <src/misc/lv_anim_timeline.h>
#include <src/misc/lv_area.h>
#include <src/misc/lv_color.h>
#include <src/misc/lv_timer.h>
#include <src/misc/lv_types.h>
#include <src/widgets/image/lv_image.h>
#include <src/widgets/label/lv_label.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void update_timer_cb(lv_timer_t *timer) {
  test_mode_view_t *test_mode_view = lv_timer_get_user_data(timer);
  lv_obj_t *image = test_mode_view->ui.image;
  lv_image_dsc_t *image_dsc = NULL;
  if (system_is_camera_open()) {
    image_dsc = system_get_camera_frame();
    if (ai_chat_floating_is_open() == false && image_dsc != NULL) {
      lv_image_set_src(image, image_dsc);
    }
  }
  lv_obj_invalidate(image);
  if (system_is_4g_supported() && system_get_4g_onoff() &&
      test_mode_view->ui.label_4g_signal != NULL) {
    if (system_get_4g_onoff()) {
      int level = system_get_4g_signal_level();
      char *signal = "";
      switch (level) {
      case 0:
        signal = FONT_AWESOME_SIGNAL_WEAK;
        break;
      case 1:
        signal = FONT_AWESOME_SIGNAL_FAIR;
        break;
      case 2:
        signal = FONT_AWESOME_SIGNAL_GOOD;
        break;
      case 3:
        signal = FONT_AWESOME_SIGNAL_STRONG;
        break;
      case 4:
        signal = FONT_AWESOME_SIGNAL;
        break;
      default:
        signal = FONT_AWESOME_SIGNAL_OFF;
        break;
      }
      lv_label_set_text(test_mode_view->ui.label_4g_signal, signal);
    } else {
      lv_label_set_text(test_mode_view->ui.label_4g_signal,
                        FONT_AWESOME_SIGNAL_OFF);
    }
  }
}

test_mode_view_t *test_mode_view_create(lv_obj_t *root) {
  style_utils_set_root_style(root);
  test_mode_view_t *test_mode_view =
      (test_mode_view_t *)calloc(1, sizeof(test_mode_view_t));

  lv_obj_t *cont = lv_obj_create(root);
  style_utils_set_main_cont_style(cont);
  lv_obj_set_style_bg_color(cont, lv_color_black(), 0);
  test_mode_view->ui.cont = cont;

  // lv_obj_t *image = lv_canvas_create(cont);
  // lv_obj_set_size(image, LV_HOR_RES, LV_VER_RES);
  // test_mode_view->ui.image = image;
  lv_obj_t *image = lv_image_create(cont);
  lv_obj_set_style_bg_color(image, lv_color_black(), 0);
  lv_obj_set_size(image, LV_HOR_RES, LV_VER_RES);
  test_mode_view->ui.image = image;

  if (system_is_4g_supported() && system_get_4g_onoff()) {
    lv_obj_t *label_4g_signal = lv_label_create(cont);
    lv_obj_set_style_text_font(label_4g_signal, system_get_icon_font(), 0);
    lv_obj_align(label_4g_signal, LV_ALIGN_TOP_MID, 0, 20);
    lv_label_set_text(label_4g_signal, FONT_AWESOME_SIGNAL_OFF);
    test_mode_view->ui.label_4g_signal = label_4g_signal;
  } else {
    test_mode_view->ui.label_4g_signal = NULL;
  }

  lv_obj_null_on_delete(&image);

  lv_timer_t *update_timer =
      lv_timer_create(update_timer_cb, 33, test_mode_view);
  test_mode_view->update_timer = update_timer;

  return test_mode_view;
}

void test_mode_view_delete(test_mode_view_t *self) {
  if (self->update_timer != NULL) {
    lv_timer_delete(self->update_timer);
  }
  free(self);
}
