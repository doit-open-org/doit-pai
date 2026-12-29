// app_floating_menu.h
#ifndef APP_FLOATING_MENU_H
#define APP_FLOATING_MENU_H

#include "lvgl.h"
#include <stdbool.h>

// 函数声明
void app_floating_menu_open();
void app_floating_menu_close(void);
bool app_floating_menu_is_open(void);

#endif // APP_FLOATING_MENU_H