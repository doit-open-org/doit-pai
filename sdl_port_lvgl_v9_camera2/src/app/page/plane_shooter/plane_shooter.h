#ifndef __PLANE_SHOOTER_H__
#define __PLANE_SHOOTER_H__

#include "../../utils/page_manager/inc/page_manager.h"
#include "plane_shooter_view.h"

typedef struct {
  const char *name;
  page_vtable_t *page_param;
  plane_shooter_view_t *view;
} plane_shooter_t;

page_vtable_t *plane_shooter_create(const char *name);

#endif
