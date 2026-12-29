// dialog_yes_no.c
#include "dialog_yes_no.h"
#include "../../app_i18n.h"
#include "../../page/page.h"
#include "../../resource/resource_pool.h"
#include "../../system.h"
#include "../../utils/page_manager/inc/page_manager.h"
#include "../statusbar/statusbar.h"
#include "../style_utils.h"
#include "../volume_bar/volume_bar.h"
#include "lvgl.h"
#include <src/core/lv_group.h>
#include <src/core/lv_obj.h>
#include <src/core/lv_obj_event.h>
#include <src/core/lv_obj_pos.h>
#include <src/core/lv_obj_style_gen.h>
#include <src/display/lv_display.h>
#include <src/layouts/flex/lv_flex.h>
#include <src/misc/lv_anim.h>
#include <src/misc/lv_area.h>
#include <src/misc/lv_color.h>
#include <src/misc/lv_event.h>
#include <src/misc/lv_text.h>
#include <src/themes/lv_theme.h>
#include <src/widgets/label/lv_label.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  lv_obj_t *overlay;
  lv_obj_t *cont;
  lv_obj_t *title_label;
  lv_obj_t *msg_label;
  lv_obj_t *msg_area;
  lv_obj_t *yes_btn;
  lv_obj_t *no_btn;
  lv_group_t *group;            // 添加group成员
  dialog_yes_no_cb_t result_cb; // 回调函数指针
  void *user_data;              // 用户数据
} cont_t;

#define MAX_DIALOG_STACK 5

typedef struct {
  cont_t dialogs[MAX_DIALOG_STACK];
  int stack_top;
} dialog_stack_t;

static dialog_stack_t dialog_stack = { .stack_top = -1 };

static cont_t *get_current_dialog(void) {
  if (dialog_stack.stack_top < 0 || dialog_stack.stack_top >= MAX_DIALOG_STACK) {
    return NULL;
  }
  return &dialog_stack.dialogs[dialog_stack.stack_top];
}

typedef struct {
  lv_color_t overlay_color;
  lv_opa_t overlay_opa;
  lv_color_t cont_bg_color;
  // lv_color_t cont_bg_grad_color;
  lv_color_t cont_border_color;
  lv_color_t shadow_color;
  lv_opa_t shadow_opa;
  lv_color_t title_text_color;
  lv_color_t msg_text_color;
  lv_color_t divider_color;
  lv_color_t btn_bg_color;
  lv_color_t btn_bg_pressed;
  lv_color_t btn_bg_focused;
  lv_color_t btn_bg_focused_pressed;
  lv_color_t btn_text_color;
  lv_color_t btn_text_color_focused;
  bool is_dark;
} dialog_yes_no_theme_t;

static bool dialog_yes_no_is_dark_mode(void) {
  lv_obj_t* bottom = lv_layer_bottom();
  lv_obj_t* test_cont = lv_obj_create(bottom);
  lv_color_t color = lv_obj_get_style_bg_color(test_cont, 0);
  uint8_t brightness = lv_color_brightness(color);
  lv_obj_delete(test_cont);
  return brightness < 120;
}

