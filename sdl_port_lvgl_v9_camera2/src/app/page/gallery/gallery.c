#include "gallery.h"
#include "../../app_i18n.h"
#include "../../system.h"
#include "../ai_chat_floating/ai_chat_floating.h"
#include "../app_floating_menu/app_floating_menu.h"
#include "../dialog_yes_no/dialog_yes_no.h"
#include "../page.h"
#include "../statusbar/statusbar.h"
#include "../toast/toast.h"
#include "../volume_bar/volume_bar.h"
#include "gallery_model.h"
#include "gallery_view.h"
#include <src/core/lv_obj_style.h>
#include <src/core/lv_obj_tree.h>
#include <src/misc/lv_anim.h>
#include <src/misc/lv_anim_timeline.h>
#include <src/misc/lv_timer.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static gallery_t gallery;

static void delete_picture() {
  // 删除当前图片
  const char *next_picture_name = system_delete_current_picture_and_get_next();
  if (next_picture_name != NULL) { // 还有图片
    if (gallery.gallery_view->ui.image) {
      lv_obj_delete(gallery.gallery_view->ui.image);
    }
    gallery.gallery_view->ui.image = system_create_picture(
        gallery.gallery_view->ui.image_cont, next_picture_name);
    int index = system_get_current_picture_index() + 1;
    int total = system_get_picture_list_count();
    if (gallery.gallery_view->ui.index_label) {
      lv_label_set_text_fmt(gallery.gallery_view->ui.index_label, "%d/%d",
                            index, total);
      gallery_view_show_index_label_with_timer(gallery.gallery_view);
    }
  } else { // 没有图片了
    if (gallery.gallery_view->ui.index_label) {
      lv_obj_del(gallery.gallery_view->ui.index_label);
      gallery.gallery_view->ui.index_label = NULL;
    }
    if (gallery.gallery_view->ui.image) {
      lv_obj_del(gallery.gallery_view->ui.image);
      gallery.gallery_view->ui.image = NULL;
    }
    if (gallery.gallery_view->ui.no_picture_label == NULL) {
      gallery.gallery_view->ui.no_picture_label =
          lv_label_create(gallery.gallery_view->ui.top_cont);
    }
    lv_label_set_text(gallery.gallery_view->ui.no_picture_label,
                      app_i18n_text(APP_I18N_GALLERY_NO_PICTURE));
    lv_obj_align(gallery.gallery_view->ui.no_picture_label, LV_ALIGN_CENTER, 0,
                 0);
    toast_open(2000, app_i18n_text(APP_I18N_GALLERY_DELETED_LAST));
  }
}

static void dialog_cb(dialog_yes_no_result_t result, void *user_data) {
  if (result == DIALOG_YES_NO_RESULT_YES) {
    PM_LOG_INFO("User selected YES");
    delete_picture();
  } else {
    PM_LOG_INFO("User selected NO");
  }
}

static void switch_to_previous_image() {
  if (system_has_pictures()) {
    const char *prev_picture = system_get_prev_picture();
    if (prev_picture != NULL) {
      if (gallery.gallery_view->ui.image) {
        lv_obj_delete(gallery.gallery_view->ui.image);
      }
      gallery.gallery_view->ui.image = system_create_picture(
          gallery.gallery_view->ui.image_cont, prev_picture);
      int index = system_get_current_picture_index() + 1;
      int total = system_get_picture_list_count();
      if (total > 0 && gallery.gallery_view->ui.index_label) {
        lv_label_set_text_fmt(gallery.gallery_view->ui.index_label, "%d/%d",
                              index, total);
        gallery_view_show_index_label_with_timer(gallery.gallery_view);
      }
    } else {
      toast_open(2000, app_i18n_text(APP_I18N_GALLERY_NO_PREVIOUS));
    }
  } else {
    toast_open(2000, app_i18n_text(APP_I18N_GALLERY_NOT_FOUND));
  }
}

static void switch_to_next_image() {
  if (system_has_pictures()) {
    const char *next_picture = system_get_next_picture();
    if (next_picture != NULL) {
      if (gallery.gallery_view->ui.image) {
        lv_obj_delete(gallery.gallery_view->ui.image);
      }
      gallery.gallery_view->ui.image = system_create_picture(
          gallery.gallery_view->ui.image_cont, next_picture);
      int index = system_get_current_picture_index() + 1;
      int total = system_get_picture_list_count();
      if (total > 0 && gallery.gallery_view->ui.index_label) {
        lv_label_set_text_fmt(gallery.gallery_view->ui.index_label, "%d/%d",
                              index, total);
        gallery_view_show_index_label_with_timer(gallery.gallery_view);
      }
    } else {
      toast_open(2000, app_i18n_text(APP_I18N_GALLERY_NO_NEXT));
    }
  } else {
    toast_open(2000, app_i18n_text(APP_I18N_GALLERY_NOT_FOUND));
  }
}

