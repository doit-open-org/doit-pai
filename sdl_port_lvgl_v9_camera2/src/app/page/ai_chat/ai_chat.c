#include "ai_chat.h"
#include "../../resource/resource_pool.h"
#include "../../system.h"
#include "../ai_chat_floating/ai_chat_floating.h"
#include "../app_floating_menu/app_floating_menu.h"
#include "../page.h"
#include "../statusbar/statusbar.h"
#include "../toast/toast.h"
#include "../volume_bar/volume_bar.h"
#include "ai_chat_model.h"
#include "ai_chat_view.h"
#include "lv_vpg.h"
#include <src/core/lv_obj_style.h>
#include <src/display/lv_display.h>
#include <src/misc/lv_anim.h>
#include <src/misc/lv_anim_timeline.h>
#include <src/misc/lv_timer.h>
#include <src/widgets/image/lv_image.h>
#include <src/widgets/label/lv_label.h>
#include <stdio.h>
#include <string.h>

static ai_chat_t ai_chat;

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
    // const char *last_page = page_get_last_name();
    // if (last_page == NULL || strcmp(last_page, "startup")) {
    //   toast_open(2000, "当前页面已经是最上层页面");
    // } else {
    //   page_back();
    // }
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
    // if (page_last_has_name("ai_chat_text")) {
    //   page_pop_until("ai_chat_text");
    // } else {
    //   page_start("ai_chat_text");
    // }
    // const char *last_page = page_get_last_name();
    // if (last_page == NULL || strcmp(last_page, "startup")==0) {
    //   toast_open(2000, "当前页面已经是最上层页面");
    // } else {
    //   page_back();
    // }
    // 打开相机
    if(page_last_has_name("camera")){
      page_pop_until("camera");
    }else{
      page_start("camera");
    }
    break;
  case KEY_BTN_EVENT_LONG_PRESS:
    PM_LOG_INFO("take long press");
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
  ai_chat.ai_chat_view = ai_chat_view_create(self->root);
  ai_chat.ai_chat_model = ai_chat_model_init();
  statusbar_appear(false);
  PM_LOG_ERROR("load--------------------------");
  // lv_obj_fade_in(ai_chat.ai_chat_view->ui.cont, 0, 500);
  printf("对话页，加载:page:%p,view%p\n", self, ai_chat.ai_chat_view);
}

/* Page load complete */
static void on_view_did_load(page_base_t *self) {}

/* Page will be displayed soon  */
static void on_view_will_appear(page_base_t *self) {
  if (ai_chat_floating_is_open()) {
    ai_chat_floating_close();
  }
}

/* The page is displayed  */
static void on_view_did_appear(page_base_t *self) {
  if (ai_chat.ai_chat_view->update_timer) {
    lv_timer_resume(ai_chat.ai_chat_view->update_timer);
  }
  key_event_init();
};

/* Page is about to disappear */
static void on_view_will_disappear(page_base_t *self) {
  // lv_anim_timeline_start(ai_chat.ai_chat_view->ui.anim_timeline);
  if (ai_chat.ai_chat_view->update_timer) {
    lv_timer_pause(ai_chat.ai_chat_view->update_timer);
  }
  key_event_deinit();
  system_set_ai_chat_mode_idle();
  // 没在播放的话才清除文字
  if (system_music_is_playing() == false) {
    statusbar_set_left_text("");
  }
}

/* Page disappeared complete  */
static void on_view_did_disappear(page_base_t *self) {
  if (system_get_ai_chat_state() == AI_CHAT_STATE_SPEAKING ||
      system_get_ai_chat_state() == AI_CHAT_STATE_LISTENING) {
    // ai_chat_floating_open();
  }
}