static void dialog_yes_no_init_theme(dialog_yes_no_theme_t *theme) {
  bool is_dark = dialog_yes_no_is_dark_mode();

  if (is_dark) {
    theme->is_dark = true;
    theme->overlay_color = lv_color_hex(0x000000);
    theme->overlay_opa = LV_OPA_80;
    theme->cont_bg_color = lv_color_hex(0x1F2125);
    // theme->cont_bg_grad_color = lv_color_hex(0x181A1E);
    theme->cont_border_color = lv_color_hex(0x2F3238);
    theme->shadow_color = lv_color_hex(0x000000);
    theme->shadow_opa = LV_OPA_50;
    theme->title_text_color = lv_color_hex(0xF4F6FA);
    theme->msg_text_color = lv_color_hex(0xD0D3DB);
    theme->divider_color = lv_color_hex(0x2F3238);
    theme->btn_bg_color = lv_color_hex(0x2C3038);
    theme->btn_bg_pressed = lv_color_hex(0x3A3F4A);
    theme->btn_bg_focused = lv_color_hex(0x2F80ED);
    theme->btn_bg_focused_pressed = lv_color_hex(0x1B6BDB);
    theme->btn_text_color = lv_color_hex(0xFFFFFF);
    theme->btn_text_color_focused = lv_color_hex(0xFFFFFF);
  } else {
    theme->is_dark = false;
    theme->overlay_color = lv_color_hex(0x000000);
    theme->overlay_opa = LV_OPA_60;
    theme->cont_bg_color = lv_color_hex(0xFAFBFF);
    // theme->cont_bg_grad_color = lv_color_hex(0xFFFFFF);
    theme->cont_border_color = lv_color_hex(0xD9DEE7);
    theme->shadow_color = lv_color_hex(0x0F111A);
    theme->shadow_opa = LV_OPA_30;
    theme->title_text_color = lv_color_hex(0x212121);
    theme->msg_text_color = lv_color_hex(0x666666);
    theme->divider_color = lv_color_hex(0xE3E5EB);
    theme->btn_bg_color = lv_color_hex(0xFFFFFF);
    theme->btn_bg_pressed = lv_color_hex(0xF2F4F8);
    theme->btn_bg_focused = lv_color_hex(0x2F80ED);
    theme->btn_bg_focused_pressed = lv_color_hex(0x1B6BDB);
    theme->btn_text_color = lv_color_hex(0x303030);
    theme->btn_text_color_focused = lv_color_white();
  }
}

static void msg_scroll_anim_exec_cb(void *var, int32_t v);
static void msg_scroll_anim_setup(lv_obj_t *msg_area);
static void msg_scroll_anim_stop(cont_t *dialog);

/* ↓↓↓按键事件回调 */
static key_event_cb_t key_cbs;
static void key_any_cb(key_btn_event_t e) {}
static void key_up_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    PM_LOG_INFO("up click");
    // volume_bar_volume_up();
    // 切换焦点到否按钮
    if (get_current_dialog()->group != NULL) {
      lv_group_focus_prev(get_current_dialog()->group);
    }
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("up long press");
    break;
  default:
    break;
  }
}
static void key_down_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    PM_LOG_INFO("down click");
    // volume_bar_volume_down();
    // 切换焦点到是按钮
    if (get_current_dialog()->group != NULL) {
      lv_group_focus_next(get_current_dialog()->group);
    }
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("down long press");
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
    if (get_current_dialog()->group != NULL) {
      lv_group_focus_prev(get_current_dialog()->group);
    }
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("left long press");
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
    if (get_current_dialog()->group != NULL) {
      lv_group_focus_next(get_current_dialog()->group);
    }
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("right long press");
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
    // 触发当前焦点按钮的点击事件
    if (get_current_dialog()->group != NULL) {
      lv_obj_t *focused = lv_group_get_focused(get_current_dialog()->group);
      if (focused) {
        lv_obj_send_event(focused, LV_EVENT_CLICKED, NULL);
      }
    }
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    if (get_current_dialog()->result_cb) {
      get_current_dialog()->result_cb(DIALOG_YES_NO_RESULT_CLOSE, get_current_dialog()->user_data);
    }
    dialog_yes_no_close();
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
    // 触发当前焦点按钮的点击事件
    if (get_current_dialog()->group != NULL) {
      lv_obj_t *focused = lv_group_get_focused(get_current_dialog()->group);
      if (focused) {
        lv_obj_send_event(focused, LV_EVENT_CLICKED, NULL);
      }
    }
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    if (get_current_dialog()->result_cb) {
      get_current_dialog()->result_cb(DIALOG_YES_NO_RESULT_CLOSE, get_current_dialog()->user_data);
    }
    dialog_yes_no_close();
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
  page_set_key_event_cb_dialog(&key_cbs);
}
static void key_event_deinit() { page_set_key_event_cb_dialog(NULL); }
/* ↑↑↑按键事件回调 */

