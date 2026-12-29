#ifndef __MASTERMIND_H__
#define __MASTERMIND_H__

#include "../../utils/page_manager/inc/page_manager.h"
#include "mastermind_view.h"

typedef struct {
  const char *name;
  page_vtable_t *page_param;
  mastermind_view_t *view;
} mastermind_t;

page_vtable_t *mastermind_create(const char *name);

#endif
