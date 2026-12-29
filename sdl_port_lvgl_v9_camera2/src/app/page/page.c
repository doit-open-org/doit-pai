// 按键相关
#include "page.h"
#include "../app_config.h"
#include "../utils/page_manager/inc/page_manager.h"
#include "activation/activation.h"
#include "ai_chat/ai_chat.h"
#include "camera/camera.h"
#include "camera_chat/camera_chat.h"
#include "gallery/gallery.h"
#include "gnss/gnss.h"
#include "test_mode/test_mode.h"
#include "usb_msc/usb_msc.h"

// #include "lock_screen/lock_screen.h"
// #include "main/main.h"
#include "music/music.h"
#include "settings/settings.h"
#include "ai_chat_text/ai_chat_text.h"
#include "startup/startup.h"
#include "wifi_configuration/wifi_configuration.h"

#ifdef CONFIG_APP_ENABLE_GAMES
#include "flappy_bird/flappy_bird.h"
#include "jumping/jumping.h"
#include "mastermind/mastermind.h"
#include "plane_shooter/plane_shooter.h"
#include "brick_breaker/brick_breaker.h"
#include "virtual_pet/virtual_pet.h"
#include "tetris/tetris.h"
#endif

#include "blufi_configuration/blufi_configuration.h"
#include "text_notification/text_notification.h"
#include "vb6824_ota/vb6824_ota.h"
#include "ota_upgrade/ota_upgrade.h"
#include <stdio.h>
#include <string.h>

