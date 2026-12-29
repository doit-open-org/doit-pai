#ifndef __VIRTUAL_PET_VIEW_SCENE_H__
#define __VIRTUAL_PET_VIEW_SCENE_H__

#include "virtual_pet_view.h"

typedef enum {
  SLIME_SCENE_MEADOW = 0,
  SLIME_SCENE_SUNSET,
  SLIME_SCENE_NIGHT,
  SLIME_SCENE_RAIN,
  SLIME_SCENE_FOREST,
  SLIME_SCENE_BEACH,
  SLIME_SCENE_ROOM_DAY,
  SLIME_SCENE_ROOM_NIGHT,
} slime_scene_kind_t;

#define SLIME_SCENE_OVERRIDE_AUTO (-1)

bool vp_scene_kind_valid(int scene);
const char *vp_scene_name(int scene);
int vp_scene_effective_kind(const virtual_pet_view_t *view);
const char *vp_scene_override_name(const virtual_pet_view_t *view);
void vp_scene_cycle_override(virtual_pet_view_t *view);

#endif
