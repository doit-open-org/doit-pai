#include "virtual_pet_view_scene.h"

static int vp_scene_wrap_mod(int value, int mod) {
  if (mod <= 0) {
    return 0;
  }
  int out = value % mod;
  if (out < 0) {
    out += mod;
  }
  return out;
}

static slime_scene_kind_t vp_scene_pick_kind(const virtual_pet_view_t *view) {
  if (!view) {
    return SLIME_SCENE_MEADOW;
  }

  if (view->game_over || view->health_state == VIRTUAL_PET_HEALTH_CRITICAL ||
      view->is_sick) {
    return SLIME_SCENE_RAIN;
  }
  if (view->is_sleeping) {
    return SLIME_SCENE_NIGHT;
  }
  if (view->game_won) {
    return SLIME_SCENE_SUNSET;
  }

  int cycle = vp_scene_wrap_mod(view->current_day + view->anim_tick / 240, 16);
  if (cycle <= 5) {
    return SLIME_SCENE_MEADOW;
  }
  if (cycle <= 7) {
    return SLIME_SCENE_FOREST;
  }
  if (cycle <= 10) {
    return SLIME_SCENE_SUNSET;
  }
  if (cycle == 11) {
    return SLIME_SCENE_BEACH;
  }
  return SLIME_SCENE_NIGHT;
}

bool vp_scene_kind_valid(int scene) {
  return scene >= SLIME_SCENE_MEADOW && scene <= SLIME_SCENE_ROOM_NIGHT;
}

const char *vp_scene_name(int scene) {
  switch ((slime_scene_kind_t)scene) {
  case SLIME_SCENE_MEADOW:
    return "草地白天";
  case SLIME_SCENE_SUNSET:
    return "橙色黄昏";
  case SLIME_SCENE_NIGHT:
    return "夜空星野";
  case SLIME_SCENE_RAIN:
    return "细雨天气";
  case SLIME_SCENE_FOREST:
    return "森林溪谷";
  case SLIME_SCENE_BEACH:
    return "海边沙滩";
  case SLIME_SCENE_ROOM_DAY:
    return "室内日间";
  case SLIME_SCENE_ROOM_NIGHT:
    return "室内夜灯";
  default:
    return "未知场景";
  }
}

int vp_scene_effective_kind(const virtual_pet_view_t *view) {
  if (!view) {
    return SLIME_SCENE_MEADOW;
  }
  if (vp_scene_kind_valid(view->scene_override)) {
    return view->scene_override;
  }
  return (int)vp_scene_pick_kind(view);
}

const char *vp_scene_override_name(const virtual_pet_view_t *view) {
  if (!view) {
    return "自动";
  }
  if (!vp_scene_kind_valid(view->scene_override)) {
    return "自动";
  }
  return vp_scene_name(view->scene_override);
}

void vp_scene_cycle_override(virtual_pet_view_t *view) {
  if (!view) {
    return;
  }

  if (!vp_scene_kind_valid(view->scene_override)) {
    view->scene_override = SLIME_SCENE_MEADOW;
    return;
  }

  int next = view->scene_override + 1;
  if (next > SLIME_SCENE_ROOM_NIGHT) {
    view->scene_override = SLIME_SCENE_OVERRIDE_AUTO;
  } else {
    view->scene_override = next;
  }
}
