// flappy_bird.h
#ifndef __FLAPPY_BIRD_H__
#define __FLAPPY_BIRD_H__

#include "../../utils/page_manager/inc/page_manager.h"
#include "flappy_bird_view.h"

typedef struct {
  const char *name;
  page_vtable_t *page_param;
  flappy_bird_view_t *flappy_bird_view;
} flappy_bird_t;

page_vtable_t *flappy_bird_create(const char *name);

#endif