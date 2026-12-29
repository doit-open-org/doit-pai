#ifndef __TEST_MODE_H__
#define __TEST_MODE_H__

#include "../../utils/page_manager/inc/page_manager.h"
#include "test_mode_view.h"

typedef struct {
  const char *name;
  page_vtable_t *page_param;
  test_mode_view_t *test_mode_view;
} test_mode_t;

page_vtable_t *test_mode_create(const char *name);


#endif
