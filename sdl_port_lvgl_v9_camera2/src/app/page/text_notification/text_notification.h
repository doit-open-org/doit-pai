#ifndef __text_notification_H__
#define __text_notification_H__

#include "../../utils/page_manager/inc/page_manager.h"
#include "text_notification_view.h"

typedef struct {
  const char *name;
  page_vtable_t *page_param;
  text_notification_view_t *text_notification_view;
} text_notification_t;

page_vtable_t *text_notification_create(const char *name);
void text_notification_set_text(const char* text);
void text_notification_set_text_fmt(const char* text, ...);

#endif
