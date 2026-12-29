#ifndef __CAMERA_MODEL_H__
#define __CAMERA_MODEL_H__

#include "stdbool.h"
#include "../../utils/page_manager/inc/page_manager.h"

typedef struct {
} camera_page_model_t;

camera_page_model_t* camera_model_init();
void camera_model_deinit(camera_page_model_t *self);

#endif