/* Page uninstall complete  */
static void on_view_did_unload(page_base_t *self) {
  ai_chat_model_deinit(ai_chat.ai_chat_model);
  ai_chat_view_delete(ai_chat.ai_chat_view);
  ai_chat.ai_chat_view = NULL;
  ai_chat.ai_chat_model = NULL;
  PM_LOG_INFO("unload--------------------------");
  printf("对话页，卸载:page:%p,view%p\n", self, ai_chat.ai_chat_view);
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

page_vtable_t *ai_chat_create(const char *name) {
  ai_chat.page_param = &page_param;
  ai_chat.name = name;

  return &page_param;
}

void ai_chat_set_chat_text(const char *text) {
  if (ai_chat.ai_chat_view != NULL && ai_chat.ai_chat_view->ui.label != NULL) {
    lv_label_set_text(ai_chat.ai_chat_view->ui.label, text);
  }
}
void ai_chat_set_emoji(const char *emoji) {
  // if (ai_chat.ai_chat_view != NULL && ai_chat.ai_chat_view->ui.face != NULL)
  // {
  //   lv_obj_t *face = ai_chat.ai_chat_view->ui.face;
  //   if (strcmp(emoji, "happy") == 0 || strcmp(emoji, "laughing") == 0 ||
  //       strcmp(emoji, "funny") == 0 || strcmp(emoji, "loving") == 0 ||
  //       strcmp(emoji, "confident") == 0 || strcmp(emoji, "winking") == 0 ||
  //       strcmp(emoji, "delicious") == 0 || strcmp(emoji, "kissy") == 0 ||
  //       strcmp(emoji, "silly") == 0) {
  //     lv_vpg_set_src(face, resource_pool_get_image("vpg_happy"));
  //   } else if (strcmp(emoji, "sad") == 0 || strcmp(emoji, "crying") == 0) {
  //     lv_vpg_set_src(face, resource_pool_get_image("vpg_sad"));
  //   } else if (strcmp(emoji, "angry") == 0) {
  //     lv_vpg_set_src(face, resource_pool_get_image("vpg_angry"));
  //   } else if (strcmp(emoji, "surprised") == 0 ||
  //              strcmp(emoji, "shocked") == 0) {
  //     lv_vpg_set_src(face, resource_pool_get_image("vpg_surprised"));
  //   } else {
  //     lv_vpg_set_src(face, resource_pool_get_image("vpg_neutral"));
  //   }
  // }

  // if (ai_chat.ai_chat_view != NULL && ai_chat.ai_chat_view->ui.face != NULL) {
  //   lv_obj_t *face = ai_chat.ai_chat_view->ui.face;
  //   if (strcmp(emoji, "happy") == 0 || strcmp(emoji, "laughing") == 0 ||
  //       strcmp(emoji, "funny") == 0 || strcmp(emoji, "loving") == 0 ||
  //       strcmp(emoji, "winking") == 0 || strcmp(emoji, "delicious") == 0 ||
  //       strcmp(emoji, "kissy") == 0 || strcmp(emoji, "cool") == 0) {
  //     lv_vpg_set_src(face, resource_pool_get_image("vpg_pink_girl_happy"));
  //   } else if (strcmp(emoji, "sad") == 0 || strcmp(emoji, "crying") == 0 ||
  //              strcmp(emoji, "sleepy") == 0) {
  //     lv_vpg_set_src(face, resource_pool_get_image("vpg_pink_girl_sad"));
  //   } else if (strcmp(emoji, "angry") == 0) {
  //     lv_vpg_set_src(face, resource_pool_get_image("vpg_pink_girl_angry"));
  //   } else if (strcmp(emoji, "surprised") == 0 ||
  //              strcmp(emoji, "shocked") == 0) {
  //     lv_vpg_set_src(face, resource_pool_get_image("vpg_pink_girl_surprised"));
  //   } else if (strcmp(emoji, "embarrassed") == 0 ||
  //              strcmp(emoji, "thinking") == 0 || strcmp(emoji, "silly") == 0 ||
  //              strcmp(emoji, "confused") == 0) {
  //     lv_vpg_set_src(face, resource_pool_get_image("vpg_pink_girl_think"));
  //   } else {
  //     lv_vpg_set_src(face, resource_pool_get_image("vpg_pink_girl_neutral"));
  //   }
  // }

    if (ai_chat.ai_chat_view != NULL && ai_chat.ai_chat_view->ui.face != NULL) {
    lv_obj_t *face = ai_chat.ai_chat_view->ui.face;
    if (strcmp(emoji, "happy") == 0 || strcmp(emoji, "laughing") == 0 ||
        strcmp(emoji, "funny") == 0 || strcmp(emoji, "loving") == 0 ||
        strcmp(emoji, "winking") == 0 || strcmp(emoji, "delicious") == 0 ||
        strcmp(emoji, "kissy") == 0 || strcmp(emoji, "cool") == 0) {
      lv_vpg_set_src(face, resource_pool_get_image("vpg_lxh_happy"));
    } else if (strcmp(emoji, "sad") == 0 || strcmp(emoji, "crying") == 0 ||
               strcmp(emoji, "sleepy") == 0) {
      lv_vpg_set_src(face, resource_pool_get_image("vpg_lxh_sad"));
    } else if (strcmp(emoji, "angry") == 0) {
      lv_vpg_set_src(face, resource_pool_get_image("vpg_lxh_angry"));
    } else if (strcmp(emoji, "surprised") == 0 ||
               strcmp(emoji, "shocked") == 0) {
      lv_vpg_set_src(face, resource_pool_get_image("vpg_lxh_shocked"));
    } else if (strcmp(emoji, "embarrassed") == 0 ||
               strcmp(emoji, "thinking") == 0 || strcmp(emoji, "silly") == 0 ||
               strcmp(emoji, "confused") == 0) {
      lv_vpg_set_src(face, resource_pool_get_image("vpg_lxh_think"));
    } else {
      lv_vpg_set_src(face, resource_pool_get_image("vpg_lxh_neutral"));
    }
  }
}
void ai_chat_set_preview_image(const lv_img_dsc_t *img_dsc) {
  if (ai_chat.ai_chat_view != NULL &&
      ai_chat.ai_chat_view->ui.preview_image != NULL &&
      ai_chat.ai_chat_view->ui.face != NULL) {
    lv_obj_t *image = ai_chat.ai_chat_view->ui.preview_image;
    lv_obj_t *emoji = ai_chat.ai_chat_view->ui.face;
    if (img_dsc != NULL) {
      // zoom factor 0.5
      lv_image_set_scale(image, 128 * LV_HOR_RES / img_dsc->header.w);
      // 设置图片源并显示预览图片
      lv_image_set_src(image, img_dsc);
      lv_obj_clear_flag(image, LV_OBJ_FLAG_HIDDEN);
      // 隐藏emotion_label_
      if (emoji != NULL) {
        lv_obj_add_flag(emoji, LV_OBJ_FLAG_HIDDEN);
      }
    } else {
      // 隐藏预览图片并显示emotion_label_
      lv_obj_add_flag(image, LV_OBJ_FLAG_HIDDEN);
      if (emoji != NULL) {
        lv_obj_clear_flag(emoji, LV_OBJ_FLAG_HIDDEN);
      }
    }
  }
}
