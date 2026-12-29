// dialog_yes_no.h
#ifndef DIALOG_YES_NO_H
#define DIALOG_YES_NO_H

#include "lvgl.h"
#include <stdbool.h>

// 对话框结果枚举
typedef enum {
  DIALOG_YES_NO_RESULT_YES,
  DIALOG_YES_NO_RESULT_NO,
  DIALOG_YES_NO_RESULT_CLOSE,
} dialog_yes_no_result_t;

// 对话框回调函数类型
typedef void (*dialog_yes_no_cb_t)(dialog_yes_no_result_t result, void *user_data);

// 函数声明
void dialog_yes_no_open(const char *title, const char *message, dialog_yes_no_cb_t cb, void *user_data);
void dialog_yes_no_open_ex(const char *title, const char *message, const char *yes_text, const char *no_text, dialog_yes_no_cb_t cb, void *user_data);
void dialog_yes_no_close(void);
bool dialog_yes_no_is_open(void);

#endif // DIALOG_YES_NO_H