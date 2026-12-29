#ifndef __AI_CHAT_H__
#define __AI_CHAT_H__

#include "../../utils/page_manager/inc/page_manager.h"
#include "ai_chat_model.h"
#include "ai_chat_view.h"

typedef struct {
  const char *name;
  page_vtable_t *page_param;
  ai_chat_model_t *ai_chat_model;
  ai_chat_view_t *ai_chat_view;
} ai_chat_t;

page_vtable_t *ai_chat_create(const char *name);

void ai_chat_set_chat_text(const char *text);
void ai_chat_set_emoji(const char* emoji);
void ai_chat_set_preview_image(const lv_img_dsc_t* img_dsc);

#endif
