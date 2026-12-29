#ifndef __JUMPING_H__
#define __JUMPING_H__

#include "../../utils/page_manager/inc/page_manager.h"
#include "jumping_view.h"

typedef struct {
  const char *name;
  page_vtable_t *page_param;
  jumping_view_t *view;
} jumping_t;

page_vtable_t *jumping_create(const char *name);

#endif
