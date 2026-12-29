#ifndef __LOCK_SCREEN_H__
#define __LOCK_SCREEN_H__

#include "../../utils/page_manager/inc/page_manager.h"
#include "lock_screen_model.h"
#include "lock_screen_view.h"

typedef struct {
  const char *name;
  page_vtable_t *page_param;
  lock_screen_model_t *lock_screen_model;
  lock_screen_view_t *lock_screen_view;
} lock_screen_t;

page_vtable_t *lock_screen_create(const char *name);

#endif
