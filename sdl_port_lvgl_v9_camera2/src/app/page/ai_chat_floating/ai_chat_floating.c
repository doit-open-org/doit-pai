// ai_chat_floating.c
#include "ai_chat_floating.h"
#include "../../page/page.h"
#include "../../resource/resource_pool.h"
#include "../../system.h"
#include "../../utils/page_manager/inc/page_manager.h"
#include "../statusbar/statusbar.h"
#include "../style_utils.h"
#include "../volume_bar/volume_bar.h"
#include <src/core/lv_obj.h>
#include <src/core/lv_obj_event.h>
#include <src/core/lv_obj_pos.h>
#include <src/core/lv_obj_style_gen.h>
#include <src/core/lv_obj_tree.h>
#include <src/display/lv_display.h>
#include <src/layouts/flex/lv_flex.h>
#include <src/layouts/lv_layout.h>
#include <src/layouts/lv_layout_private.h>
#include <src/misc/lv_area.h>
#include <src/misc/lv_color.h>
#include <src/misc/lv_event.h>
#include <src/misc/lv_text.h>
#include <src/misc/lv_timer.h>
#include <src/widgets/label/lv_label.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  lv_obj_t *cont;
  lv_obj_t *label_emoji;
  lv_obj_t *preview_image;
  lv_obj_t *label;
  lv_obj_t *cont_up;
  lv_obj_t *cont_up_right;
  lv_obj_t *cont_down;
  lv_obj_t *cont_down_right;

  lv_obj_t *label_down_right;
} cont_t;

static cont_t view;

/* ↓↓↓按键事件回调 */
static key_event_cb_t key_cbs;
static void key_any_cb(key_btn_event_t e) {}
static void key_up_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    PM_LOG_INFO("up press");
    volume_bar_volume_up();
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("up double click");
    break;
  default:
    break;
  }
}
static void key_down_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    PM_LOG_INFO("down press");
    volume_bar_volume_down();
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("down double click");
    break;
  default:
    break;
  }
}
static void key_left_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    PM_LOG_INFO("left click");
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("left double click");
    break;
  default:
    break;
  }
}
static void key_right_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    PM_LOG_INFO("right click");
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("right double click");
    break;
  default:
    break;
  }
}
static void key_onoff_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    PM_LOG_INFO("onoff click");
    // if (system_get_ai_chat_state() == AI_CHAT_STATE_LISTENING) {
    //   ai_chat_floating_close();
    //   return;
    // }
    // system_toggle_ai_chat_mode();
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    // ai_chat_floating_close();
    break;
  default:
    break;
  }
}
static void key_take_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    PM_LOG_INFO("take click");
    // if (strcmp(page_get_current_name(), "camera") == 0) {
    //   ai_chat_floating_close();
    // } else {
    //   ai_chat_floating_close();
    //   page_start("camera");
    // }
    if (system_get_ai_chat_state() == AI_CHAT_STATE_LISTENING) {
      ai_chat_floating_close();
      return;
    }
    system_toggle_ai_chat_mode();
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("take double click");
    ai_chat_floating_close();
    break;
  default:
    break;
  }
}
static void key_event_init() {
  key_cbs.key_up_cb = key_up_cb;
  key_cbs.key_down_cb = key_down_cb;
  key_cbs.key_left_cb = key_left_cb;
  key_cbs.key_right_cb = key_right_cb;
  key_cbs.key_onoff_cb = key_onoff_cb;
  key_cbs.key_take_cb = key_take_cb;
  page_set_key_event_cb_floating(&key_cbs);
}
static void key_event_deinit() { page_set_key_event_cb_floating(NULL); }
/* ↑↑↑按键事件回调 */

// 添加滚动相关的结构体和变量
typedef struct {
  lv_obj_t *label;
  lv_coord_t text_height;
  lv_coord_t container_height;
  lv_coord_t scroll_limit;
  int16_t offset_y;
  bool scrolling_up;
  lv_timer_t *scroll_timer;
} scroll_label_info_t;

static scroll_label_info_t chat_label_info = {0};
static scroll_label_info_t user_label_info = {0};

// 滚动定时器回调函数
static void scroll_timer_cb(lv_timer_t *timer) {
  scroll_label_info_t *info =
      (scroll_label_info_t *)lv_timer_get_user_data(timer);

  if (info->text_height <= info->container_height) {
    return; // 文本未超出容器，无需滚动
  }

  lv_coord_t new_offset = info->offset_y;

  if (info->scrolling_up) {
    new_offset -= 1; // 向上滚动
    if (new_offset <= -info->scroll_limit) {
      info->scrolling_up = false; // 到达底部，改变方向
    }
  } else {
    new_offset += 1; // 向下滚动
    if (new_offset >= 0) {
      info->scrolling_up = true; // 到达顶部，改变方向
    }
  }

  info->offset_y = new_offset;
  lv_obj_set_style_translate_y(info->label, info->offset_y, 0);
}

