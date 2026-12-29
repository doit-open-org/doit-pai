#include "camera_chat_view.h"

#include "../../app_i18n.h"
#include "../../page/page.h"
#include "../../page/toast/toast.h"
#include "../../resource/resource_pool.h"
#include "../../system.h"
#include "../../utils/anim_helper/anim_helper.h"

#include "../style_utils.h"
#include "camera_chat.h"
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

static void state_check_timer_cb(lv_timer_t *timer) {
  camera_chat_view_t *camera_chat_view =
      (camera_chat_view_t *)lv_timer_get_user_data(timer);
  if (system_get_ai_chat_state() == AI_CHAT_STATE_IDLE) {
    if (camera_chat_view
            ->is_first_check) { // 第一次检测时为idle时会等待直到不为idle
      return;
    }
    // 如果为idle且不是第一次检测，就返回上一页
    page_back();
    toast_open(2000, app_i18n_text(APP_I18N_CAMERA_CHAT_ENDED));
  }
  if (system_get_ai_chat_state() == AI_CHAT_STATE_SPEAKING ||
      system_get_ai_chat_state() == AI_CHAT_STATE_LISTENING) {
    camera_chat_view->is_first_check = false; // 设为不是第一次检测
  }
}

static void camera_update_timer_cb(lv_timer_t *timer) {
  lv_obj_t *image = lv_timer_get_user_data(timer);
  lv_image_dsc_t *image_dsc = NULL;
  if (system_is_camera_open()) {
    image_dsc = system_get_camera_frame();
    if (image_dsc != NULL) {
      lv_image_set_src(image, image_dsc);
    }
  }
  lv_obj_invalidate(image);
}

camera_chat_view_t *camera_chat_view_create(lv_obj_t *root) {
  style_utils_set_root_style(root);
  camera_chat_view_t *camera_chat_view =
      (camera_chat_view_t *)calloc(1, sizeof(camera_chat_view_t));

  lv_obj_t *cont = lv_obj_create(root);
  style_utils_set_main_cont_style(cont);
  camera_chat_view->ui.cont = cont;

  // lv_obj_t *image = lv_canvas_create(cont);
  // lv_obj_set_size(image, LV_HOR_RES, LV_VER_RES);
  // camera_chat_view->ui.image = image;
  lv_obj_t *image = lv_image_create(cont);
  lv_obj_set_size(image, LV_HOR_RES, LV_VER_RES);
  camera_chat_view->ui.image = image;

  lv_obj_null_on_delete(&image);

  lv_obj_t *label = lv_label_create(cont);
  lv_label_set_text(label, "");
  // lv_obj_set_style_text_color(label, lv_color_black(), 0);
  // lv_obj_set_style_shadow_width(label, 10, 0);
  // lv_obj_set_style_shadow_color(label, lv_color_black(), 0);
  // lv_obj_set_style_shadow_opa(label, LV_OPA_80, 0);
  // lv_obj_set_style_shadow_offset_x(label, 2, 0);
  // lv_obj_set_style_shadow_offset_y(label, 2, 0);
  lv_obj_set_width(label,
                   LV_HOR_RES * 0.8); // 限制宽度为屏幕宽度的 80%
  lv_obj_set_style_max_height(
      label, lv_obj_get_style_text_font(label, 0)->line_height * 3, 0);
  lv_label_set_long_mode(label,
                          LV_LABEL_LONG_MODE_WRAP); // 设置为自动换行模式
  lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER,
                               0); // 设置文本居中对齐
  lv_obj_align(label, LV_ALIGN_BOTTOM_MID, 0, -20);
  camera_chat_view->ui.label = label;

  camera_chat_view->is_first_check =
      true; // 设为第一次检测（第一次检测时为idle时会等待直到不为idle）

  lv_timer_t *state_check_timer =
      lv_timer_create(state_check_timer_cb, 200, (void *)camera_chat_view);
  camera_chat_view->state_check_timer = state_check_timer;

  lv_timer_t *camera_update_timer =
      lv_timer_create(camera_update_timer_cb, 33, (void *)image);
  camera_chat_view->camera_update_timer = camera_update_timer;

  return camera_chat_view;
}

void camera_chat_view_delete(camera_chat_view_t *self) {
  lv_timer_delete(self->state_check_timer);
  lv_timer_delete(self->camera_update_timer);
  free(self);
}
