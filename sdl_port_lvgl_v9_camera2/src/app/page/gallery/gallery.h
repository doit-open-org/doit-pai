#ifndef __GALLERY_H__
#define __GALLERY_H__

#include "../../utils/page_manager/inc/page_manager.h"
#include "gallery_model.h"
#include "gallery_view.h"

typedef struct {
  const char *name;
  page_vtable_t *page_param;
  gallery_page_model_t *gallery_model;
  gallery_view_t *gallery_view;
} gallery_t;

page_vtable_t *gallery_create(const char *name);

bool gallery_jump_to_photo_by_index(uint32_t index);

#endif
