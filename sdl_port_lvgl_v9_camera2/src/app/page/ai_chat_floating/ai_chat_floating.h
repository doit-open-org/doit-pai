#ifndef __AI_CHAT_FLOATING_H_
#define __AI_CHAT_FLOATING_H_

#include "lvgl.h"

void ai_chat_floating_open();
void ai_chat_floating_close();

void ai_chat_floating_open_with_chat_text(const char* text);

bool ai_chat_floating_is_open();

void ai_chat_floating_set_emoji(const char *emoji);
void ai_chat_floating_set_chat_text(const char *text);
void ai_chat_floating_set_user_text(const char *text);
void ai_chat_floating_set_preview_image(const lv_img_dsc_t* image);

#endif