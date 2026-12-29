#ifndef __TETRIS_H__
#define __TETRIS_H__

#include "../../utils/page_manager/inc/page_manager.h"
#include "tetris_view.h"

typedef struct {
  const char *name;
  page_vtable_t *page_param;
  tetris_view_t *view;
} tetris_t;

page_vtable_t *tetris_create(const char *name);

#endif
