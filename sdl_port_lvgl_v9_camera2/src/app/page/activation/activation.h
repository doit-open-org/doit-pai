#ifndef __ACTIVATION_H__
#define __ACTIVATION_H__

#include "../../utils/page_manager/inc/page_manager.h"
#include "activation_view.h"

typedef struct {
  const char *name;
  page_vtable_t *page_param;
  activation_view_t *activation_view;
} activation_t;

page_vtable_t *activation_create(const char *name);

#endif
