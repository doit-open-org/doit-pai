#include "virtual_pet_view_render.h"
#include <stdlib.h>

static int vp_render_clamp_int(int value, int min, int max) {
  if (value < min) {
    return min;
  }
  if (value > max) {
    return max;
  }
  return value;
}

static uint32_t vp_render_rng_next(virtual_pet_view_t *view) {
  view->rng_state = view->rng_state * 1664525u + 1013904223u;
  return view->rng_state;
}

static int vp_render_rng_range(virtual_pet_view_t *view, int min, int max) {
  if (max <= min) {
    return min;
  }
  return min + (int)(vp_render_rng_next(view) % (uint32_t)(max - min + 1));
}

static bool vp_render_rng_percent(virtual_pet_view_t *view, int percent) {
  return vp_render_rng_range(view, 1, 100) <= percent;
}

static int vp_render_wrap_mod(int value, int mod) {
  if (mod <= 0) {
    return 0;
  }
  int out = value % mod;
  if (out < 0) {
    out += mod;
  }
  return out;
}

static int vp_render_slime_stage_scale(int stage_idx) {
  static const int k_scale_by_stage[3] = {2, 2, 2};
  int idx = vp_render_clamp_int(stage_idx, 0, 2);
  return k_scale_by_stage[idx];
}

static int vp_render_slime_stage_walk_limit(int stage_idx) {
  int scale = vp_render_slime_stage_scale(stage_idx);
  int sprite_w = SLIME_PIXEL_W * scale;
  int room = (SLIME_CANVAS_W - sprite_w) / 2 - 1;
  return vp_render_clamp_int(room, 0, 20);
}

void vp_render_update_walk_intent(virtual_pet_view_t *view) {
  if (!view) {
    return;
  }

  int stage_idx = vp_render_clamp_int((int)view->growth_stage, 0, 2);
  int walk_limit = vp_render_slime_stage_walk_limit(stage_idx);

  view->walk_x = vp_render_clamp_int(view->walk_x, -walk_limit, walk_limit);
  view->walk_target_x =
      vp_render_clamp_int(view->walk_target_x, -walk_limit, walk_limit);

  bool can_walk = !view->is_sleeping && !view->is_sick &&
                  view->health_state == VIRTUAL_PET_HEALTH_HEALTHY &&
                  view->action_anim_ticks <= 0 && !view->game_over;
  if (!can_walk) {
    view->walk_target_x = view->walk_x;
    return;
  }

  if (view->walk_target_x != view->walk_x) {
    return;
  }

  if (view->walk_pause_ticks > 0) {
    view->walk_pause_ticks--;
    return;
  }

  if (!vp_render_rng_percent(view, 26)) {
    return;
  }

  int target = vp_render_rng_range(view, -walk_limit, walk_limit);
  if (abs(target - view->walk_x) < 3) {
    target = (target >= view->walk_x) ? walk_limit : -walk_limit;
  }

  view->walk_target_x = target;
  view->walk_dir = (view->walk_target_x >= view->walk_x) ? 1 : -1;
  view->facing_right = (view->walk_dir >= 0);
}

void vp_render_update_walk_motion(virtual_pet_view_t *view,
                                  const slime_anim_sequence_t *seq) {
  if (!view || !seq || seq->walk_mode == 0) {
    return;
  }

  if (view->walk_target_x == view->walk_x) {
    return;
  }

  int diff = view->walk_target_x - view->walk_x;
  int step = seq->walk_mode >= 2 ? 2 : 1;
  step = vp_render_clamp_int(abs(diff), 0, step);
  if (step <= 0) {
    return;
  }

  if (diff > 0) {
    view->walk_x += step;
    view->walk_dir = 1;
    view->facing_right = true;
  } else {
    view->walk_x -= step;
    view->walk_dir = -1;
    view->facing_right = false;
  }

  if (view->walk_x == view->walk_target_x) {
    view->walk_pause_ticks = vp_render_rng_range(view, 10, 24);
  }
}

int vp_render_bob_offset(const virtual_pet_view_t *view, int bob_mode) {
  if (!view || bob_mode == 0) {
    return 0;
  }

  static const int mild_wave[] = {0, -1, 0, 0};
  static const int active_wave[] = {0, -2, -1, 0, 1, 0};

  if (bob_mode == 2) {
    int idx = vp_render_wrap_mod(view->anim_seq_index * 2 + view->anim_frame_tick,
                                 (int)(sizeof(active_wave) / sizeof(active_wave[0])));
    return active_wave[idx];
  }

  int idx = vp_render_wrap_mod(view->anim_seq_index,
                               (int)(sizeof(mild_wave) / sizeof(mild_wave[0])));
  return mild_wave[idx];
}
