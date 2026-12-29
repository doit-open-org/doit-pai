#include "music.h"
#include "../../app_i18n.h"
#include "../../system.h"
#include "../page.h"
#include "../statusbar/statusbar.h"
#include "../toast/toast.h"
#include "../volume_bar/volume_bar.h"
#include "music_view.h"
#include <src/core/lv_obj_event.h>
#include <src/core/lv_obj_style.h>
#include <src/misc/lv_anim.h>
#include <src/misc/lv_anim_timeline.h>
#include <src/misc/lv_event.h>
#include <src/misc/lv_timer.h>
#include <src/misc/lv_types.h>
#include <stdio.h>

static music_t music;

void music_page_refresh_theme(void) {
  if (music.music_view != NULL) {
    music_view_refresh_theme(music.music_view);
  }
}

/* ↓↓↓按键事件回调 */
static key_event_cb_t key_cbs;
static void key_any_cb(key_btn_event_t e) {}
static void key_up_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    PM_LOG_INFO("up press down");
    if (music.music_view != NULL) {
      if (music.music_view->view_mode == MUSIC_VIEW_MODE_PLAYER) {
        // music_view_start_volume_adjust(music.music_view, 1);
      } else if (music.music_view->view_mode == MUSIC_VIEW_MODE_MENU) {
        // music_view_menu_up(music.music_view);
      } else if (music.music_view->view_mode == MUSIC_VIEW_MODE_LIST) {
        music_view_list_up(music.music_view);
      }
    }
    break;
  case KEY_BTN_EVENT_PRESS_UP:
    PM_LOG_INFO("up press up");
    if (music.music_view != NULL) {
      if (music.music_view->view_mode == MUSIC_VIEW_MODE_PLAYER) {
        music_view_stop_volume_adjust(music.music_view);
      } else if (music.music_view->view_mode == MUSIC_VIEW_MODE_LIST) {
        music_view_stop_list_nav(music.music_view);
      }
    }
    break;
  case KEY_BTN_EVENT_CLICK:
    PM_LOG_INFO("up click");
    if (music.music_view != NULL) {
      PM_LOG_INFO("view_mode:%d", music.music_view->view_mode);
      if (music.music_view->view_mode == MUSIC_VIEW_MODE_PLAYER) {
        if (system_get_device_type() == SYSTEM_DEVICE_TYPE_GEN_5) {
          music.music_view->focus--;
          if ((int)(music.music_view->focus) < 0) {
            music.music_view->focus = MUSIC_FOCUS_COUNT - 1;
          }
          music_view_update_focus(music.music_view);
        } else if (system_get_device_type() == SYSTEM_DEVICE_TYPE_CAM_1) {
          volume_bar_volume_up();
        }
      } else if (music.music_view->view_mode == MUSIC_VIEW_MODE_MENU) {
        music_view_menu_up(music.music_view);
      }
    }
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("up double click");
    if (music.music_view != NULL) {
      if (music.music_view->view_mode == MUSIC_VIEW_MODE_PLAYER) {
        volume_bar_volume_up();
      }
    }
    break;
  case KEY_BTN_EVENT_LONG_PRESS:
    PM_LOG_INFO("up long press");
    if (music.music_view != NULL) {
      if (music.music_view->view_mode == MUSIC_VIEW_MODE_PLAYER) {
        music_view_start_volume_adjust(music.music_view, 1);
      } else if (music.music_view->view_mode == MUSIC_VIEW_MODE_LIST) {
        music_view_start_list_nav(music.music_view, -1);
      }
    }
    break;
  default:
    break;
  }
}
static void key_down_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    PM_LOG_INFO("down press down");
    if (music.music_view != NULL) {
      if (music.music_view->view_mode == MUSIC_VIEW_MODE_PLAYER) {
        // music_view_start_volume_adjust(music.music_view, -1);
      } else if (music.music_view->view_mode == MUSIC_VIEW_MODE_MENU) {
        // music_view_menu_down(music.music_view);
      } else if (music.music_view->view_mode == MUSIC_VIEW_MODE_LIST) {
        music_view_list_down(music.music_view);
      }
    }
    break;
  case KEY_BTN_EVENT_PRESS_UP:
    PM_LOG_INFO("down press up");
    if (music.music_view != NULL) {
      if (music.music_view->view_mode == MUSIC_VIEW_MODE_PLAYER) {
        music_view_stop_volume_adjust(music.music_view);
      } else if (music.music_view->view_mode == MUSIC_VIEW_MODE_LIST) {
        music_view_stop_list_nav(music.music_view);
      }
    }
    break;
  case KEY_BTN_EVENT_CLICK:
    PM_LOG_INFO("down click");
    if (music.music_view != NULL) {
      if (music.music_view->view_mode == MUSIC_VIEW_MODE_PLAYER) {
        if (system_get_device_type() == SYSTEM_DEVICE_TYPE_GEN_5) {
          music.music_view->focus++;
          if (music.music_view->focus >= MUSIC_FOCUS_COUNT) {
            music.music_view->focus = 0;
          }
          music_view_update_focus(music.music_view);
        } else if (system_get_device_type() == SYSTEM_DEVICE_TYPE_CAM_1) {
          volume_bar_volume_down();
        }
      } else if (music.music_view->view_mode == MUSIC_VIEW_MODE_MENU) {
        music_view_menu_down(music.music_view);
      }
    }
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("down double click");
    if (music.music_view != NULL) {
      if (music.music_view->view_mode == MUSIC_VIEW_MODE_PLAYER) {
        volume_bar_volume_down();
      }
    }
    break;
  case KEY_BTN_EVENT_LONG_PRESS:
    PM_LOG_INFO("down long press");
    if (music.music_view != NULL) {
      if (music.music_view->view_mode == MUSIC_VIEW_MODE_PLAYER) {
        music_view_start_volume_adjust(music.music_view, -1);
      } else if (music.music_view->view_mode == MUSIC_VIEW_MODE_LIST) {
        music_view_start_list_nav(music.music_view, 1);
      }
    }
    break;
  default:
    break;
  }
}
static void key_left_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    PM_LOG_INFO("left click");
    if (music.music_view != NULL) {
      if (music.music_view->view_mode == MUSIC_VIEW_MODE_LIST) {
        // page_back();
        music_view_close_list(music.music_view);
      }
      if (music.music_view->view_mode == MUSIC_VIEW_MODE_PLAYER) {
        if (system_get_device_type() == SYSTEM_DEVICE_TYPE_CAM_1) {
          music.music_view->focus--;
          if ((int)(music.music_view->focus) < 0) {
            music.music_view->focus = MUSIC_FOCUS_COUNT - 1;
          }
          music_view_update_focus(music.music_view);
        }
      }
    }
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("left double click");
    break;
  default:
    break;
  }
}
static void key_right_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    PM_LOG_INFO("right click");
    if (music.music_view != NULL) {
      if (music.music_view->view_mode == MUSIC_VIEW_MODE_PLAYER) {
        if (system_get_device_type() == SYSTEM_DEVICE_TYPE_CAM_1) {
          music.music_view->focus++;
          if (music.music_view->focus >= MUSIC_FOCUS_COUNT) {
            music.music_view->focus = 0;
          }
          music_view_update_focus(music.music_view);
        }
      }
    }
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("right double click");
    break;
  default:
    break;
  }
}
static void key_onoff_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    PM_LOG_INFO("onoff click");
    if (music.music_view != NULL) {
      if (music.music_view->view_mode == MUSIC_VIEW_MODE_PLAYER) {
        music_view_open_menu(music.music_view);
      } else if (music.music_view->view_mode == MUSIC_VIEW_MODE_MENU) {
        // music_view_close_menu(music.music_view);
        music_view_menu_select(music.music_view);
        switch (music.music_view->selected_menu_item) {
        case MENU_ITEM_BACK:
          music_view_close_menu(music.music_view);
          break;
        case MENU_ITEM_LIST:
          music_view_open_list(music.music_view);
          break;
        case MENU_ITEM_EXIT:
          page_back();
          break;
        default:
          break;
        }
      } else if (music.music_view->view_mode == MUSIC_VIEW_MODE_LIST) {
        music_view_list_select(music.music_view);
        // page_back();
      }
    }
    break;
  case KEY_BTN_EVENT_LONG_PRESS:
    PM_LOG_INFO("onoff long press");
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("onoff double click");
    // page_back();
    if (music.music_view == NULL) {
      break;
    }
    if (music.music_view->view_mode == MUSIC_VIEW_MODE_LIST) {
      music_view_close_list(music.music_view);
    }
    break;
  default:
    break;
  }
}
static void key_take_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    PM_LOG_INFO("take click");
    if (music.music_view != NULL) {
      if (music.music_view->view_mode == MUSIC_VIEW_MODE_PLAYER) {
        switch (music.music_view->focus) {
        case MUSIC_FOCUS_PLAY:
          if (system_music_is_playing()) {
            system_music_pause();
          } else if (system_music_is_paused()) {
            system_music_resume();
          } else {
            system_music_play();
          }
          break;
        case MUSIC_FOCUS_PREV:
          system_music_play_prev();
          // system_music_play();
          break;
        case MUSIC_FOCUS_NEXT:
          system_music_play_next();
          // system_music_play();
          break;
        case MUSIC_FOCUS_MODE: {
          music_play_mode_t current_mode = system_music_get_play_mode();
          music_play_mode_t next_mode;

          switch (current_mode) {
          case MUSIC_MODE_NONE:
            next_mode = MUSIC_MODE_REPEAT_ALL;
            break;
          case MUSIC_MODE_REPEAT_ALL:
            next_mode = MUSIC_MODE_REPEAT_ONE;
            break;
          case MUSIC_MODE_REPEAT_ONE:
            next_mode = MUSIC_MODE_SHUFFLE;
            break;
          case MUSIC_MODE_SHUFFLE:
            next_mode = MUSIC_MODE_NONE;
            break;
          default:
            next_mode = MUSIC_MODE_NONE;
            break;
          }

          system_music_set_play_mode(next_mode);
          break;
        }
        default:
          break;
        }
      } else if (music.music_view->view_mode == MUSIC_VIEW_MODE_MENU) {
        music_view_menu_select(music.music_view);
        switch (music.music_view->selected_menu_item) {
        case MENU_ITEM_BACK:
          music_view_close_menu(music.music_view);
          break;
        case MENU_ITEM_LIST:
          music_view_open_list(music.music_view);
          break;
        case MENU_ITEM_EXIT:
          page_back();
          break;
        default:
          break;
        }
      } else if (music.music_view->view_mode == MUSIC_VIEW_MODE_LIST) {
        music_view_list_select(music.music_view);
      }
    }
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("take double click");
    // page_back();
    break;
  default:
    break;
  }
}
static void key_event_init() {
  key_cbs.key_up_cb = key_up_cb;
  key_cbs.key_down_cb = key_down_cb;
  key_cbs.key_left_cb = key_left_cb;
  key_cbs.key_right_cb = key_right_cb;
  key_cbs.key_onoff_cb = key_onoff_cb;
  key_cbs.key_take_cb = key_take_cb;
  page_set_key_event_cb_normal(&key_cbs);
}
static void key_event_deinit() { page_set_key_event_cb_normal(NULL); }
/* ↑↑↑按键事件回调 */