// 按钮事件处理函数
static void yes_btn_event_handler(lv_event_t *e) {
  lv_event_code_t code = lv_event_get_code(e);

  if (code == LV_EVENT_CLICKED) {
    PM_LOG_INFO("Yes button clicked");
    // 调用回调函数，传入YES结果
    if (get_current_dialog()->result_cb) {
      get_current_dialog()->result_cb(DIALOG_YES_NO_RESULT_YES, get_current_dialog()->user_data);
    }
    dialog_yes_no_close();
  }
}

static void no_btn_event_handler(lv_event_t *e) {
  lv_event_code_t code = lv_event_get_code(e);

  if (code == LV_EVENT_CLICKED) {
    PM_LOG_INFO("No button clicked");
    // 调用回调函数，传入NO结果
    if (get_current_dialog()->result_cb) {
      get_current_dialog()->result_cb(DIALOG_YES_NO_RESULT_NO, get_current_dialog()->user_data);
    }
    dialog_yes_no_close();
  }
}

static void msg_scroll_anim_exec_cb(void *var, int32_t v) {
  if (var == NULL) {
    return;
  }
  lv_obj_t *obj = (lv_obj_t *)var;
  lv_obj_scroll_to_y(obj, v, LV_ANIM_OFF);
}

static void msg_scroll_anim_setup(lv_obj_t *msg_area) {
  if (msg_area == NULL) {
    return;
  }
  lv_anim_del(msg_area, msg_scroll_anim_exec_cb);
  lv_obj_update_layout(msg_area);
  lv_coord_t scroll_range = lv_obj_get_scroll_bottom(msg_area);
  if (scroll_range <= 0) {
    return;
  }

  uint32_t anim_time = scroll_range * 35;
  // if (anim_time < 2000) {
  //   anim_time = 2000;
  // } else if (anim_time > 6000) {
  //   anim_time = 6000;
  // }

  lv_anim_t anim;
  lv_anim_init(&anim);
  lv_anim_set_var(&anim, msg_area);
  lv_anim_set_exec_cb(&anim, msg_scroll_anim_exec_cb);
  lv_anim_set_values(&anim, 0, scroll_range);
  lv_anim_set_duration(&anim, anim_time);
  lv_anim_set_playback_time(&anim, anim_time);
  lv_anim_set_repeat_count(&anim, LV_ANIM_REPEAT_INFINITE);
  lv_anim_set_repeat_delay(&anim, 600);
  lv_anim_set_playback_delay(&anim, 600);
  lv_anim_start(&anim);
}

static void msg_scroll_anim_stop(cont_t *dialog) {
  if (dialog->msg_area) {
    lv_anim_del(dialog->msg_area, msg_scroll_anim_exec_cb);
  }
}

