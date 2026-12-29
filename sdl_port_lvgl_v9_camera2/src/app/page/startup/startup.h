#ifndef __STARTUP_H__
#define __STARTUP_H__

#include "../../utils/page_manager/inc/page_manager.h"
#include "startup_view.h"

#define STARTUP_DURATION 1500 // ms

typedef struct {
  const char *name;
  page_vtable_t *page_param;
  startup_view_t *startup_view;
} startup_t;

page_vtable_t *startup_create(const char *name);

#endif
