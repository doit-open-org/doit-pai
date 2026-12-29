#ifndef __BRICK_BREAKER_H__
#define __BRICK_BREAKER_H__

#include "../../utils/page_manager/inc/page_manager.h"
#include "brick_breaker_view.h"

typedef struct {
  const char *name;
  page_vtable_t *page_param;
  brick_breaker_view_t *view;
} brick_breaker_t;

page_vtable_t *brick_breaker_create(const char *name);

#endif