#define APP_CLASS_MATCH(NAME)                                                  \
  do {                                                                         \
    if (strcmp(name, #NAME) == 0) {                                            \
      return NAME##_create(name);                                              \
    }                                                                          \
  } while (0)

static const char *tag = "page";
static page_manager_t *g_manager = NULL;
static key_event_cb_t *g_key_cbs = NULL;
static key_event_cb_t *g_key_cbs_floating = NULL;
static key_event_cb_t *g_key_cbs_dialog = NULL;
static key_event_cb_t *g_key_cbs_app_floating_menu = NULL;

static page_change_cb_t *page_change_cb_list = NULL;
static void **page_change_cb_user_data_list = NULL;
static size_t page_change_cb_list_len = 0;

void page_init(void) {
  g_manager = page_manager_create();
  pm_set_global_load_anim_type(g_manager, LOAD_ANIM_OVER_TOP, 500,
                               lv_anim_path_ease_out);
}

void page_register_page_change_cb(page_change_cb_t cb, void *user_data) {
  page_change_cb_list_len++;
  page_change_cb_list = realloc(
      page_change_cb_list, page_change_cb_list_len * sizeof(page_change_cb_t));
  page_change_cb_user_data_list = realloc(
      page_change_cb_user_data_list, page_change_cb_list_len * sizeof(void *));
  page_change_cb_list[page_change_cb_list_len - 1] = cb;
  page_change_cb_user_data_list[page_change_cb_list_len - 1] = user_data;
}

void page_unregister_page_change_cb(page_change_cb_t cb) {
  for (size_t i = 0; i < page_change_cb_list_len; i++) {
    if (page_change_cb_list[i] == cb) {
      page_change_cb_list[i] = page_change_cb_list[page_change_cb_list_len - 1];
      page_change_cb_user_data_list[i] =
          page_change_cb_user_data_list[page_change_cb_list_len - 1];
      page_change_cb_list_len--;
      page_change_cb_list =
          realloc(page_change_cb_list,
                  page_change_cb_list_len * sizeof(page_change_cb_t));
      page_change_cb_user_data_list =
          realloc(page_change_cb_user_data_list,
                  page_change_cb_list_len * sizeof(void *));
      break;
    }
  }
}

static void _page_change_cb(const char *last_name, const char *current_name) {
  for (size_t i = 0; i < page_change_cb_list_len; i++) {
    page_change_cb_list[i](last_name, current_name,
                           page_change_cb_user_data_list[i]);
  }
}

// 这里绑定绑定页面字符串名称到实际的页面创建函数
page_vtable_t *_page_create(const char *name) {
  APP_CLASS_MATCH(startup);
  // APP_CLASS_MATCH(lock_screen);
  // APP_CLASS_MATCH(main);
  APP_CLASS_MATCH(ai_chat);
  APP_CLASS_MATCH(camera);
  APP_CLASS_MATCH(camera_chat);
  APP_CLASS_MATCH(music);
  APP_CLASS_MATCH(settings);
  APP_CLASS_MATCH(activation);
  APP_CLASS_MATCH(wifi_configuration);
  APP_CLASS_MATCH(gallery);
  APP_CLASS_MATCH(gnss);
  APP_CLASS_MATCH(ai_chat_text);
  APP_CLASS_MATCH(test_mode);
  APP_CLASS_MATCH(vb6824_ota);
  APP_CLASS_MATCH(ota_upgrade);
  APP_CLASS_MATCH(text_notification);
  APP_CLASS_MATCH(blufi_configuration);

#ifdef CONFIG_APP_ENABLE_GAMES
  APP_CLASS_MATCH(flappy_bird);
  APP_CLASS_MATCH(jumping);
  APP_CLASS_MATCH(plane_shooter);
  APP_CLASS_MATCH(mastermind);
  APP_CLASS_MATCH(brick_breaker);
//   APP_CLASS_MATCH(virtual_pet);
  APP_CLASS_MATCH(tetris);
#endif

  APP_CLASS_MATCH(usb_msc);
  return NULL;
}

void page_install(const char *name) {
  page_vtable_t *page = _page_create(name);
  if (page != NULL) {
    pm_install(g_manager, name, page);
  } else {
    printf("page not exist\n");
  }
}

void page_start(const char *name) {
  const char *current_name = page_get_current_name();
  _page_change_cb(current_name, name);
  pm_push(g_manager, name, NULL, false);
}

void page_push_allow_multi(const char *name) {
  const char *current_name = page_get_current_name();
  _page_change_cb(current_name, name);
  if (pm_is_in_stack(g_manager, name)) {
    pm_push(g_manager, name, NULL, true);
  } else {
    pm_push(g_manager, name, NULL, false);
  }
}

bool page_is_in_stack(const char *name) {
  return pm_is_in_stack(g_manager, name);
}

void page_back() {
  const char *current_name = page_get_current_name();
  const char *last_name = page_get_last_name();
  _page_change_cb(current_name, last_name);
  pm_pop(g_manager);
}

const char *page_get_current_name() {
  return pm_get_last_page_name_by_index(g_manager, 0);
}

const char *page_get_last_name() {
  return pm_get_last_page_name_by_index(g_manager, 1);
}

const char *page_get_last_last_name() {
  return pm_get_last_page_name_by_index(g_manager, 2);
}

// 查看页面栈，看是否已存在某页面
bool page_last_has_name(const char *name) {
  if (name == NULL) {
    return false;
  }
  for (int i = 0; i < g_manager->page_stack->len; i++) {
    const char *name_find = pm_get_last_page_name_by_index(g_manager, i);
    if (name_find != NULL && strcmp(name, name_find) == 0) {
      return true;
    }
  }
  return false;
}

void page_pop_until(const char *name) {
  const char *current_name = page_get_current_name();
  _page_change_cb(current_name, name);
  pm_pop_until(g_manager, name);
}

// 设置当前页面按键点击事件回调
void page_set_key_event_cb_normal(key_event_cb_t *key_cbs) {
  g_key_cbs = key_cbs;
}

// 设置当前悬浮页面按键点击事件回调
void page_set_key_event_cb_floating(key_event_cb_t *key_cbs_floating) {
  g_key_cbs_floating = key_cbs_floating;
}

// 设置对话框的按键点击事件回调
void page_set_key_event_cb_dialog(key_event_cb_t *key_cbs_dialog) {
  g_key_cbs_dialog = key_cbs_dialog;
}

// 设置悬浮侧边栏的点击事件回调
void page_set_key_event_cb_app_floating_menu(
    key_event_cb_t *key_cbs_app_floating_menu) {
  g_key_cbs_app_floating_menu = key_cbs_app_floating_menu;
}

// 获取当前的点击事件回调(若有悬浮的事件，则返回悬浮的，否则返回普通的)
key_event_cb_t *page_get_key_event_cb() {
  if (g_key_cbs_dialog != NULL) {
    return g_key_cbs_dialog;
  } else if (g_key_cbs_app_floating_menu != NULL) {
    return g_key_cbs_app_floating_menu;
  } else if (g_key_cbs_floating != NULL) {
    return g_key_cbs_floating;
  } else {
    return g_key_cbs;
  }
}
