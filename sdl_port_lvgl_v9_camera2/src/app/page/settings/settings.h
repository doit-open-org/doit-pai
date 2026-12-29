#ifndef __SETTINGS_H__
#define __SETTINGS_H__

#include "../../utils/page_manager/inc/page_manager.h"
#include "settings_view.h"

typedef struct {
  const char *name;
  page_vtable_t *page_param;
  settings_view_t *settings_view;
} settings_t;

page_vtable_t *settings_create(const char *name);
void settings_page_refresh_theme(void);

#endif
