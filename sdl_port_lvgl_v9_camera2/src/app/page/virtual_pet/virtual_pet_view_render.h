#ifndef __VIRTUAL_PET_VIEW_RENDER_H__
#define __VIRTUAL_PET_VIEW_RENDER_H__

#include "slime_pixel_assets.h"
#include "virtual_pet_view.h"

void vp_render_update_walk_intent(virtual_pet_view_t *view);
void vp_render_update_walk_motion(virtual_pet_view_t *view,
                                  const slime_anim_sequence_t *seq);
int vp_render_bob_offset(const virtual_pet_view_t *view, int bob_mode);

#endif
