#include "ai_chat_view.h"

#include "../../page/page.h"
#include "../../resource/resource_pool.h"
#include "../../utils/anim_helper/anim_helper.h"
#include "../ai_chat_floating/ai_chat_floating.h"

#include "../statusbar/statusbar.h"
#include "../style_utils.h"
#include "ai_chat.h"
#include "lv_vpg.h"
#include <src/core/lv_obj.h>
#include <src/core/lv_obj_pos.h>
#include <src/core/lv_obj_style_gen.h>
#include <src/display/lv_display.h>
#include <src/font/lv_symbol_def.h>
#include <src/layouts/flex/lv_flex.h>
#include <src/layouts/lv_layout.h>
#include <src/lv_api_map_v9_1.h>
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

#define CUSTOM_SYMBOL_VOLUME "\xef\x9a\xa8"     // 0xf6a8
#define CUSTOM_SYMBOL_MICROPHONE "\xef\x84\xb0" // 0xf130
#define CUSTOM_SYMBOL_MUSIC ""               // 0xf001

static void ai_chat_view_update(lv_timer_t *timer) {
  ai_chat_view_t *view = (ai_chat_view_t *)lv_timer_get_user_data(timer);
  if (system_music_is_playing()) {
    if (view->ui.icon_label) {
      lv_obj_set_flag(view->ui.icon_label, LV_OBJ_FLAG_HIDDEN,
                      false); // 取消隐藏
      lv_label_set_text(view->ui.icon_label, CUSTOM_SYMBOL_MUSIC);
    }
    return;
  }
  switch (system_get_ai_chat_state()) {
  case AI_CHAT_STATE_IDLE:
    if (view->ui.icon_label) {
      lv_obj_set_flag(view->ui.icon_label, LV_OBJ_FLAG_HIDDEN, true); // 隐藏
    }
    break;
  case AI_CHAT_STATE_LISTENING:
    if (view->ui.icon_label) {
      lv_obj_set_flag(view->ui.icon_label, LV_OBJ_FLAG_HIDDEN,
                      false); // 取消隐藏
      lv_label_set_text(view->ui.icon_label, CUSTOM_SYMBOL_MICROPHONE);
    }
    break;
  case AI_CHAT_STATE_SPEAKING:
    if (view->ui.icon_label) {
      lv_obj_set_flag(view->ui.icon_label, LV_OBJ_FLAG_HIDDEN,
                      false); // 取消隐藏
      lv_label_set_text(view->ui.icon_label, CUSTOM_SYMBOL_VOLUME);
    }
    break;
  case AI_CHAT_STATE_UNKONWN:
    if (view->ui.icon_label) {
      lv_obj_set_flag(view->ui.icon_label, LV_OBJ_FLAG_HIDDEN, true); // 隐藏
    }
    break;
  default:
    if (view->ui.icon_label) {
      lv_obj_set_flag(view->ui.icon_label, LV_OBJ_FLAG_HIDDEN, true); // 隐藏
    }
    break;
  }
}

