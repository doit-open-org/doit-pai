#ifndef __usb_msc_H__
#define __usb_msc_H__

#include "../../utils/page_manager/inc/page_manager.h"
#include "usb_msc_view.h"

typedef struct {
  const char *name;
  page_vtable_t *page_param;
  usb_msc_view_t *usb_msc_view;
} usb_msc_t;

page_vtable_t *usb_msc_create(const char *name);
// void usb_msc_set_text(const char* text);
// void usb_msc_set_text_fmt(const char* text, ...);

#endif
