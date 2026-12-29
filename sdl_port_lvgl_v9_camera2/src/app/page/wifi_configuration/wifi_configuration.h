#ifndef __WIFI_CONFIGURATION_H__
#define __WIFI_CONFIGURATION_H__

#include "../../utils/page_manager/inc/page_manager.h"
#include "wifi_configuration_view.h"

typedef struct {
  const char *name;
  page_vtable_t *page_param;
  wifi_configuration_view_t *wifi_configuration_view;
} wifi_configuration_t;

page_vtable_t *wifi_configuration_create(const char *name);

#endif
