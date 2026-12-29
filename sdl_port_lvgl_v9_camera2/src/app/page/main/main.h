#ifndef __MAIN_H__
#define __MAIN_H__

#include "../../utils/page_manager/inc/page_manager.h"
#include "main_model.h"
#include "main_view.h"
#include "main_config.h"

typedef struct {
  const char *name;
  page_vtable_t *page_param;
  main_model_t *main_model;
  main_view_t *main_view;
} main_t;

page_vtable_t *main_create(const char *name);

#endif
