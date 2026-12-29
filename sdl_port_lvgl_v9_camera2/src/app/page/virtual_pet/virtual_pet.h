#ifndef __VIRTUAL_PET_H__
#define __VIRTUAL_PET_H__

#include "../../utils/page_manager/inc/page_manager.h"
#include "virtual_pet_view.h"

typedef struct {
  const char *name;
  page_vtable_t *page_param;
  virtual_pet_view_t *view;
} virtual_pet_t;

page_vtable_t *virtual_pet_create(const char *name);

#endif
