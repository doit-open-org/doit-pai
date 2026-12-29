#ifndef __CAMERA_H__
#define __CAMERA_H__

#include "../../utils/page_manager/inc/page_manager.h"
#include "camera_model.h"
#include "camera_view.h"

typedef struct {
  const char *name;
  page_vtable_t *page_param;
  camera_page_model_t *camera_model;
  camera_view_t *camera_view;
  lv_timer_t *sleep_timer;
  uint32_t last_activity_tick;
  bool is_sleeping;
} camera_t;

page_vtable_t *camera_create(const char *name);

// lv_obj_t* camera_get_image_obj();

#endif
