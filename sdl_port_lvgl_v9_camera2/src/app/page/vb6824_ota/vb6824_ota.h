#ifndef __VB6824_OTA_H__
#define __VB6824_OTA_H__

#include "../../utils/page_manager/inc/page_manager.h"
#include "vb6824_ota_view.h"

typedef struct {
  const char *name;
  page_vtable_t *page_param;
  vb6824_ota_view_t *vb6824_ota_view;
} vb6824_ota_t;

page_vtable_t *vb6824_ota_create(const char *name);

#endif