static void dialog_yes_no_create(cont_t *dialog, const char *title, const char *message, const char *yes_text, const char *no_text) {
  if (dialog->cont != NULL) {
    return;
  }

  lv_obj_t *top_layer = lv_layer_top();
  dialog_yes_no_theme_t theme;
  dialog_yes_no_init_theme(&theme);

  // 设置最大宽度和高度
  lv_coord_t max_width = LV_HOR_RES * 4 / 5;
  lv_coord_t max_height = LV_VER_RES * 4 / 5;

  // 创建半透明遮罩层以突显对话框
  lv_obj_t *overlay = lv_obj_create(top_layer);
  lv_obj_remove_flag(overlay, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(overlay, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_size(overlay, LV_HOR_RES, LV_VER_RES);
  lv_obj_set_style_bg_color(overlay, theme.overlay_color, 0);
  lv_obj_set_style_bg_opa(overlay, theme.overlay_opa, 0);
  lv_obj_set_style_border_width(overlay, 0, 0);
  lv_obj_set_style_pad_all(overlay, 0, 0);
  lv_obj_set_style_radius(overlay, 0, 0);

  // 创建临时标签用于测量文本尺寸
  lv_obj_t *temp_label = lv_label_create(top_layer);
  lv_obj_set_style_text_font(temp_label,
                             lv_obj_get_style_text_font(lv_scr_act(), 0), 0);

  // 计算标题尺寸
  lv_label_set_text(temp_label, title ? title : "");
  lv_point_t title_size;
  lv_text_get_size(&title_size, title ? title : "",
                   lv_obj_get_style_text_font(temp_label, 0),
                   lv_obj_get_style_text_letter_space(temp_label, 0),
                   lv_obj_get_style_text_line_space(temp_label, 0),
                   LV_COORD_MAX, LV_TEXT_FLAG_NONE);

  // 计算消息尺寸
  lv_label_set_text(temp_label, message ? message : "");
  lv_point_t msg_size;
  lv_text_get_size(&msg_size, message ? message : "",
                   lv_obj_get_style_text_font(temp_label, 0),
                   lv_obj_get_style_text_letter_space(temp_label, 0),
                   lv_obj_get_style_text_line_space(temp_label, 0),
                   max_width - 40, LV_TEXT_FLAG_NONE);

  // 计算按钮尺寸（根据实际文本）
  lv_coord_t btn_width = 0;
  lv_coord_t yes_btn_width = 0;
  lv_coord_t no_btn_width = 0;
  lv_coord_t btn_height = 34; // 默认高度
  int btn_count = 0;
  
  if (yes_text != NULL) {
    btn_count++;
    lv_label_set_text(temp_label, yes_text);
    lv_point_t yes_btn_text_size;
    lv_text_get_size(&yes_btn_text_size, yes_text,
                     lv_obj_get_style_text_font(temp_label, 0),
                     lv_obj_get_style_text_letter_space(temp_label, 0),
                     lv_obj_get_style_text_line_space(temp_label, 0),
                     LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    yes_btn_width = yes_btn_text_size.x + 28;
    lv_coord_t yes_btn_height = yes_btn_text_size.y + 16;
    if (yes_btn_height < 34) yes_btn_height = 34;
    else if (yes_btn_height > 46) yes_btn_height = 46;
    if (yes_btn_height > btn_height) btn_height = yes_btn_height;
  }
  
  if (no_text != NULL) {
    btn_count++;
    lv_label_set_text(temp_label, no_text);
    lv_point_t no_btn_text_size;
    lv_text_get_size(&no_btn_text_size, no_text,
                     lv_obj_get_style_text_font(temp_label, 0),
                     lv_obj_get_style_text_letter_space(temp_label, 0),
                     lv_obj_get_style_text_line_space(temp_label, 0),
                     LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    no_btn_width = no_btn_text_size.x + 28;
    lv_coord_t no_btn_height = no_btn_text_size.y + 16;
    if (no_btn_height < 34) no_btn_height = 34;
    else if (no_btn_height > 46) no_btn_height = 46;
    if (no_btn_height > btn_height) btn_height = no_btn_height;
  }

  lv_obj_delete(temp_label); // 删除临时标签
  
  btn_width = LV_MAX(yes_btn_width, no_btn_width);
  if (btn_width == 0) btn_width = 80; // 默认宽度
  
  // 计算对话框所需尺寸（估算）
  lv_coord_t needed_width =
      LV_MAX(title_size.x, msg_size.x) + 48; // 加上左右padding
  lv_coord_t needed_height = title_size.y + msg_size.y + btn_height +
                             60; // 加上标题、消息、按钮和padding的高度
  
  // 应用最大尺寸限制
  lv_coord_t dialog_width;
  if (btn_count == 2) {
    dialog_width = LV_MIN(LV_MAX(needed_width, btn_width * 2 + 60), max_width);
  } else if (btn_count == 1) {
    dialog_width = LV_MIN(LV_MAX(needed_width, btn_width + 48), max_width);
  } else {
    dialog_width = LV_MIN(needed_width, max_width);
  }
  lv_coord_t dialog_height = LV_MIN(needed_height, max_height);
  // 创建对话框容器
  lv_obj_t *cont = lv_obj_create(overlay);
  lv_obj_set_size(cont, dialog_width, dialog_height);
  lv_obj_remove_flag(cont, LV_OBJ_FLAG_SCROLLABLE);

  // 设置容器样式（紧凑，适配小屏）
  lv_obj_set_style_radius(cont, 16, 0);
  lv_obj_set_style_border_width(cont, 1, 0);
  lv_obj_set_style_border_color(cont, theme.cont_border_color, 0);
  lv_obj_set_style_bg_color(cont, theme.cont_bg_color, 0);
  // lv_obj_set_style_bg_grad_color(cont, theme.cont_bg_grad_color, 0);
  // lv_obj_set_style_bg_grad_dir(cont, LV_GRAD_DIR_VER, 0);
  lv_obj_set_style_pad_top(cont, 14, 0);
  lv_obj_set_style_pad_bottom(cont, 8, 0);
  lv_obj_set_style_pad_left(cont, 18, 0);
  lv_obj_set_style_pad_right(cont, 18, 0);
  lv_obj_set_style_pad_row(cont, 8, 0);
  lv_obj_set_style_pad_column(cont, 0, 0);
  lv_obj_set_style_shadow_width(cont, 12, 0);
  lv_obj_set_style_shadow_color(cont, theme.shadow_color, 0);
  lv_obj_set_style_shadow_opa(cont, theme.shadow_opa, 0);
  lv_obj_set_style_shadow_offset_y(cont, 6, 0);
  lv_obj_set_style_shadow_spread(cont, 1, 0);

  lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(cont, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER);

  lv_obj_center(cont);

  // 创建标题标签
  lv_obj_t *title_label = lv_label_create(cont);
  lv_obj_set_style_max_width(title_label, lv_pct(100), 0);
  lv_obj_set_style_max_height(title_label, LV_SIZE_CONTENT, 0);
  lv_obj_set_style_text_color(title_label, theme.title_text_color, 0);
  lv_label_set_long_mode(title_label, LV_LABEL_LONG_SCROLL_CIRCULAR);
  lv_label_set_text(title_label, title ? title
                                      : app_i18n_text(APP_I18N_COMMON_CONFIRM));
  lv_obj_set_style_text_align(title_label, LV_TEXT_ALIGN_LEFT, 0);
  lv_obj_set_style_text_font(title_label, system_get_text_font(), 0);
  lv_obj_set_style_text_letter_space(title_label, 2, 0);
  lv_obj_set_style_text_line_space(title_label, 6, 0);
  lv_obj_set_style_flex_grow(title_label, 0, 0);

  // 创建消息滚动容器
  lv_obj_t *msg_area = lv_obj_create(cont);
  lv_obj_set_width(msg_area, lv_pct(100));
  lv_obj_set_height(msg_area, LV_SIZE_CONTENT);
  lv_obj_set_style_pad_all(msg_area, 0, 0);
  lv_obj_set_style_border_width(msg_area, 0, 0);
  lv_obj_set_style_bg_opa(msg_area, LV_OPA_TRANSP, 0);
  lv_obj_set_style_flex_grow(msg_area, 1, 0);
  lv_obj_add_flag(msg_area, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(msg_area, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(msg_area, LV_SCROLLBAR_MODE_AUTO);

  // 创建消息标签
  lv_obj_t *msg_label = lv_label_create(msg_area);
  lv_label_set_text(msg_label, message ? message
                                       : app_i18n_text(APP_I18N_COMMON_CONFIRM_MESSAGE));
  lv_label_set_long_mode(msg_label, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_text_color(msg_label, theme.msg_text_color, 0);
  lv_obj_set_style_pad_hor(msg_label, 0, 0);
  lv_obj_set_style_pad_ver(msg_label, 0, 0);
  lv_obj_set_width(msg_label, lv_pct(100));
  lv_obj_set_height(msg_label, LV_SIZE_CONTENT);
  lv_obj_set_style_text_font(msg_label, system_get_text_font(), 0);
  lv_obj_set_style_text_align(msg_label, LV_TEXT_ALIGN_LEFT, 0);

  // 创建分割线
  lv_obj_t *divider = lv_obj_create(cont);
  lv_obj_remove_flag(divider, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_width(divider, lv_pct(100));
  lv_obj_set_height(divider, 1);
  lv_obj_set_style_bg_color(divider, theme.divider_color, 0);
  lv_obj_set_style_bg_opa(divider, theme.is_dark ? LV_OPA_40 : LV_OPA_70, 0);
  lv_obj_set_style_border_width(divider, 0, 0);
  lv_obj_set_style_pad_all(divider, 0, 0);
  lv_obj_set_style_radius(divider, 0, 0);

  // 创建按钮容器（如果有按钮的话）
  lv_obj_t *btn_cont = NULL;
  lv_obj_t *yes_btn = NULL;
  lv_obj_t *no_btn = NULL;
  
  if (yes_text != NULL || no_text != NULL) {
    btn_cont = lv_obj_create(cont);
    lv_obj_set_width(btn_cont, lv_pct(100));
    lv_obj_set_height(btn_cont, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_left(btn_cont, 4, 0);
    lv_obj_set_style_pad_right(btn_cont, 4, 0);
    lv_obj_set_style_pad_top(btn_cont, 6, 0);
    lv_obj_set_style_pad_bottom(btn_cont, 5, 0);
    lv_obj_set_style_border_width(btn_cont, 0, 0);
    lv_obj_set_style_bg_opa(btn_cont, LV_OPA_TRANSP, 0);
    lv_obj_set_style_pad_column(btn_cont, 12, 0);
    
    // 设置按钮容器为水平布局
    lv_obj_set_flex_flow(btn_cont, LV_FLEX_FLOW_ROW);
    if (btn_count == 1) {
      // 只有一个按钮时居中显示
      lv_obj_set_flex_align(btn_cont, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                            LV_FLEX_ALIGN_CENTER);
    } else {
      // 两个按钮时右对齐
      lv_obj_set_flex_align(btn_cont, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER,
                            LV_FLEX_ALIGN_CENTER);
    }
  }
  
  // 创建"是"按钮（如果yes_text不为NULL）
  if (yes_text != NULL) {
    yes_btn = lv_button_create(btn_cont);
    lv_obj_set_size(yes_btn, btn_width, btn_height);
    lv_obj_set_style_margin_right(yes_btn, 0, 0);
    lv_obj_set_style_pad_all(yes_btn, 0, 0);
    
    lv_obj_set_style_radius(yes_btn, 12, 0);
    lv_obj_set_style_bg_color(yes_btn, theme.btn_bg_color, 0);
    lv_obj_set_style_bg_color(yes_btn, theme.btn_bg_pressed, LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(yes_btn, theme.btn_bg_focused, LV_STATE_FOCUSED);
    lv_obj_set_style_bg_color(yes_btn, theme.btn_bg_focused_pressed,
                              LV_STATE_FOCUSED | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(yes_btn, 0, 0);
    lv_obj_set_style_border_width(yes_btn, 0, LV_STATE_FOCUSED);
    lv_obj_set_style_border_width(yes_btn, 0, LV_STATE_PRESSED);
    lv_obj_set_style_border_width(yes_btn, 0,
                                  LV_STATE_FOCUSED | LV_STATE_PRESSED);
    lv_obj_set_style_outline_width(yes_btn, 0, 0);
    lv_obj_set_style_outline_width(yes_btn, 0, LV_STATE_FOCUSED);
    lv_obj_set_style_outline_width(yes_btn, 0, LV_STATE_PRESSED);
    lv_obj_set_style_outline_width(yes_btn, 0,
                                   LV_STATE_FOCUSED | LV_STATE_PRESSED);
    lv_obj_set_style_shadow_width(yes_btn, 0, 0);
    lv_obj_set_style_text_color(yes_btn, theme.btn_text_color, 0);
    lv_obj_set_style_text_color(yes_btn, theme.btn_text_color_focused,
                                LV_STATE_FOCUSED);
    lv_obj_set_style_text_color(yes_btn, theme.btn_text_color_focused,
                                LV_STATE_FOCUSED | LV_STATE_PRESSED);
    
    lv_obj_add_event_cb(yes_btn, yes_btn_event_handler, LV_EVENT_CLICKED, NULL);
    
    lv_obj_t *yes_label = lv_label_create(yes_btn);
    lv_label_set_text(yes_label, yes_text);
    lv_obj_set_style_text_font(yes_label, system_get_text_font(), 0);
    lv_obj_center(yes_label);
  }
  
  // 创建"否"按钮（如果no_text不为NULL）
  if (no_text != NULL) {
    no_btn = lv_button_create(btn_cont);
    lv_obj_set_size(no_btn, btn_width, btn_height);
    lv_obj_set_style_margin_left(no_btn, 0, 0);
    lv_obj_set_style_pad_all(no_btn, 0, 0);
    
    lv_obj_set_style_radius(no_btn, 12, 0);
    lv_obj_set_style_bg_color(no_btn, theme.btn_bg_color, 0);
    lv_obj_set_style_bg_color(no_btn, theme.btn_bg_pressed, LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(no_btn, theme.btn_bg_focused, LV_STATE_FOCUSED);
    lv_obj_set_style_bg_color(no_btn, theme.btn_bg_focused_pressed,
                              LV_STATE_FOCUSED | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(no_btn, 0, 0);
    lv_obj_set_style_border_width(no_btn, 0, LV_STATE_FOCUSED);
    lv_obj_set_style_border_width(no_btn, 0, LV_STATE_PRESSED);
    lv_obj_set_style_border_width(no_btn, 0, LV_STATE_FOCUSED | LV_STATE_PRESSED);
    lv_obj_set_style_outline_width(no_btn, 0, 0);
    lv_obj_set_style_outline_width(no_btn, 0, LV_STATE_FOCUSED);
    lv_obj_set_style_outline_width(no_btn, 0, LV_STATE_PRESSED);
    lv_obj_set_style_outline_width(no_btn, 0,
                                   LV_STATE_FOCUSED | LV_STATE_PRESSED);
    lv_obj_set_style_shadow_width(no_btn, 0, 0);
    lv_obj_set_style_text_color(no_btn, theme.btn_text_color, 0);
    lv_obj_set_style_text_color(no_btn, theme.btn_text_color_focused,
                                LV_STATE_FOCUSED);
    lv_obj_set_style_text_color(no_btn, theme.btn_text_color_focused,
                                LV_STATE_FOCUSED | LV_STATE_PRESSED);
    
    lv_obj_add_event_cb(no_btn, no_btn_event_handler, LV_EVENT_CLICKED, NULL);
    
    lv_obj_t *no_label = lv_label_create(no_btn);
    lv_label_set_text(no_label, no_text);
    lv_obj_set_style_text_font(no_label, system_get_text_font(), 0);
    lv_obj_center(no_label);
  }
  
  // 创建输入组以便使用键盘导航（仅当有按钮时）
  lv_group_t *group = NULL;
  if (yes_btn != NULL || no_btn != NULL) {
    group = lv_group_create();
    if (yes_btn != NULL) {
      lv_group_add_obj(group, yes_btn);
    }
    if (no_btn != NULL) {
      lv_group_add_obj(group, no_btn);
    }
  }
  
  // 保存对象引用
  dialog->overlay = overlay;
  dialog->cont = cont;
  dialog->title_label = title_label;
  dialog->msg_area = msg_area;
  dialog->msg_label = msg_label;
  dialog->yes_btn = yes_btn;
  dialog->no_btn = no_btn;
  dialog->group = group;
  
  lv_obj_update_layout(cont);
  msg_scroll_anim_setup(dialog->msg_area);
  
  // 默认焦点在第一个可用按钮上
  if (group != NULL) {
    if (yes_btn != NULL) {
      lv_group_focus_obj(yes_btn);
    } else if (no_btn != NULL) {
      lv_group_focus_obj(no_btn);
    }
  }
}

static void dialog_yes_no_delete() {
  cont_t *dialog = get_current_dialog();
  if (dialog == NULL || dialog->cont == NULL) {
    return;
  }

  // 删除输入组
  if (dialog->group) {
    lv_group_del(dialog->group);
    dialog->group = NULL;
  }

  msg_scroll_anim_stop(dialog);

  if (dialog->overlay) {
    lv_obj_delete(dialog->overlay);
    dialog->overlay = NULL;
  } else {
    lv_obj_delete(dialog->cont);
  }

  dialog->cont = NULL;
  dialog->title_label = NULL;
  dialog->msg_area = NULL;
  dialog->msg_label = NULL;
  dialog->yes_btn = NULL;
  dialog->no_btn = NULL;
  dialog->result_cb = NULL;
  dialog->user_data = NULL;
}

void dialog_yes_no_open(const char *title, const char *message,
                        dialog_yes_no_cb_t cb, void *user_data) {
  // 检查栈是否已满
  if (dialog_stack.stack_top >= MAX_DIALOG_STACK - 1) {
    PM_LOG_ERROR("Dialog stack full, cannot open more dialogs");
    return;
  }

  // 入栈：如果有当前对话框，先隐藏它
  cont_t *current = get_current_dialog();
  if (current != NULL && current->cont != NULL) {
    lv_obj_add_flag(current->overlay, LV_OBJ_FLAG_HIDDEN);
  }

  // 创建新对话框并压栈
  dialog_stack.stack_top++;
  cont_t *new_dialog = get_current_dialog();

  // 初始化新对话框结构
  memset(new_dialog, 0, sizeof(cont_t));

  // 保存回调和用户数据
  new_dialog->result_cb = cb;
  new_dialog->user_data = user_data;

  // 创建新对话框UI（使用默认按钮文本）
  dialog_yes_no_create(new_dialog, title, message,
                       app_i18n_text(APP_I18N_COMMON_YES),
                       app_i18n_text(APP_I18N_COMMON_NO));
  key_event_init();
}

void dialog_yes_no_open_ex(const char *title, const char *message, const char *yes_text, const char *no_text, dialog_yes_no_cb_t cb, void *user_data) {
  // 检查栈是否已满
  if (dialog_stack.stack_top >= MAX_DIALOG_STACK - 1) {
    PM_LOG_ERROR("Dialog stack full, cannot open more dialogs");
    return;
  }
  
  // 入栈：如果有当前对话框，先隐藏它
  cont_t *current = get_current_dialog();
  if (current != NULL && current->cont != NULL) {
    lv_obj_add_flag(current->overlay, LV_OBJ_FLAG_HIDDEN);
  }
  
  // 创建新对话框并压栈
  dialog_stack.stack_top++;
  cont_t *new_dialog = get_current_dialog();
  
  // 初始化新对话框结构
  memset(new_dialog, 0, sizeof(cont_t));
  
  // 保存回调和用户数据
  new_dialog->result_cb = cb;
  new_dialog->user_data = user_data;
  
  // 创建新对话框UI（使用自定义按钮文本）
  dialog_yes_no_create(new_dialog, title, message, yes_text, no_text);
  key_event_init();
}

void dialog_yes_no_close() {
  key_event_deinit();

  cont_t *current = get_current_dialog();
  if (current == NULL) {
    return;
  }

  // 删除当前对话框
  dialog_yes_no_delete();

  // 出栈
  dialog_stack.stack_top--;

  // 如果栈不为空，恢复显示上一个对话框
  if (dialog_stack.stack_top >= 0) {
    cont_t *prev = get_current_dialog();
    if (prev != NULL && prev->cont != NULL) {
      lv_obj_clear_flag(prev->overlay, LV_OBJ_FLAG_HIDDEN);
      // 重新初始化按键事件以支持上一个对话框
      key_event_init();
    }
  }
}

bool dialog_yes_no_is_open() {
  if (get_current_dialog()->cont == NULL) {
    return false;
  }
  return true;
}
