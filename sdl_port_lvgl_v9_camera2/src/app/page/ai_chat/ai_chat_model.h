#ifndef __AI_CHAT_MODEL_H__
#define __AI_CHAT_MODEL_H__

#include "../../utils/page_manager/inc/page_manager.h"
#include "stdbool.h"

typedef struct ai_chat_model_t {
} ai_chat_model_t;

ai_chat_model_t *ai_chat_model_init();
void ai_chat_model_deinit(ai_chat_model_t *self);

#endif
