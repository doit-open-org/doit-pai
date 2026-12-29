#ifndef __GNSS_VIEW_H__
#define __GNSS_VIEW_H__

#include "../../system.h"

typedef struct {
  lv_obj_t *cont;
  lv_obj_t *content;
  lv_timer_t *timer;
  bool enabled;
  unsigned int page_index;
} gnss_view_t;

gnss_view_t *gnss_view_create(lv_obj_t *root);
void gnss_view_delete(gnss_view_t *view);
void gnss_view_update(gnss_view_t *view);
void gnss_view_toggle_power(gnss_view_t *view);
void gnss_view_refresh(gnss_view_t *view);
void gnss_view_refresh_lbs(gnss_view_t *view);
void gnss_view_page_up(gnss_view_t *view);
void gnss_view_page_down(gnss_view_t *view);

#endif
