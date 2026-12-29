#ifndef __blufi_configuration_H__
#define __blufi_configuration_H__

#include "../../utils/page_manager/inc/page_manager.h"
#include "blufi_configuration_view.h"

typedef struct {
  const char *name;
  page_vtable_t *page_param;
  blufi_configuration_view_t *blufi_configuration_view;
} blufi_configuration_t;

page_vtable_t *blufi_configuration_create(const char *name);
void blufi_configuration_set_text(const char* text);
void blufi_configuration_set_text_fmt(const char* text, ...);

#endif
