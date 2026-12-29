#include "ai_chat_text.h"
#include "../../system.h"
#include "../ai_chat_floating/ai_chat_floating.h"
#include "../app_floating_menu/app_floating_menu.h"
#include "../page.h"
#include "../statusbar/statusbar.h"
#include "../volume_bar/volume_bar.h"
// #include "ai_chat_text_model.h"
#include "ai_chat_text_view.h"
#include <src/core/lv_obj.h>
#include <src/core/lv_obj_style.h>
#include <src/core/lv_obj_style_gen.h>
#include <src/display/lv_display.h>
#include <src/misc/lv_anim.h>
#include <src/misc/lv_anim_timeline.h>
#include <src/misc/lv_timer.h>
#include <src/widgets/image/lv_image.h>
#include <src/widgets/label/lv_label.h>
#include <stdio.h>

static ai_chat_text_t ai_chat;
static lv_timer_t *scroll_timer = NULL;
static int32_t label_pause_counter = 0;
static int32_t floating_pause_counter = 0;
static bool label_scrolling_up = false;
static bool floating_scrolling_up = false;

static void scroll_timer_cb(lv_timer_t *timer) {
  if (ai_chat.ai_chat_text_view == NULL) {
    lv_timer_del(timer);
    scroll_timer = NULL;
    return;
  }

  lv_obj_t *label_scroll = ai_chat.ai_chat_text_view->ui.label_scroll;
  lv_obj_t *label = ai_chat.ai_chat_text_view->ui.label;
  lv_obj_t *floating_label_scroll =
      ai_chat.ai_chat_text_view->ui.floating_label_scroll;
  lv_obj_t *floating_label = ai_chat.ai_chat_text_view->ui.floating_label;

  if (label_scroll != NULL &&
      lv_obj_has_flag(label_scroll, LV_OBJ_FLAG_SCROLLABLE)) {
    if (label_pause_counter > 0) {
      label_pause_counter--;
    } else {
      int32_t scroll_y = lv_obj_get_scroll_y(label_scroll);
      int32_t container_height = lv_obj_get_height(label_scroll);
      int32_t label_height = lv_obj_get_height(label);
      int32_t scroll_bottom = label_height - container_height;

      if (!label_scrolling_up) {
        if (scroll_y >= scroll_bottom) {
          label_scrolling_up = true;
          label_pause_counter = 20;
        } else {
          lv_obj_scroll_by(label_scroll, 0, -1, LV_ANIM_OFF);
        }
      } else {
        if (scroll_y <= 0) {
          label_scrolling_up = false;
          label_pause_counter = 20;
        } else {
          lv_obj_scroll_by(label_scroll, 0, 1, LV_ANIM_OFF);
        }
      }
    }
  }

  if (floating_label_scroll != NULL &&
      lv_obj_has_flag(floating_label_scroll, LV_OBJ_FLAG_SCROLLABLE)) {
    if (floating_pause_counter > 0) {
      floating_pause_counter--;
    } else {
      int32_t scroll_y = lv_obj_get_scroll_y(floating_label_scroll);
      int32_t container_height = lv_obj_get_height(floating_label_scroll);
      int32_t floating_label_height = lv_obj_get_height(floating_label);
      int32_t scroll_bottom = floating_label_height - container_height;

      if (!floating_scrolling_up) {
        if (scroll_y >= scroll_bottom) {
          floating_scrolling_up = true;
          floating_pause_counter = 20;
        } else {
          lv_obj_scroll_by(floating_label_scroll, 0, -1, LV_ANIM_OFF);
        }
      } else {
        if (scroll_y <= 0) {
          floating_scrolling_up = false;
          floating_pause_counter = 20;
        } else {
          lv_obj_scroll_by(floating_label_scroll, 0, 1, LV_ANIM_OFF);
        }
      }
    }
  }
}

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
    // system_toggle_ai_chat_mode();
    app_floating_menu_open();
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("onoff double click");
    // page_back();
    break;
  case KEY_BTN_EVENT_LONG_PRESS:
    PM_LOG_INFO("onoff long press");
    // if(page_last_has_name("menu")){
    //   page_pop_until("menu");
    // }else{
    //   page_start("menu");
    // }
    // app_floating_menu_open();
    break;
  default:
    break;
  }
}
static void key_take_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    // system_set_ai_chat_mode_idle();
    // page_start("camera");
    system_toggle_ai_chat_mode();
    PM_LOG_INFO("take click");
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("take double click");
    // if (page_last_has_name("camera")) {
    //   page_pop_until("camera");
    // } else {
    //   page_start("camera");
    // }
    // page_back();
    // 打开相机
    if (page_last_has_name("camera")) {
      page_pop_until("camera");
    } else {
      page_start("camera");
    }
    break;
  case KEY_BTN_EVENT_LONG_PRESS:
    PM_LOG_INFO("take long press");
    // if (page_last_has_name("menu")) {
    //   page_pop_until("menu");
    // } else {
    //   page_start("menu");
    // }
    // app_floating_menu_open();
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
  page_set_key_event_cb_normal(&key_cbs);
}
static void key_event_deinit() { page_set_key_event_cb_normal(NULL); }
/* ↑↑↑按键事件回调 */

