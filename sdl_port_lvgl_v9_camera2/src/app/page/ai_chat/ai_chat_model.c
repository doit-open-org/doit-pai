#include "ai_chat_model.h"

#include "stdbool.h"

#include "../statusbar/statusbar.h"
#include <stdlib.h>

ai_chat_model_t *ai_chat_model_init() {
  return (ai_chat_model_t *)calloc(1, sizeof(ai_chat_model_t));
}

void ai_chat_model_deinit(ai_chat_model_t *self) { free(self); }