// 启动自动滚动
static void start_auto_scroll(scroll_label_info_t *info, lv_obj_t *label,
                              lv_coord_t text_height,
                              lv_coord_t container_height) {
  if (info->scroll_timer) {
    lv_timer_delete(info->scroll_timer);
    info->scroll_timer = NULL;
  }

  info->label = label;
  info->text_height = text_height;
  info->container_height = container_height;
  info->scroll_limit = text_height - container_height;
  info->offset_y = 0;
  info->scrolling_up = true;

  // 只有当文本高度超过容器高度时才启动滚动
  if (text_height > container_height) {
    info->scroll_timer = lv_timer_create(scroll_timer_cb, 70, info); // 70ms间隔
  }
}

// 停止自动滚动
static void stop_auto_scroll(scroll_label_info_t *info) {
  if (info->label) {
    lv_obj_set_style_translate_y(info->label, 0, 0); // 复位
  }
  if (info->scroll_timer) {
    lv_timer_delete(info->scroll_timer);
    info->scroll_timer = NULL;
  }
  info->label = NULL;
}

static void on_down_text_size_changed(lv_event_t *e) {
  lv_obj_t *cont_down_right = (lv_obj_t *)lv_event_get_user_data(e);
  lv_obj_set_size(cont_down_right,
                  lv_obj_get_width(lv_event_get_current_target(e)),
                  lv_obj_get_height(lv_event_get_current_target(e)));
}