static void on_custom_attr_config(page_base_t *self) {
  page_set_custom_cache_enable(self, false);
  page_set_custom_load_anim_type(self, LOAD_ANIM_NONE, 0,
                                 lv_anim_path_step);
}

/* Page load */
static void on_view_load(page_base_t *self) {
  ai_chat.ai_chat_text_view = ai_chat_text_view_create(self->root);
  // ai_chat.ai_chat_text_model = ai_chat_text_model_init();
  statusbar_appear(true);
  PM_LOG_ERROR("load--------------------------");
  // lv_obj_fade_in(ai_chat.ai_chat_text_view->ui.cont, 0, 500);
  printf("对话页，加载:page:%p,view%p\n", self, ai_chat.ai_chat_text_view);
}

/* Page load complete */
static void on_view_did_load(page_base_t *self) {}

/* Page will be displayed soon  */
static void on_view_will_appear(page_base_t *self) {
  if (ai_chat_floating_is_open()) {
    ai_chat_floating_close();
  }
  system_set_emotion("neutral");
}

/* The page is displayed  */
static void on_view_did_appear(page_base_t *self) { key_event_init(); };

/* Page is about to disappear */
static void on_view_will_disappear(page_base_t *self) {
  // lv_anim_timeline_start(ai_chat.ai_chat_text_view->ui.anim_timeline);
  key_event_deinit();
  system_set_ai_chat_mode_idle();
  // 没在播放的话才清除文字
  if (system_music_is_playing() == false) {
    statusbar_set_left_text("");
  }
}

/* Page disappeared complete  */
static void on_view_did_disappear(page_base_t *self) {}

/* Page uninstall complete  */
static void on_view_did_unload(page_base_t *self) {
  if (scroll_timer != NULL) {
    lv_timer_del(scroll_timer);
    scroll_timer = NULL;
  }
  ai_chat_text_view_delete(ai_chat.ai_chat_text_view);
  ai_chat.ai_chat_text_view = NULL;
  PM_LOG_INFO("unload--------------------------");
  printf("对话页，卸载:page:%p,view%p\n", self, ai_chat.ai_chat_text_view);
}

static page_vtable_t page_param = {
    .on_custom_attr_config = on_custom_attr_config,
    .on_view_load = on_view_load,
    .on_view_did_load = on_view_did_load,
    .on_view_will_appear = on_view_will_appear,
    .on_view_did_appear = on_view_did_appear,
    .on_view_will_disappear = on_view_will_disappear,
    .on_view_did_disappear = on_view_did_disappear,
    .on_view_did_unload = on_view_did_unload,
};

page_vtable_t *ai_chat_text_create(const char *name) {
  ai_chat.page_param = &page_param;
  ai_chat.name = name;

  return &page_param;
}

