#include "lock_screen_model.h"

#include "stdbool.h"

#include "../statusbar/statusbar.h"
#include <stdlib.h>

lock_screen_model_t *lock_screen_model_init() {
  return (lock_screen_model_t *)calloc(1, sizeof(lock_screen_model_t));
}

void lock_screen_model_deinit(lock_screen_model_t *self) { free(self); }