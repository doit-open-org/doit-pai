#ifndef __PAGE_H__
#define __PAGE_H__

#include <stdbool.h>
#include "../system.h"
void page_init(void);
void page_install(const char *name);
void page_start(const char *name);
void page_push_allow_multi(const char *name);
void page_back();
const char *page_get_current_name();
const char *page_get_last_name();
const char *page_get_last_last_name();
bool page_last_has_name(const char *name);
void page_pop_until(const char *name);

typedef void(*page_change_cb_t)(const char* last_page_name, const char* current_page_name, void* user_data);
void page_register_page_change_cb(page_change_cb_t cb, void *user_data);
void page_unregister_page_change_cb(page_change_cb_t cb);

// 设置当前页面按键点击事件回调
void page_set_key_event_cb_normal(key_event_cb_t* key_cbs);

// 设置对话框的按键点击事件回调
void page_set_key_event_cb_dialog(key_event_cb_t *key_cbs_dialog);

// 设置当前悬浮页面按键点击事件回调
void page_set_key_event_cb_floating(key_event_cb_t* key_cbs_floating);

// 设置悬浮侧边栏的点击事件回调
void page_set_key_event_cb_app_floating_menu(
    key_event_cb_t *key_cbs_app_floating_menu);

// 获取当前的点击事件回调(若有悬浮的事件，则返回悬浮的，否则返回普通的)
key_event_cb_t* page_get_key_event_cb();
#endif