static void style_utils_set_bubble_style(lv_obj_t *bubble, bool is_user) {
  // 移除默认背景
  lv_obj_set_style_bg_opa(bubble, LV_OPA_MIN, 0);
  lv_obj_set_style_border_width(bubble, 0, 0);
  lv_obj_set_style_pad_all(bubble, 0, 0);

  // 创建一个容器来实现气泡效果
  lv_obj_set_style_pad_all(bubble, 8, 0);
  lv_obj_set_style_radius(bubble, 12, 0);

  if (is_user) {
    // 用户消息气泡样式 (右侧)
    lv_obj_set_style_bg_color(bubble, lv_color_make(0x42, 0x85, 0xF4),
                              0); // 蓝色
    lv_obj_set_style_bg_opa(bubble, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_left(bubble, 12, 0);
    lv_obj_set_style_pad_right(bubble, 12, 0);
    lv_obj_set_style_pad_top(bubble, 8, 0);
    lv_obj_set_style_pad_bottom(bubble, 8, 0);
  } else {
    // AI消息气泡样式 (左侧)
    lv_obj_set_style_bg_color(bubble, lv_color_make(0xF1, 0xF1, 0xF1),
                              0); // 浅灰色
    lv_obj_set_style_bg_opa(bubble, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_left(bubble, 12, 0);
    lv_obj_set_style_pad_right(bubble, 12, 0);
    lv_obj_set_style_pad_top(bubble, 8, 0);
    lv_obj_set_style_pad_bottom(bubble, 8, 0);
  }

  // 添加阴影效果
  lv_obj_set_style_shadow_width(bubble, 2, 0);
  lv_obj_set_style_shadow_color(bubble, lv_color_black(), 0);
  lv_obj_set_style_shadow_opa(bubble, LV_OPA_20, 0);
  lv_obj_set_style_shadow_ofs_x(bubble, 1, 0);
  lv_obj_set_style_shadow_ofs_y(bubble, 1, 0);
}

static void ai_chat_floating_create() {
  if (view.cont != NULL) {
    return;
  }
  lv_obj_t *top_layer = lv_layer_top();

  lv_obj_t *cont = lv_obj_create(top_layer);
  style_utils_set_main_cont_style(cont);
  lv_obj_set_style_layout(cont, LV_LAYOUT_FLEX, 0);
  lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_top(cont, STATUS_BAR_HEIGHT, 0);
  lv_obj_set_style_bg_color(cont, lv_color_white(), 0);
  lv_obj_set_style_bg_opa(cont, LV_OPA_MAX * 2 / 6, 0);
  view.cont = cont;

  lv_obj_t *cont_up = lv_obj_create(cont);
  lv_obj_set_style_bg_opa(cont_up, LV_OPA_MIN, 0);
  lv_obj_set_style_border_width(cont_up, 0, 0);
  lv_obj_set_style_pad_all(cont_up, 0, 0);
  lv_obj_set_style_pad_hor(cont_up, 8, 0);
  lv_obj_set_width(cont_up, LV_HOR_RES);
  lv_obj_set_style_layout(cont_up, LV_LAYOUT_FLEX, 0);
  lv_obj_set_style_flex_flow(cont_up, LV_FLEX_FLOW_ROW, 0);
  lv_obj_set_flex_align(cont_up, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_gap(cont_up, 8, 0);
  lv_obj_set_flex_grow(cont_up, 10);
  view.cont_up = cont_up;

  lv_obj_t *label_emoji = lv_label_create(cont_up);
  lv_obj_set_style_text_font(label_emoji, system_get_emoji_font_64(), 0);
  lv_label_set_text(label_emoji, "😶");
  view.label_emoji = label_emoji;

  lv_obj_t *cont_up_right = lv_obj_create(cont_up);
  // 应用Android风格气泡样式
  style_utils_set_bubble_style(cont_up_right, false); // AI消息样式
  lv_obj_set_height(cont_up_right, LV_SIZE_CONTENT);
  lv_obj_remove_flag(cont_up_right, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_width(cont_up_right, LV_SIZE_CONTENT);
  view.cont_up_right = cont_up_right;

  lv_obj_t *label = lv_label_create(cont_up_right);
  lv_label_set_text(label, "");
  lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, 0);
  lv_obj_set_style_text_color(label, lv_color_black(), 0); // 设置文本颜色为黑色
  view.label = label;

  lv_obj_t *preview_image = lv_image_create(cont_up_right);
  lv_obj_set_size(preview_image, LV_HOR_RES * 0.5, LV_VER_RES * 0.5);
  lv_obj_align(preview_image, LV_ALIGN_CENTER, 0, 0);
  lv_obj_add_flag(preview_image, LV_OBJ_FLAG_HIDDEN);
  view.preview_image = preview_image;

  lv_obj_t *cont_down = lv_obj_create(cont);
  lv_obj_set_style_bg_opa(cont_down, LV_OPA_MIN, 0);
  lv_obj_set_style_border_width(cont_down, 0, 0);
  lv_obj_set_style_pad_all(cont_down, 0, 0);
  lv_obj_set_width(cont_down, LV_HOR_RES);
  lv_obj_set_flex_grow(cont_down, 4);
  view.cont_down = cont_down;

  lv_obj_t *cont_down_right = lv_obj_create(cont_down);
  lv_obj_set_width(cont_down_right, LV_SIZE_CONTENT);
  lv_obj_set_height(cont_down_right, LV_SIZE_CONTENT);
  lv_obj_align(cont_down_right, LV_ALIGN_RIGHT_MID, -24, -4);
  lv_obj_remove_flag(cont_down_right, LV_OBJ_FLAG_SCROLLABLE);
  // 应用Android风格气泡样式
  style_utils_set_bubble_style(cont_down_right, true); // 用户消息样式
  view.cont_down_right = cont_down_right;

  lv_obj_t *label_down_right = lv_label_create(cont_down_right);
  lv_obj_set_style_text_align(label_down_right, LV_TEXT_ALIGN_LEFT, 0);
  lv_obj_set_style_text_color(label_down_right, lv_color_white(),
                              0); // 用户消息文本为白色
  lv_label_set_text(label_down_right, "");
  view.label_down_right = label_down_right;
}

static void ai_chat_floating_delete() {
  if (view.cont == NULL) {
    return;
  }

  // 清理滚动定时器
  stop_auto_scroll(&chat_label_info);
  stop_auto_scroll(&user_label_info);

  lv_obj_delete(view.cont);
  view.cont = NULL;
}

void ai_chat_floating_open() {
  if (view.cont != NULL) {
    ai_chat_floating_delete();
  }
  statusbar_appear_from_floating(true);
  ai_chat_floating_create();
  key_event_init();
  if (strcmp(page_get_current_name(), "camera") == 0) {
    system_close_camera();
  }
}

void ai_chat_floating_open_with_chat_text(const char *text) {
  ai_chat_floating_open();
  ai_chat_floating_set_chat_text(text);
}

void ai_chat_floating_close() {
  statusbar_set_left_text("");
  key_event_deinit();
  if (view.cont != NULL) {
    ai_chat_floating_delete();
    if (system_get_ai_chat_state() == AI_CHAT_STATE_LISTENING ||
        system_get_ai_chat_state() == AI_CHAT_STATE_SPEAKING) {
      system_set_ai_chat_mode_idle();
    }
  }
  // 如果是从camera页面打开的，则关闭后重新打开摄像头
  if (strcmp(page_get_current_name(), "camera") == 0) {
    system_open_camera();
  }
  statusbar_appear_from_floating(false);
}

bool ai_chat_floating_is_open() {
  if (view.cont == NULL) {
    return false;
  }
  return true;
}

void ai_chat_floating_set_emoji(const char *emoji) {
  if (view.cont == NULL || view.label_emoji == NULL) {
    return;
  }
  lv_label_set_text(view.label_emoji, emoji);
}

void ai_chat_floating_set_chat_text(const char *text) {
  if (view.cont == NULL || view.label == NULL) {
    return;
  }

  // 停止之前的滚动
  stop_auto_scroll(&chat_label_info);

  lv_label_set_text(view.label, text);
  lv_point_t size;
  lv_text_get_size(&size, text, system_get_text_font(), 0, 0, LV_SIZE_CONTENT,
                   LV_TEXT_FLAG_NONE);
  int w = LV_HOR_RES - 104 - 12;
  if (size.x > w) {
    lv_obj_set_width(view.label, w);
  } else {
    lv_obj_set_width(view.label, LV_SIZE_CONTENT);
    lv_obj_set_width(view.cont_up_right, LV_SIZE_CONTENT);
  }
  lv_text_get_size(&size, text, system_get_text_font(), 0, 0, w,
                   LV_TEXT_FLAG_NONE);
  int h = LV_VER_RES * 3 / 5 - 42;
  if (size.y > h) {
    // lv_obj_set_height(view.label, h);
    lv_obj_set_height(view.cont_up_right, h + 36);
    // 启动自动滚动
    start_auto_scroll(&chat_label_info, view.label, size.y, h + 36 - 8);
  } else {
    lv_obj_set_height(view.cont_up_right, LV_SIZE_CONTENT);
  }
  lv_obj_update_layout(view.cont_up_right);
}

void ai_chat_floating_set_user_text(const char *text) {
  if (view.cont == NULL || view.label_down_right == NULL) {
    return;
  }

  // 停止之前的滚动
  stop_auto_scroll(&user_label_info);

  lv_label_set_text(view.label_down_right, text);
  lv_point_t size;
  lv_text_get_size(&size, text, system_get_text_font(), 0, 0, LV_SIZE_CONTENT,
                   LV_TEXT_FLAG_NONE);
  int w = LV_HOR_RES - 48 - 32;
  if (size.x > w) {
    lv_obj_set_width(view.label_down_right, w);
  } else {
    lv_obj_set_width(view.label_down_right, LV_SIZE_CONTENT);
    lv_obj_set_width(view.cont_down_right, LV_SIZE_CONTENT);
  }
  lv_text_get_size(&size, text, system_get_text_font(), 0, 0, w,
                   LV_TEXT_FLAG_NONE);
  int h = 60 - 16;
  if (size.y > h) {
    // lv_obj_set_height(view.label_down_right, h);
    lv_obj_set_height(view.cont_down_right, h - 8);
    // 启动自动滚动
    start_auto_scroll(&user_label_info, view.label_down_right, size.y,
                      h - 8 - 8);
  } else {
    lv_obj_set_height(view.cont_down_right, LV_SIZE_CONTENT);
  }
  lv_obj_update_layout(view.cont_down_right);
}

void ai_chat_floating_set_preview_image(const lv_img_dsc_t *img_dsc) {
  if (view.cont != NULL && view.preview_image != NULL && view.label != NULL) {
    lv_obj_t *image = view.preview_image;
    lv_obj_t *label = view.label;
    if (img_dsc != NULL) {
      // zoom factor 0.5
      lv_image_set_scale(image, 128 * LV_HOR_RES / img_dsc->header.w);
      // 设置图片源并显示预览图片
      lv_image_set_src(image, img_dsc);
      lv_obj_clear_flag(image, LV_OBJ_FLAG_HIDDEN);
      // 隐藏emotion_label_
      if (label != NULL) {
        lv_obj_add_flag(label, LV_OBJ_FLAG_HIDDEN);
      }
    } else {
      // 隐藏预览图片并显示emotion_label_
      lv_obj_add_flag(image, LV_OBJ_FLAG_HIDDEN);
      if (label != NULL) {
        lv_obj_clear_flag(label, LV_OBJ_FLAG_HIDDEN);
      }
    }
  }
}