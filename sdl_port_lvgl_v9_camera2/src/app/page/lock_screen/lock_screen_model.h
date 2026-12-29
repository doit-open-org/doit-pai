#ifndef __LOCK_SCREEN_MODEL_H__
#define __LOCK_SCREEN_MODEL_H__

#include "stdbool.h"
#include "../../utils/page_manager/inc/page_manager.h"

typedef struct lock_screen_model_t {
} lock_screen_model_t;

lock_screen_model_t* lock_screen_model_init();
void lock_screen_model_deinit(lock_screen_model_t *self);

#endif