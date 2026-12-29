#ifndef __GALLERY_MODEL_H__
#define __GALLERY_MODEL_H__

#include "stdbool.h"
#include "../../utils/page_manager/inc/page_manager.h"

typedef struct {
} gallery_page_model_t;

gallery_page_model_t* gallery_model_init();
void gallery_model_deinit(gallery_page_model_t *self);

#endif