static void on_custom_attr_config(page_base_t *self) {
  page_set_custom_cache_enable(self, false);
  page_set_custom_load_anim_type(self, LOAD_ANIM_NONE, 0,
                                 lv_anim_path_step);
}

/* Page load */
static void on_view_load(page_base_t *self) {
  // system_update_music_list();
  music.music_view = music_view_create(self->root);
  statusbar_appear(true);
  // lv_obj_fade_in(music.music_view->ui.cont, 0, 500);
}

/* Page load complete */
static void on_view_did_load(page_base_t *self) {}

/* Page will be displayed soon  */
static void on_view_will_appear(page_base_t *self) {}

/* The page is displayed  */
static void on_view_did_appear(page_base_t *self) {
  key_event_init();
  if (system_get_device_type() == SYSTEM_DEVICE_TYPE_GEN_5) {
    toast_open(2000, app_i18n_text(APP_I18N_MUSIC_TOAST_VOLUME_GEN5));
  }
  system_set_ai_chat_state(AI_CHAT_STATE_GAME_MODE);
};

/* Page is about to disappear */
static void on_view_will_disappear(page_base_t *self) {
  // lv_anim_timeline_start(music.music_view->ui.anim_timeline);
  key_event_deinit();
}

/* Page disappeared complete  */
static void on_view_did_disappear(page_base_t *self) {
  system_set_ai_chat_state(AI_CHAT_STATE_IDLE);
}

/* Page uninstall complete  */
static void on_view_did_unload(page_base_t *self) {
  music_view_delete(music.music_view);
}

static page_vtable_t page_param = {
    .on_custom_attr_config = on_custom_attr_config,
    .on_view_load = on_view_load,
    .on_view_did_load = on_view_did_load,
    .on_view_will_appear = on_view_will_appear,
    .on_view_did_appear = on_view_did_appear,
    .on_view_will_disappear = on_view_will_disappear,
    .on_view_did_disappear = on_view_did_disappear,
    .on_view_did_unload = on_view_did_unload,
};

page_vtable_t *music_create(const char *name) {
  music.page_param = &page_param;
  music.name = name;

  return &page_param;
}
