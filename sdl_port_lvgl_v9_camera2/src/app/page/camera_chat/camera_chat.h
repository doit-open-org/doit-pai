#ifndef __camera_chat_H__
#define __camera_chat_H__

#include "../../utils/page_manager/inc/page_manager.h"
#include "camera_chat_view.h"

typedef struct {
  const char *name;
  page_vtable_t *page_param;
  camera_chat_view_t *camera_chat_view;
} camera_chat_t;

page_vtable_t *camera_chat_create(const char *name);

// lv_obj_t* camera_chat_get_image_obj();

#endif
