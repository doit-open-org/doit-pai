#include "ai_chat_text_view.h"

#include "../../page/page.h"
#include "../../resource/resource_pool.h"
#include "../../utils/anim_helper/anim_helper.h"

#include "../statusbar/statusbar.h"
#include "../style_utils.h"
#include "ai_chat_text.h"
#include <src/core/lv_obj.h>
#include <src/core/lv_obj_pos.h>
#include <src/core/lv_obj_style_gen.h>
#include <src/display/lv_display.h>
#include <src/layouts/flex/lv_flex.h>
#include <src/layouts/lv_layout.h>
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

ai_chat_text_view_t *ai_chat_text_view_create(lv_obj_t *root) {
  style_utils_set_root_style(root);
  ai_chat_text_view_t *ai_chat_text_view =
      (ai_chat_text_view_t *)calloc(1, sizeof(ai_chat_text_view_t));

  lv_obj_t *cont = lv_obj_create(root);
  style_utils_set_main_cont_style(cont);
  ai_chat_text_view->ui.cont = cont;

  lv_obj_t *background_gif = lv_gif_create(cont);
  lv_obj_add_flag(background_gif, LV_OBJ_FLAG_HIDDEN);
  lv_obj_center(background_gif);
  ai_chat_text_view->ui.background_gif = background_gif;

  lv_obj_t *background_image = lv_image_create(cont);
  lv_obj_add_flag(background_image, LV_OBJ_FLAG_HIDDEN);
  lv_obj_center(background_image);
  ai_chat_text_view->ui.background_image = background_image;

  const lv_image_dsc_t *background_image_dsc =
      system_get_chat_background_image();
  // const char *background_image_dsc =
  //     "A:/home/lucinhu/Downloads/webwxgetmsgimg1.gif";
  if (background_image_dsc != NULL) {
    if (system_get_chat_background_image_is_gif()) {
      lv_gif_set_src(background_gif, background_image_dsc);
      lv_obj_remove_flag(background_gif, LV_OBJ_FLAG_HIDDEN);
      PM_LOG_INFO("is gif");
    } else {
      lv_image_set_src(background_image, background_image_dsc);
      lv_obj_remove_flag(background_image, LV_OBJ_FLAG_HIDDEN);
      PM_LOG_INFO("is image");
    }
  }

  lv_obj_t *cont_center = lv_obj_create(cont);
  lv_obj_set_style_border_width(cont_center, 0, 0);
  lv_obj_set_size(cont_center, LV_HOR_RES, LV_VER_RES);
  lv_obj_set_style_bg_color(cont_center, system_get_chat_background_color(), 0);
  lv_obj_set_style_pad_top(cont_center, STATUS_BAR_HEIGHT, 0);
  lv_obj_set_style_layout(cont_center, LV_LAYOUT_FLEX, 0);
  lv_obj_set_scrollbar_mode(cont_center, LV_SCROLLBAR_MODE_OFF);
  lv_obj_set_style_radius(cont_center, 0, 0);
  lv_obj_set_width(cont_center, LV_HOR_RES);
  lv_obj_set_flex_grow(cont_center, 1);
  lv_obj_set_style_pad_all(cont_center, 5, 0);
  lv_obj_set_flex_flow(cont_center,
                       LV_FLEX_FLOW_COLUMN); // 垂直布局（从上到下）
  lv_obj_set_flex_align(cont_center, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_SPACE_EVENLY); // 子对象居中对齐，等距分布
  ai_chat_text_view->ui.cont_center = cont_center;

  if (background_image_dsc != NULL) {
    // 如果有背景图的话，中间容器的背景要设为透明
    lv_obj_set_style_bg_opa(cont_center, LV_OPA_0, 0);
  }

  lv_obj_t *label_emoji = lv_label_create(cont_center);
  lv_obj_set_style_text_font(label_emoji, resource_pool_get_font("emoji_64"),
                             0);
  lv_label_set_text(label_emoji, "");
  ai_chat_text_view->ui.label_emoji = label_emoji;

  lv_obj_t *image_emoji = lv_image_create(cont_center);
  lv_obj_align(image_emoji, LV_ALIGN_CENTER, 0, 0);
  lv_obj_add_flag(image_emoji, LV_OBJ_FLAG_HIDDEN);
  ai_chat_text_view->ui.image_emoji = image_emoji;

  lv_obj_t *gif_emoji = lv_gif_create(cont_center);
  lv_obj_align(gif_emoji, LV_ALIGN_CENTER, 0, 0);
  lv_obj_add_flag(gif_emoji, LV_OBJ_FLAG_HIDDEN);
  ai_chat_text_view->ui.gif_emoji = gif_emoji;

  lv_obj_t *preview_image = lv_image_create(cont_center);
  lv_obj_set_size(preview_image, LV_HOR_RES * 0.5, LV_VER_RES * 0.5);
  lv_obj_align(preview_image, LV_ALIGN_CENTER, 0, 0);
  lv_obj_add_flag(preview_image, LV_OBJ_FLAG_HIDDEN);
  ai_chat_text_view->ui.preview_image = preview_image;

  lv_obj_t *label_scroll = lv_obj_create(cont_center);
  lv_obj_set_style_bg_opa(label_scroll, LV_OPA_0, 0);
  lv_obj_set_style_border_width(label_scroll, 0, 0);
  lv_obj_set_style_pad_all(label_scroll, 0, 0);
  lv_obj_set_width(label_scroll, LV_PCT(90));
  lv_obj_set_height(label_scroll, LV_SIZE_CONTENT);
  lv_obj_set_scrollbar_mode(label_scroll, LV_SCROLLBAR_MODE_OFF);
  lv_obj_remove_flag(label_scroll, LV_OBJ_FLAG_SCROLLABLE);
  ai_chat_text_view->ui.label_scroll = label_scroll;

  lv_obj_t *label = lv_label_create(label_scroll);
  lv_label_set_text(label, "");
  lv_obj_set_width(label, LV_PCT(100));
  lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
  ai_chat_text_view->ui.label = label;

  lv_obj_t *floating_label_scroll = lv_obj_create(cont);
  lv_obj_set_style_bg_opa(floating_label_scroll, LV_OPA_0, 0);
  lv_obj_align(floating_label_scroll, LV_ALIGN_BOTTOM_MID, 0, -10);
  lv_obj_set_style_border_width(floating_label_scroll, 0, 0);
  lv_obj_set_style_pad_all(floating_label_scroll, 0, 0);
  lv_obj_set_width(floating_label_scroll, LV_PCT(90));
  lv_obj_set_height(floating_label_scroll, LV_SIZE_CONTENT);
  lv_obj_set_scrollbar_mode(floating_label_scroll, LV_SCROLLBAR_MODE_OFF);
  lv_obj_remove_flag(floating_label_scroll, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(floating_label_scroll, LV_OBJ_FLAG_HIDDEN);
  ai_chat_text_view->ui.floating_label_scroll = floating_label_scroll;

  lv_obj_t *floating_label = lv_label_create(floating_label_scroll);
  lv_label_set_text(floating_label, "");
  lv_obj_set_width(floating_label, LV_PCT(100));
  lv_label_set_long_mode(floating_label, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_text_align(floating_label, LV_TEXT_ALIGN_CENTER, 0);
  ai_chat_text_view->ui.floating_label = floating_label;

  return ai_chat_text_view;
}

void ai_chat_text_view_delete(ai_chat_text_view_t *self) { free(self); }
