#ifndef __MUSIC_H__
#define __MUSIC_H__

#include "../../utils/page_manager/inc/page_manager.h"
#include "music_view.h"

typedef struct {
  const char *name;
  page_vtable_t *page_param;
  music_view_t *music_view;
} music_t;

page_vtable_t *music_create(const char *name);
void music_page_refresh_theme(void);

#endif
