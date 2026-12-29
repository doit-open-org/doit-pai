#include "activation_view.h"

#include "../../page/page.h"
#include "../../resource/resource_pool.h"
#include "../../utils/anim_helper/anim_helper.h"

#include "../style_utils.h"
#include "activation.h"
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

static void activation_check_timer_cb(lv_timer_t *timer) {
  activation_view_t *activation_view =
      (activation_view_t *)lv_timer_get_user_data(timer);
  if (system_get_ai_chat_state() == AI_CHAT_STATE_IDLE ||
      system_get_ai_chat_state() == AI_CHAT_STATE_LISTENING ||
      system_get_ai_chat_state() == AI_CHAT_STATE_SPEAKING) {
    page_back();
  }
}

activation_view_t *activation_view_create(lv_obj_t *root) {
  style_utils_set_root_style(root);
  activation_view_t *activation_view =
      (activation_view_t *)calloc(1, sizeof(activation_view_t));

  lv_obj_t *cont = lv_obj_create(root);
  style_utils_set_main_cont_style(cont);
  activation_view->ui.cont = cont;

  lv_obj_t *label = lv_label_create(cont);
  lv_obj_set_width(label, LV_PCT(90));
  lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
  lv_obj_center(label);
  lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_text_fmt(label,
                        "设备未激活！\n请登录控制面板添加设备，"
                        "\n输入以下激活码：\n\n%s",
                        system_activation_get_message());

  lv_timer_t *check_timer =
      lv_timer_create(activation_check_timer_cb, 5000, activation_view);
  activation_view->check_timer = check_timer;

  return activation_view;
}

void activation_view_delete(activation_view_t *self) {
  lv_timer_delete(self->check_timer);
  free(self);
}
