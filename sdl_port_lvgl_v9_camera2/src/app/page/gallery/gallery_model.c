#include "gallery_model.h"

#include "stdbool.h"

#include "../statusbar/statusbar.h"
#include <stdlib.h>

gallery_page_model_t *gallery_model_init() {
  return (gallery_page_model_t *)calloc(1, sizeof(gallery_page_model_t));
}

void gallery_model_deinit(gallery_page_model_t *self) { free(self); }