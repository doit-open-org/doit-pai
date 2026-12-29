#ifndef __SNAKE_H__
#define __SNAKE_H__

#include "../../utils/page_manager/inc/page_manager.h"
#include "snake_view.h"

typedef struct {
  const char *name;
  page_vtable_t *page_param;
  snake_view_t *snake_view;
} snake_t;

page_vtable_t *snake_create(const char *name);

#endif