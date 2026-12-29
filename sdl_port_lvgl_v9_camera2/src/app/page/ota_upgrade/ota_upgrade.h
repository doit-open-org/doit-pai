#ifndef __OTA_UPGRADE_H__
#define __OTA_UPGRADE_H__

#include "../../utils/page_manager/inc/page_manager.h"
#include "ota_upgrade_view.h"

typedef struct {
  const char *name;
  page_vtable_t *page_param;
  ota_upgrade_view_t *ota_upgrade_view;
} ota_upgrade_t;

page_vtable_t *ota_upgrade_create(const char *name);
void ota_upgrade_set_msg_fmt(const char *msg, ...);
void ota_upgrade_update_progress(uint8_t progress);

#endif
