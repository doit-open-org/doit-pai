#include "camera_view.h"

#include "../../app_i18n.h"
#include "../../page/ai_chat_floating/ai_chat_floating.h"
#include "../../page/page.h"
#include "../../resource/resource_pool.h"
#include "../../utils/anim_helper/anim_helper.h"

#include "../style_utils.h"
#include "camera.h"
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

#define CAMERA_BG_UPDATE_INTERVAL_FLOATING_MS 120

static void update_timer_cb(lv_timer_t *timer) {
  lv_obj_t *image = lv_timer_get_user_data(timer);
  if (image == NULL) {
    return;
  }

  if (!system_is_camera_open()) {
    return;
  }

  if (ai_chat_floating_is_open()) {
    static uint32_t last_floating_update_tick = 0;
    if (last_floating_update_tick != 0 &&
        lv_tick_elaps(last_floating_update_tick) <
            CAMERA_BG_UPDATE_INTERVAL_FLOATING_MS) {
      return;
    }
    last_floating_update_tick = lv_tick_get();
  }

  lv_image_dsc_t *image_dsc = system_get_camera_frame();
  if (image_dsc != NULL) {
    lv_image_set_src(image, image_dsc);
    lv_obj_invalidate(image);
  }
}

camera_view_t *camera_view_create(lv_obj_t *root) {
  style_utils_set_root_style(root);
  camera_view_t *camera_view =
      (camera_view_t *)calloc(1, sizeof(camera_view_t));

  lv_obj_t *cont = lv_obj_create(root);
  style_utils_set_main_cont_style(cont);
  lv_obj_set_style_bg_color(cont, lv_color_black(), 0);
  camera_view->ui.cont = cont;

  // lv_obj_t *image = lv_canvas_create(cont);
  // lv_obj_set_size(image, LV_HOR_RES, LV_VER_RES);
  // camera_view->ui.image = image;
  lv_obj_t *image = lv_image_create(cont);
  lv_image_set_inner_align(image, LV_IMAGE_ALIGN_CENTER);
  lv_obj_set_style_bg_color(image, lv_color_black(), 0);
  lv_obj_set_size(image, LV_HOR_RES, LV_VER_RES);
  camera_view->ui.image = image;

  lv_obj_null_on_delete(&image);

  lv_obj_t *sleep_label = lv_label_create(cont);
  lv_label_set_text(sleep_label, app_i18n_text(APP_I18N_CAMERA_SLEEPING));
  // lv_obj_set_size(sleep_label, LV_HOR_RES, LV_VER_RES);
  lv_obj_set_style_text_color(sleep_label, lv_color_white(), 0);
  // lv_obj_set_style_bg_color(sleep_label, lv_color_black(), 0);
  lv_obj_center(sleep_label);
  lv_obj_set_style_text_align(sleep_label, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_add_flag(sleep_label, LV_OBJ_FLAG_HIDDEN);
  camera_view->ui.sleep_label = sleep_label;

  lv_timer_t *update_timer = lv_timer_create(update_timer_cb, 33, image);
  camera_view->update_timer = update_timer;

  return camera_view;
}

void camera_view_delete(camera_view_t *self) {
  if (self->update_timer != NULL) {
    lv_timer_delete(self->update_timer);
  }
  free(self);
}

void camera_view_show_sleep(camera_view_t *self) {
  if (self == NULL || ai_chat_floating_is_open()) {
    return;
  }
  if (self->ui.cont != NULL) {
    lv_obj_set_style_bg_opa(self->ui.cont, LV_OPA_MAX, 0);
  }
  if (self->ui.image != NULL) {
    lv_obj_add_flag(self->ui.image, LV_OBJ_FLAG_HIDDEN);
  }
  if (self->ui.sleep_label != NULL) {
    lv_obj_remove_flag(self->ui.sleep_label, LV_OBJ_FLAG_HIDDEN);
  }
}

void camera_view_hide_sleep(camera_view_t *self) {
  if (self == NULL) {
    return;
  }
  if (self->ui.cont != NULL) {
    lv_obj_set_style_bg_opa(self->ui.cont, LV_OPA_0, 0);
  }
  if (self->ui.image != NULL) {
    lv_obj_remove_flag(self->ui.image, LV_OBJ_FLAG_HIDDEN);
  }
  if (self->ui.sleep_label != NULL) {
    lv_obj_add_flag(self->ui.sleep_label, LV_OBJ_FLAG_HIDDEN);
  }
}
