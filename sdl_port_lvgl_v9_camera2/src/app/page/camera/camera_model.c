#include "camera_model.h"

#include "stdbool.h"

#include "../statusbar/statusbar.h"
#include <stdlib.h>

camera_page_model_t *camera_model_init() {
  return (camera_page_model_t *)calloc(1, sizeof(camera_page_model_t));
}

void camera_model_deinit(camera_page_model_t *self) { free(self); }