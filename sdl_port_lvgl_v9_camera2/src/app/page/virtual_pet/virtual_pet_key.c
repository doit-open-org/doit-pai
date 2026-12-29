#include "virtual_pet_key.h"
#include "../page.h"
#include "../../system.h"
#include <stdbool.h>

typedef enum {
  VP_KEY_SLOT_UP = 0,
  VP_KEY_SLOT_DOWN,
  VP_KEY_SLOT_LEFT,
  VP_KEY_SLOT_RIGHT,
  VP_KEY_SLOT_ONOFF,
  VP_KEY_SLOT_TAKE,
  VP_KEY_SLOT_COUNT,
} vp_key_slot_t;

static key_event_cb_t key_cbs;
static virtual_pet_view_t *s_view = NULL;
static uint32_t g_key_press_tick[VP_KEY_SLOT_COUNT];
static bool g_key_saw_press_down[VP_KEY_SLOT_COUNT];

static void key_any_cb(key_btn_event_t e) { (void)e; }

static bool should_handle_trigger_event(key_btn_event_t e, vp_key_slot_t slot) {
  const uint32_t k_click_dedupe_window_ms = 1200;
  const uint32_t k_state_stale_ms = 2500;

  if (slot < 0 || slot >= VP_KEY_SLOT_COUNT) {
    return false;
  }

  // Auto-recover stale state in case a platform emits an incomplete event sequence.
  if (g_key_saw_press_down[slot] &&
      lv_tick_elaps(g_key_press_tick[slot]) > k_state_stale_ms) {
    g_key_saw_press_down[slot] = false;
  }

  if (e == KEY_BTN_EVENT_PRESS_DOWN) {
    g_key_saw_press_down[slot] = true;
    g_key_press_tick[slot] = lv_tick_get();
    return true;
  }

  if (e == KEY_BTN_EVENT_CLICK) {
    // Some ports emit PRESS_DOWN + CLICK for one physical key press.
    // Keep CLICK fallback for ports that only emit CLICK, and suppress duplicates.
    if (g_key_saw_press_down[slot] &&
        lv_tick_elaps(g_key_press_tick[slot]) < k_click_dedupe_window_ms) {
      g_key_saw_press_down[slot] = false;
      return false;
    }
    g_key_saw_press_down[slot] = false;
    return true;
  }

  if (e == KEY_BTN_EVENT_LONG_PRESS || e == KEY_BTN_EVENT_DOUBLE_CLICK) {
    g_key_saw_press_down[slot] = false;
  }

  return false;
}

static void key_up_cb(key_btn_event_t e) {
  key_any_cb(e);
  virtual_pet_view_t *view = s_view;
  if (!view) {
    return;
  }

  if (view->game_over) {
    if (should_handle_trigger_event(e, VP_KEY_SLOT_UP)) {
      virtual_pet_view_start_game(view);
    }
    return;
  }

  if (should_handle_trigger_event(e, VP_KEY_SLOT_UP)) {
    virtual_pet_view_next_action(view, -1);
  }
}

static void key_down_cb(key_btn_event_t e) {
  key_any_cb(e);
  virtual_pet_view_t *view = s_view;
  if (!view) {
    return;
  }

  if (view->game_over) {
    if (should_handle_trigger_event(e, VP_KEY_SLOT_DOWN)) {
      virtual_pet_view_start_game(view);
    }
    return;
  }

  if (should_handle_trigger_event(e, VP_KEY_SLOT_DOWN)) {
    virtual_pet_view_next_action(view, 1);
  }
}

static void key_left_cb(key_btn_event_t e) {
  key_any_cb(e);
  virtual_pet_view_t *view = s_view;
  if (!view) {
    return;
  }

  if (view->game_over) {
    if (should_handle_trigger_event(e, VP_KEY_SLOT_LEFT)) {
      virtual_pet_view_start_game(view);
    }
    return;
  }

  if (should_handle_trigger_event(e, VP_KEY_SLOT_LEFT)) {
    virtual_pet_view_next_action(view, -1);
  }
}

static void key_right_cb(key_btn_event_t e) {
  key_any_cb(e);
  virtual_pet_view_t *view = s_view;
  if (!view) {
    return;
  }

  if (view->game_over) {
    if (should_handle_trigger_event(e, VP_KEY_SLOT_RIGHT)) {
      virtual_pet_view_start_game(view);
    }
    return;
  }

  if (should_handle_trigger_event(e, VP_KEY_SLOT_RIGHT)) {
    virtual_pet_view_next_action(view, 1);
  }
}

static void key_onoff_cb(key_btn_event_t e) {
  key_any_cb(e);
  virtual_pet_view_t *view = s_view;
  if (!view) {
    return;
  }

  if (view->game_over) {
    if (should_handle_trigger_event(e, VP_KEY_SLOT_ONOFF)) {
      page_back();
    }
    return;
  }

  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
  case KEY_BTN_EVENT_CLICK:
    if (!should_handle_trigger_event(e, VP_KEY_SLOT_ONOFF)) {
      break;
    }
    virtual_pet_view_toggle_status_page(view);
    break;
  case KEY_BTN_EVENT_LONG_PRESS:
    (void)should_handle_trigger_event(e, VP_KEY_SLOT_ONOFF);
    page_back();
    break;
  default:
    break;
  }
}

static void key_take_cb(key_btn_event_t e) {
  key_any_cb(e);
  virtual_pet_view_t *view = s_view;
  if (!view) {
    return;
  }

  if (view->game_over) {
    if (should_handle_trigger_event(e, VP_KEY_SLOT_TAKE)) {
      virtual_pet_view_start_game(view);
    }
    return;
  }

  if (should_handle_trigger_event(e, VP_KEY_SLOT_TAKE)) {
    virtual_pet_view_execute_action(view, view->selected_action);
  }
}

void virtual_pet_key_bind_view(virtual_pet_view_t *view) { s_view = view; }

void virtual_pet_key_event_init(void) {
  key_cbs.key_up_cb = key_up_cb;
  key_cbs.key_down_cb = key_down_cb;
  key_cbs.key_left_cb = key_left_cb;
  key_cbs.key_right_cb = key_right_cb;
  key_cbs.key_onoff_cb = key_onoff_cb;
  key_cbs.key_take_cb = key_take_cb;
  page_set_key_event_cb_normal(&key_cbs);
}

void virtual_pet_key_event_deinit(void) {
  page_set_key_event_cb_normal(NULL);
  for (int i = 0; i < VP_KEY_SLOT_COUNT; ++i) {
    g_key_press_tick[i] = 0;
    g_key_saw_press_down[i] = false;
  }
}