ai_chat_view_t *ai_chat_view_create(lv_obj_t *root) {
  style_utils_set_root_style(root);
  ai_chat_view_t *ai_chat_view =
      (ai_chat_view_t *)calloc(1, sizeof(ai_chat_view_t));

  lv_obj_t *cont = lv_obj_create(root);
  style_utils_set_main_cont_style(cont);
  lv_obj_set_style_bg_opa(cont, LV_OPA_MAX, 0);
  lv_obj_set_style_bg_color(cont, lv_color_black(), 0);
  ai_chat_view->ui.cont = cont;

#ifdef ESP_PLATFORM
  lv_obj_t *vpg = lv_vpg_create(cont);
  lv_obj_center(vpg);
  lv_obj_set_style_bg_color(vpg, lv_color_black(), 0);
  // lv_vpg_set_src(vpg, resource_pool_get_image("vpg_neutral"));
  lv_vpg_set_src(vpg, resource_pool_get_image("vpg_lxh_neutral"));
  // lv_image_set_src(vpg,
  // "A:/home/lucinhu/Pictures/icon图标/55x55/qoi/qoi_ai_chat.qoi");
  ai_chat_view->ui.face = vpg;
#endif

  lv_obj_t *cont_center = lv_obj_create(cont);
  lv_obj_set_style_border_width(cont_center, 0, 0);
  lv_obj_set_size(cont_center, LV_HOR_RES, LV_VER_RES);
  lv_obj_set_style_pad_top(cont_center, STATUS_BAR_HEIGHT, 0);
  // lv_obj_set_style_layout(cont_center, LV_LAYOUT_FLEX, 0);
  lv_obj_set_scrollbar_mode(cont_center, LV_SCROLLBAR_MODE_OFF);
  lv_obj_set_style_radius(cont_center, 0, 0);
  lv_obj_set_width(cont_center, LV_HOR_RES);
  lv_obj_set_style_bg_opa(cont_center, LV_OPA_MIN, 0);
  // lv_obj_set_flex_grow(cont_center, 1);
  lv_obj_set_style_pad_all(cont_center, 5, 0);
  // lv_obj_set_flex_flow(cont_center,
  //                      LV_FLEX_FLOW_COLUMN); // 垂直布局（从上到下）
  // lv_obj_set_flex_align(cont_center, LV_FLEX_ALIGN_CENTER,
  // LV_FLEX_ALIGN_CENTER,
  //                       LV_FLEX_ALIGN_SPACE_EVENLY); //
  //                       子对象居中对齐，等距分布

  // lv_obj_t *label_emoji = lv_label_create(cont_center);
  // lv_obj_set_style_text_font(label_emoji, system_get_emoji_font_64(),
  //                            0);
  // lv_label_set_text(label_emoji, "😶");
  // ai_chat_view->ui.label_emoji = label_emoji;

  lv_obj_t *preview_image = lv_image_create(cont_center);
  lv_obj_set_size(preview_image, LV_HOR_RES * 0.5, LV_VER_RES * 0.5);
  lv_obj_align(preview_image, LV_ALIGN_CENTER, 0, 0);
  lv_obj_add_flag(preview_image, LV_OBJ_FLAG_HIDDEN);
  ai_chat_view->ui.preview_image = preview_image;

  lv_obj_t *icon_label = lv_label_create(cont_center);
  lv_obj_set_style_text_font(icon_label, system_get_icon_font(), 0);
  // lv_obj_set_style_text_color(icon_label, lv_color_white(), 0);
  lv_obj_set_style_text_color(icon_label, lv_color_white(), 0);
  lv_label_set_text(icon_label, CUSTOM_SYMBOL_VOLUME);
  lv_obj_align(icon_label, LV_ALIGN_TOP_MID, 0, 14);
  lv_obj_set_flag(icon_label, LV_OBJ_FLAG_HIDDEN, true);
  ai_chat_view->ui.icon_label = icon_label;

  lv_obj_t *label = lv_label_create(cont_center);
  lv_label_set_text(label, "");
  // lv_obj_set_style_text_color(label, lv_color_white(), 0);
  lv_obj_set_style_text_color(label, lv_color_white(), 0);
  lv_obj_set_width(label,
                   LV_HOR_RES * 0.9); // 限制宽度为屏幕宽度的 90%
  lv_obj_set_style_max_height(
      label, lv_obj_get_style_text_font(label, 0)->line_height * 3, 0);
  lv_label_set_long_mode(label,
                         LV_LABEL_LONG_MODE_WRAP); // 设置为自动换行模式
  lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER,
                              0); // 设置文本居中对齐
  lv_obj_align(label, LV_ALIGN_BOTTOM_MID, 0, -12);
  ai_chat_view->ui.label = label;

  // lv_obj_t* gif = lv_gif_create(cont);
  // lv_gif_set_src(gif, resource_pool_get_image("gif_staticstate"));
  // ai_chat_view->ui.gif_face = gif;

  lv_timer_t *update_timer =
      lv_timer_create((lv_timer_cb_t)ai_chat_view_update, 300, ai_chat_view);
  ai_chat_view->update_timer = update_timer;

  return ai_chat_view;
}

void ai_chat_view_delete(ai_chat_view_t *self) {
  if (self->update_timer) {
    lv_timer_delete(self->update_timer);
  }
  free(self);
}
