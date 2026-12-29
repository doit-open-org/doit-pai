#ifndef __VIRTUAL_PET_VIEW_STATE_H__
#define __VIRTUAL_PET_VIEW_STATE_H__

#include "virtual_pet_view.h"

virtual_pet_emotion_t vp_state_calculate_emotion(virtual_pet_view_t *view);
void vp_state_update_health_state(virtual_pet_view_t *view);
void vp_state_apply_decay(virtual_pet_view_t *view);
void vp_state_trigger_random_event(virtual_pet_view_t *view);

#endif
