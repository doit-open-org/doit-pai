#include "virtual_pet_view_state.h"
#include <stdarg.h>
#include <stdio.h>

#define STATUS_MSG_BUF 160

static int vp_state_clamp_int(int value, int min, int max) {
  if (value < min) {
    return min;
  }
  if (value > max) {
    return max;
  }
  return value;
}

static void vp_state_clamp_all_stats(virtual_pet_view_t *view) {
  if (!view) {
    return;
  }

  view->stats.hunger =
      vp_state_clamp_int(view->stats.hunger, VIRTUAL_PET_MIN_VALUE, VIRTUAL_PET_MAX_VALUE);
  view->stats.happiness = vp_state_clamp_int(
      view->stats.happiness, VIRTUAL_PET_MIN_VALUE, VIRTUAL_PET_MAX_VALUE);
  view->stats.fatigue = vp_state_clamp_int(view->stats.fatigue, VIRTUAL_PET_MIN_VALUE,
                                           VIRTUAL_PET_MAX_VALUE);
  view->stats.health =
      vp_state_clamp_int(view->stats.health, VIRTUAL_PET_MIN_VALUE, VIRTUAL_PET_MAX_VALUE);
  view->stats.cleanliness = vp_state_clamp_int(
      view->stats.cleanliness, VIRTUAL_PET_MIN_VALUE, VIRTUAL_PET_MAX_VALUE);
}

static void vp_state_set_status_message(virtual_pet_view_t *view, const char *fmt, ...) {
  if (!view || !view->ui.status_label || !fmt) {
    return;
  }

  char buf[STATUS_MSG_BUF];
  va_list args;
  va_start(args, fmt);
  vsnprintf(buf, sizeof(buf), fmt, args);
  va_end(args);
  lv_label_set_text(view->ui.status_label, buf);
}

static void vp_state_set_last_event(virtual_pet_view_t *view, const char *fmt, ...) {
  if (!view || !fmt) {
    return;
  }

  va_list args;
  va_start(args, fmt);
  vsnprintf(view->last_event, sizeof(view->last_event), fmt, args);
  va_end(args);
}

static uint32_t vp_state_rng_next(virtual_pet_view_t *view) {
  view->rng_state = view->rng_state * 1664525u + 1013904223u;
  return view->rng_state;
}

static int vp_state_rng_range(virtual_pet_view_t *view, int min, int max) {
  if (max <= min) {
    return min;
  }
  return min + (int)(vp_state_rng_next(view) % (uint32_t)(max - min + 1));
}

static bool vp_state_rng_percent(virtual_pet_view_t *view, int percent) {
  return vp_state_rng_range(view, 1, 100) <= percent;
}

virtual_pet_emotion_t vp_state_calculate_emotion(virtual_pet_view_t *view) {
  if (!view) {
    return VIRTUAL_PET_EMOTION_NEUTRAL;
  }

  if (view->game_won) {
    return VIRTUAL_PET_EMOTION_HAPPY;
  }
  if (view->game_over || view->health_state == VIRTUAL_PET_HEALTH_DEAD) {
    return VIRTUAL_PET_EMOTION_SAD;
  }
  if (view->is_sleeping) {
    return VIRTUAL_PET_EMOTION_NEUTRAL;
  }
  if (view->health_state == VIRTUAL_PET_HEALTH_CRITICAL) {
    return VIRTUAL_PET_EMOTION_SHOCKED;
  }
  if (view->health_state == VIRTUAL_PET_HEALTH_SICK) {
    return VIRTUAL_PET_EMOTION_THINKING;
  }
  if (view->stats.happiness > 75 && view->stats.hunger < 45 &&
      view->stats.cleanliness > 65) {
    return VIRTUAL_PET_EMOTION_HAPPY;
  }
  if (view->stats.happiness < 25) {
    return VIRTUAL_PET_EMOTION_ANGRY;
  }
  if (view->stats.hunger > 85 || view->stats.fatigue > 85) {
    return VIRTUAL_PET_EMOTION_SAD;
  }
  return VIRTUAL_PET_EMOTION_NEUTRAL;
}