/* ↓↓↓按键事件回调 */
static key_event_cb_t key_cbs;
static void key_any_cb(key_btn_event_t e) {}
static void key_up_cb(key_btn_event_t e) {
  key_any_cb(e);
  gallery_view_t *view = gallery.gallery_view;
  if (!view) {
    return;
  }
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    if (view->menu_visible) {
      gallery_view_menu_next(view, -1);
    } else {
      PM_LOG_INFO("up click");
      switch_to_previous_image();
    }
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
  gallery_view_t *view = gallery.gallery_view;
  if (!view) {
    return;
  }
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    if (view->menu_visible) {
      gallery_view_menu_next(view, 1);
    } else {
      PM_LOG_INFO("down click");
      switch_to_next_image();
    }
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
  gallery_view_t *view = gallery.gallery_view;
  if (!view) {
    return;
  }
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    if (view->menu_visible) {
      gallery_view_menu_next(view, -1);
    } else {
      PM_LOG_INFO("left click");
      switch_to_previous_image();
    }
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
  gallery_view_t *view = gallery.gallery_view;
  if (!view) {
    return;
  }
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    if (view->menu_visible) {
      gallery_view_menu_next(view, 1);
    } else {
      PM_LOG_INFO("right click");
      switch_to_next_image();
    }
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
  gallery_view_t *view = gallery.gallery_view;
  if (!view) {
    return;
  }
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    if (view->menu_visible) {
      int action = gallery_view_menu_confirm(view);
      if (system_has_pictures()) {
        switch (action) {
        case 0:
          gallery_view_hide_menu(view);
          break;
        case 1:
          dialog_yes_no_open(app_i18n_text(APP_I18N_GALLERY_DELETE_TITLE),
                             app_i18n_text(APP_I18N_GALLERY_DELETE_MESSAGE),
                             dialog_cb, NULL);
          break;
        case 2:
          page_back();
          break;

        default:
          break;
        }
      } else {
        switch (action) {
        case 0:
          gallery_view_hide_menu(view);
          break;
        case 1:
          page_back();
          break;

        default:
          break;
        }
      }
    } else {
      gallery_view_show_menu(view);
    }
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("onoff double click");
    // if (view->menu_visible) {
    //   gallery_view_hide_menu(view);
    // } else if (system_has_pictures()) {
    //   dialog_yes_no_open("提示", "是否删除这张图片？", dialog_cb, NULL);
    // }
    break;
  case KEY_BTN_EVENT_LONG_PRESS:
    break;
  default:
    break;
  }
}
static void key_take_cb(key_btn_event_t e) {
  key_any_cb(e);
  gallery_view_t *view = gallery.gallery_view;
  if (!view) {
    return;
  }
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    PM_LOG_INFO("take click");
    // system_explain_current_picture();
    // if (system_get_ai_chat_state() == AI_CHAT_STATE_IDLE &&
    //     ai_chat_floating_is_open() == false) {
    if (view->menu_visible) {
      int action = gallery_view_menu_confirm(view);
      if (system_has_pictures()) {
        switch (action) {
        case 0:
          gallery_view_hide_menu(view);
          break;
        case 1:
          dialog_yes_no_open(app_i18n_text(APP_I18N_GALLERY_DELETE_TITLE),
                             app_i18n_text(APP_I18N_GALLERY_DELETE_MESSAGE),
                             dialog_cb, NULL);
          break;
        case 2:
          page_back();
          break;

        default:
          break;
        }
      } else {
        switch (action) {
        case 0:
          gallery_view_hide_menu(view);
          break;
        case 1:
          page_back();
          break;

        default:
          break;
        }
      }
    } else {
      ai_chat_floating_open_with_chat_text(
          "现在你可以向我提问，比如：现在这张照片是什么？");
      system_toggle_ai_chat_mode();
    }

    // }

    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("take double click");
    page_back();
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
  gallery.gallery_view = gallery_view_create(self->root);
  gallery.gallery_model = gallery_model_init();
  statusbar_appear(false);
  printf("加载:page:%p,view%p\n", self, gallery.gallery_view);
}

/* Page load complete */
static void on_view_did_load(page_base_t *self) {}

/* Page will be displayed soon  */
static void on_view_will_appear(page_base_t *self) {
  if (system_get_ai_chat_state() == AI_CHAT_STATE_LISTENING ||
      system_get_ai_chat_state() == AI_CHAT_STATE_SPEAKING) {
    ai_chat_floating_open();
  }
}

/* The page is displayed  */
static void on_view_did_appear(page_base_t *self) { key_event_init(); };

/* Page is about to disappear */
static void on_view_will_disappear(page_base_t *self) { key_event_deinit(); }

/* Page disappeared complete  */
static void on_view_did_disappear(page_base_t *self) {}

/* Page uninstall complete  */
static void on_view_did_unload(page_base_t *self) {
  gallery_model_deinit(gallery.gallery_model);
  gallery_view_delete(gallery.gallery_view);
  gallery.gallery_view = NULL;
  printf("卸载:page:%p,view%p\n", self, gallery.gallery_view);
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

page_vtable_t *gallery_create(const char *name) {
  gallery.page_param = &page_param;
  gallery.name = name;

  return &page_param;
}

bool gallery_jump_to_photo_by_index(uint32_t index) {
  system_update_picture_list();
  if (system_has_pictures() == false) {
    return false;
  }
  int count = system_get_picture_list_count();
  if (index >= count) {
    return false;
  }
  if (gallery.gallery_view->ui.image) {
    lv_obj_delete(gallery.gallery_view->ui.image);
  }
  gallery.gallery_view->ui.image = system_create_picture_by_index(
      gallery.gallery_view->ui.image_cont, index);
  int total = system_get_picture_list_count();
  if (gallery.gallery_view->ui.index_label) {
    lv_label_set_text_fmt(gallery.gallery_view->ui.index_label, "%d/%d",
                          index + 1, total);
    gallery_view_show_index_label_with_timer(gallery.gallery_view);
  }
  return true;
}