void ai_chat_text_set_chat_text(const char *text) {
  if (ai_chat.ai_chat_text_view != NULL &&
      ai_chat.ai_chat_text_view->ui.label != NULL &&
      ai_chat.ai_chat_text_view->ui.floating_label != NULL) {
    lv_obj_t *label = ai_chat.ai_chat_text_view->ui.label;
    lv_obj_t *label_scroll = ai_chat.ai_chat_text_view->ui.label_scroll;
    lv_obj_t *floating_label = ai_chat.ai_chat_text_view->ui.floating_label;
    lv_obj_t *floating_label_scroll =
        ai_chat.ai_chat_text_view->ui.floating_label_scroll;

    lv_label_set_text(label, text);
    lv_label_set_text(floating_label, text);

    lv_obj_update_layout(label);
    lv_obj_update_layout(label_scroll);
    lv_obj_update_layout(floating_label);
    lv_obj_update_layout(floating_label_scroll);

    // 复位滚动
    lv_obj_scroll_to_y(label_scroll, 0, LV_ANIM_OFF);
    lv_obj_scroll_to_y(floating_label_scroll, 0, LV_ANIM_OFF);

    int32_t label_height = lv_obj_get_height(label);
    int32_t floating_label_height = lv_obj_get_height(floating_label);
    int32_t max_height = LV_VER_RES / 2;

    bool need_scroll =
        (label_height > max_height) || (floating_label_height > max_height);

    if (label_height > max_height) {
      lv_obj_set_height(label_scroll, max_height);
      lv_obj_add_flag(label_scroll, LV_OBJ_FLAG_SCROLLABLE);
      lv_obj_update_layout(label_scroll);
      lv_obj_scroll_to_y(label_scroll, 0, LV_ANIM_OFF);
      label_pause_counter = 50;
      label_scrolling_up = false;
    } else {
      lv_obj_set_height(label_scroll, LV_SIZE_CONTENT);
      lv_obj_remove_flag(label_scroll, LV_OBJ_FLAG_SCROLLABLE);
    }

    if (floating_label_height > max_height) {
      lv_obj_set_height(floating_label_scroll, max_height);
      lv_obj_add_flag(floating_label_scroll, LV_OBJ_FLAG_SCROLLABLE);
      lv_obj_update_layout(floating_label_scroll);
      lv_obj_scroll_to_y(floating_label_scroll, 0, LV_ANIM_OFF);
      floating_pause_counter = 50;
      floating_scrolling_up = false;
    } else {
      lv_obj_set_height(floating_label_scroll, LV_SIZE_CONTENT);
      lv_obj_remove_flag(floating_label_scroll, LV_OBJ_FLAG_SCROLLABLE);
    }

    if (need_scroll) {
      if (scroll_timer == NULL) {
        scroll_timer = lv_timer_create(scroll_timer_cb, 20, NULL);
      }
    } else {
      if (scroll_timer != NULL) {
        lv_timer_del(scroll_timer);
        scroll_timer = NULL;
      }
    }

    lv_obj_set_style_text_color(label, system_get_text_color(), 0);
    lv_obj_set_style_text_color(floating_label, system_get_text_color(), 0);
  }
}
void ai_chat_text_set_emoji(const char *emoji) {
  if (ai_chat.ai_chat_text_view != NULL &&
      ai_chat.ai_chat_text_view->ui.label_emoji != NULL) {
    lv_obj_add_flag(ai_chat.ai_chat_text_view->ui.floating_label,
                    LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(ai_chat.ai_chat_text_view->ui.label, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(ai_chat.ai_chat_text_view->ui.label_emoji, emoji);
    lv_obj_clear_flag(ai_chat.ai_chat_text_view->ui.label_emoji,
                      LV_OBJ_FLAG_HIDDEN);
    if (ai_chat.ai_chat_text_view->ui.preview_image != NULL) {
      lv_obj_add_flag(ai_chat.ai_chat_text_view->ui.preview_image,
                      LV_OBJ_FLAG_HIDDEN);
    }
    if (ai_chat.ai_chat_text_view->ui.image_emoji != NULL) {
      lv_obj_add_flag(ai_chat.ai_chat_text_view->ui.image_emoji,
                      LV_OBJ_FLAG_HIDDEN);
    }
    if (ai_chat.ai_chat_text_view->ui.gif_emoji != NULL) {
      lv_obj_add_flag(ai_chat.ai_chat_text_view->ui.gif_emoji,
                      LV_OBJ_FLAG_HIDDEN);
    }
  }
}

void ai_chat_text_set_image_emoji(const lv_img_dsc_t *img_dsc) {
  if (ai_chat.ai_chat_text_view != NULL &&
      ai_chat.ai_chat_text_view->ui.preview_image != NULL &&
      ai_chat.ai_chat_text_view->ui.label_emoji != NULL &&
      ai_chat.ai_chat_text_view->ui.image_emoji != NULL &&
      ai_chat.ai_chat_text_view->ui.gif_emoji != NULL) {
    lv_obj_t *image = ai_chat.ai_chat_text_view->ui.preview_image;
    lv_obj_t *image_emoji = ai_chat.ai_chat_text_view->ui.image_emoji;
    lv_obj_t *gif_emoji = ai_chat.ai_chat_text_view->ui.gif_emoji;
    lv_obj_t *emoji = ai_chat.ai_chat_text_view->ui.label_emoji;
    if (img_dsc != NULL) {
      // zoom factor 0.5
      // lv_image_set_scale(image, 128 * LV_HOR_RES / img_dsc->header.w);
      // 设置图片源并显示预览图片
      lv_image_set_src(image_emoji, img_dsc);
      lv_obj_clear_flag(image_emoji, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(gif_emoji, LV_OBJ_FLAG_HIDDEN);
      if (emoji != NULL && image != NULL) {
        lv_obj_add_flag(emoji, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(image, LV_OBJ_FLAG_HIDDEN);
      }
      int image_width, image_height;
      // image_width = lv_obj_get_width(image_emoji);
      image_height = lv_obj_get_height(image_emoji);
      lv_obj_t *label = ai_chat.ai_chat_text_view->ui.label;
      lv_obj_t *floating_label = ai_chat.ai_chat_text_view->ui.floating_label;
      if (image_height >=
              LV_VER_RES -
                  4 * (lv_obj_get_style_text_font(label, 0)->line_height) &&
          lv_obj_has_flag(floating_label, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_remove_flag(floating_label, LV_OBJ_FLAG_HIDDEN);
        // lv_label_set_text(floating_label, lv_label_get_text(label));
        lv_obj_add_flag(label, LV_OBJ_FLAG_HIDDEN);
      } else if (image_height <
                     LV_VER_RES - 4 * (lv_obj_get_style_text_font(label, 0)
                                           ->line_height) &&
                 lv_obj_has_flag(label, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_add_flag(floating_label, LV_OBJ_FLAG_HIDDEN);
        // lv_label_set_text(label, lv_label_get_text(floating_label));
        lv_obj_remove_flag(label, LV_OBJ_FLAG_HIDDEN);
      }
    } else {
      lv_obj_add_flag(gif_emoji, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(image_emoji, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(image, LV_OBJ_FLAG_HIDDEN);
      if (emoji != NULL) {
        lv_obj_clear_flag(emoji, LV_OBJ_FLAG_HIDDEN);
      }
    }
  }
}

void ai_chat_text_set_gif_emoji(const lv_img_dsc_t *img_dsc) {
  if (ai_chat.ai_chat_text_view != NULL &&
      ai_chat.ai_chat_text_view->ui.preview_image != NULL &&
      ai_chat.ai_chat_text_view->ui.label_emoji != NULL &&
      ai_chat.ai_chat_text_view->ui.image_emoji != NULL &&
      ai_chat.ai_chat_text_view->ui.gif_emoji != NULL) {
    lv_obj_t *image = ai_chat.ai_chat_text_view->ui.preview_image;
    lv_obj_t *image_emoji = ai_chat.ai_chat_text_view->ui.image_emoji;
    lv_obj_t *gif_emoji = ai_chat.ai_chat_text_view->ui.gif_emoji;
    lv_obj_t *emoji = ai_chat.ai_chat_text_view->ui.label_emoji;
    if (img_dsc != NULL) {
      lv_gif_set_src(gif_emoji, img_dsc);
      lv_obj_clear_flag(gif_emoji, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(image_emoji, LV_OBJ_FLAG_HIDDEN);
      if (emoji != NULL && image != NULL) {
        lv_obj_add_flag(emoji, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(image, LV_OBJ_FLAG_HIDDEN);
      }
      lv_obj_refr_size(gif_emoji);
      int gif_height;
      gif_height = lv_obj_get_height(gif_emoji);
      lv_obj_t *label = ai_chat.ai_chat_text_view->ui.label;
      lv_obj_t *floating_label = ai_chat.ai_chat_text_view->ui.floating_label;
      if (gif_height >=
              LV_VER_RES -
                  4 * (lv_obj_get_style_text_font(label, 0)->line_height) &&
          lv_obj_has_flag(floating_label, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_remove_flag(floating_label, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(label, LV_OBJ_FLAG_HIDDEN);
      } else if (gif_height <
                     LV_VER_RES - 4 * (lv_obj_get_style_text_font(label, 0)
                                           ->line_height) &&
                 lv_obj_has_flag(label, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_add_flag(floating_label, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(label, LV_OBJ_FLAG_HIDDEN);
      }
    } else {
      lv_obj_add_flag(gif_emoji, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(image_emoji, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(image, LV_OBJ_FLAG_HIDDEN);
      if (emoji != NULL) {
        lv_obj_clear_flag(emoji, LV_OBJ_FLAG_HIDDEN);
      }
    }
  }
}

void ai_chat_text_set_preview_image(const lv_img_dsc_t *img_dsc) {
  if (ai_chat.ai_chat_text_view != NULL &&
      ai_chat.ai_chat_text_view->ui.preview_image != NULL &&
      ai_chat.ai_chat_text_view->ui.label_emoji != NULL &&
      ai_chat.ai_chat_text_view->ui.image_emoji != NULL &&
      ai_chat.ai_chat_text_view->ui.gif_emoji != NULL) {
    lv_obj_t *image = ai_chat.ai_chat_text_view->ui.preview_image;
    lv_obj_t *image_emoji = ai_chat.ai_chat_text_view->ui.image_emoji;
    lv_obj_t *gif_emoji = ai_chat.ai_chat_text_view->ui.gif_emoji;
    lv_obj_t *emoji = ai_chat.ai_chat_text_view->ui.label_emoji;
    if (img_dsc != NULL) {
      // zoom factor 0.5
      lv_image_set_scale(image, 128 * LV_HOR_RES / img_dsc->header.w);
      // 设置图片源并显示预览图片
      lv_image_set_src(image, img_dsc);
      lv_obj_clear_flag(image, LV_OBJ_FLAG_HIDDEN);
      // 隐藏emotion_label_
      if (emoji != NULL && image != NULL) {
        lv_obj_add_flag(emoji, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(image_emoji, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(gif_emoji, LV_OBJ_FLAG_HIDDEN);
      }
    } else {
      // 隐藏预览图片并显示emotion_label_
      lv_obj_add_flag(gif_emoji, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(image_emoji, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(image, LV_OBJ_FLAG_HIDDEN);
      if (emoji != NULL) {
        lv_obj_clear_flag(emoji, LV_OBJ_FLAG_HIDDEN);
      }
    }
  }
}

void ai_chat_refresh_style() {
  ai_chat_text_view_t *view = ai_chat.ai_chat_text_view;
  if (view == NULL) {
    return;
  }

  lv_obj_t *cont = view->ui.cont;
  if (cont == NULL) {
    return;
  }

  // 更新背景图片
  const lv_image_dsc_t *background_image_dsc =
      system_get_chat_background_image();
  if (background_image_dsc != NULL) {
    if (view->ui.background_image != NULL && view->ui.background_gif != NULL) {
      if (system_get_chat_background_image_is_gif()) {
        lv_gif_set_src(view->ui.background_gif, background_image_dsc);
        lv_obj_remove_flag(view->ui.background_gif, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(view->ui.background_image, LV_OBJ_FLAG_HIDDEN);
        PM_LOG_INFO("is gif");
      } else {
        lv_image_set_src(view->ui.background_image, background_image_dsc);
        lv_obj_remove_flag(view->ui.background_image, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(view->ui.background_gif, LV_OBJ_FLAG_HIDDEN);
        PM_LOG_INFO("is image");
      }
    }
    // 如果有背景图的话，中间容器的背景要设为透明
    lv_obj_set_style_bg_opa(view->ui.cont_center, LV_OPA_0, 0);
  } else {
    // 如果没有图片/gif,则两个都隐藏
    if (view->ui.background_image != NULL && view->ui.background_gif != NULL) {
      lv_obj_add_flag(view->ui.background_image, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(view->ui.background_gif, LV_OBJ_FLAG_HIDDEN);
    }
    // 如果没有背景图的话，中间容器的背景要设为不透明
    lv_obj_set_style_bg_opa(view->ui.cont_center, LV_OPA_MAX, 0);
  }

  // 更新背景颜色
  lv_obj_set_style_bg_color(view->ui.cont_center,
                            system_get_chat_background_color(), 0);

  // 更新字体颜色
  lv_obj_set_style_text_color(view->ui.label, system_get_text_color(), 0);
}