void vp_state_update_health_state(virtual_pet_view_t *view) {
  if (!view) {
    return;
  }

  if (view->stats.health <= 0) {
    view->health_state = VIRTUAL_PET_HEALTH_DEAD;
    view->game_over = true;
    view->game_won = false;
    return;
  }

  if (view->stats.health < 25) {
    view->health_state = VIRTUAL_PET_HEALTH_CRITICAL;
    view->is_sick = true;
    return;
  }

  if (view->is_sick || view->stats.health < 55) {
    view->health_state = VIRTUAL_PET_HEALTH_SICK;
    return;
  }

  view->health_state = VIRTUAL_PET_HEALTH_HEALTHY;
  view->is_sick = false;
}

void vp_state_apply_decay(virtual_pet_view_t *view) {
  if (!view) {
    return;
  }

  if (view->is_sleeping) {
    view->stats.fatigue -= 18;
    view->stats.hunger += 7;
    view->stats.cleanliness -= 4;
    view->stats.health += 2;
  } else {
    view->stats.hunger += VIRTUAL_PET_DAILY_HUNGER_DECAY;
    view->stats.happiness -= VIRTUAL_PET_DAILY_HAPPINESS_DECAY;
    view->stats.fatigue += VIRTUAL_PET_DAILY_FATIGUE_INCREASE;
    view->stats.cleanliness -= VIRTUAL_PET_DAILY_CLEANLINESS_DECAY;
  }

  if (view->is_sick) {
    view->stats.health -= VIRTUAL_PET_DAILY_HEALTH_DECAY_IF_SICK;
  } else {
    if (view->stats.hunger > 80) {
      view->stats.health -= 6;
    }
    if (view->stats.cleanliness < 25) {
      view->stats.health -= 6;
    }
    if (view->stats.fatigue > 88) {
      view->stats.health -= 5;
    }
  }

  if (!view->is_sick &&
      (view->stats.hunger > 88 || view->stats.cleanliness < 20 ||
       view->stats.fatigue > 92) &&
      vp_state_rng_percent(view, 28)) {
    view->is_sick = true;
    vp_state_set_last_event(view, "天气变化，宠物有点不舒服了");
    vp_state_set_status_message(view, "突发状况：宠物生病了，记得治疗");
  }

  if (view->stats.cleanliness >= 80) {
    view->clean_streak_days++;
  } else {
    view->clean_streak_days = 0;
  }

  if (view->stats.happiness > 70 && view->stats.cleanliness > 70 &&
      view->stats.hunger < 55) {
    view->coins += 4 + view->level / 2;
    view->care_streak++;
  } else if (view->stats.hunger > 80 || view->stats.cleanliness < 25) {
    view->care_streak = 0;
  }

  vp_state_clamp_all_stats(view);
}

void vp_state_trigger_random_event(virtual_pet_view_t *view) {
  if (!view || !vp_state_rng_percent(view, 35)) {
    return;
  }

  int event_id = vp_state_rng_range(view, 0, 5);
  switch (event_id) {
  case 0:
    view->food_stock += 1;
    vp_state_set_last_event(view, "邻居送来了口粮");
    vp_state_set_status_message(view, "随机事件：口粮 +1");
    break;
  case 1:
    view->soap_stock += 1;
    vp_state_set_last_event(view, "拿到了新的皂液");
    vp_state_set_status_message(view, "随机事件：皂液 +1");
    break;
  case 2:
    view->coins += 8;
    vp_state_set_last_event(view, "宠物街头卖萌，收到金币打赏");
    vp_state_set_status_message(view, "随机事件：金币 +8");
    break;
  case 3:
    view->stats.cleanliness -= 10;
    view->stats.happiness += 6;
    vp_state_set_last_event(view, "宠物玩泥巴，开心但有点脏");
    vp_state_set_status_message(view, "随机事件：开心+6，清洁-10");
    break;
  case 4:
    view->stats.health += 8;
    vp_state_set_last_event(view, "休息质量很好，健康恢复");
    vp_state_set_status_message(view, "随机事件：健康 +8");
    break;
  case 5:
    view->medicine_stock += 1;
    vp_state_set_last_event(view, "社区义诊赠送药品");
    vp_state_set_status_message(view, "随机事件：药品 +1");
    break;
  default:
    break;
  }

  vp_state_clamp_all_stats(view);
}
