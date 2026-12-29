#include "music_view.h"

#include "../../app_i18n.h"
#include "../../resource/font/font_awesome_symbols.h"
#include "../../resource/resource_pool.h"
#include "../../system.h"
#include "../statusbar/statusbar.h"
#include "../style_utils.h"
#include "../toast/toast.h"
#include "../volume_bar/volume_bar.h"
#include "music.h"
#include <src/core/lv_obj_pos.h>
#include <src/core/lv_obj_style_gen.h>
#include <src/misc/lv_area.h>
#include <src/misc/lv_color.h>
#include <src/widgets/label/lv_label.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void update_player_display(music_view_t *view);
static void update_timer_cb(lv_timer_t *tm);
static void volume_timer_cb(lv_timer_t *tm);
static void page_info_timer_cb(lv_timer_t *tm);
static void list_nav_timer_cb(lv_timer_t *tm);

static void music_view_update_page_navigation(music_view_t *view);

typedef struct {
  lv_color_t bg_primary;
  lv_color_t bg_secondary;
  lv_color_t bg_elevated;
  lv_color_t text_primary;
  lv_color_t text_secondary;
  lv_color_t accent_color;
  lv_color_t focus_color;
  lv_color_t slider_bg;
  lv_color_t slider_indicator;
  lv_color_t card_selected;
  lv_color_t card_normal;
  lv_color_t menu_bg;
  // lv_color_t exit_button;
  lv_color_t cover_bg;
  lv_color_t cover_icon;
} music_theme_colors_t;

static music_theme_colors_t music_theme_light;
static music_theme_colors_t music_theme_dark;
static music_theme_colors_t *current_music_theme = &music_theme_dark;

static void init_theme_colors(void) {
  music_theme_light.bg_primary = lv_color_hex(0xF8F9FA);
  music_theme_light.bg_secondary = lv_color_hex(0xE9ECEF);
  music_theme_light.bg_elevated = lv_color_hex(0xFFFFFF);
  music_theme_light.text_primary = lv_color_hex(0x212529);
  music_theme_light.text_secondary = lv_color_hex(0x6C757D);
  music_theme_light.accent_color = lv_color_hex(0x4DABF7);
  music_theme_light.focus_color = lv_color_hex(0x4DABF7);
  music_theme_light.slider_bg = lv_color_hex(0xDEE2E6);
  music_theme_light.slider_indicator = lv_color_hex(0x4DABF7);
  music_theme_light.card_selected = lv_color_hex(0x4DABF7);
  music_theme_light.card_normal = lv_color_hex(0xE9ECEF);
  music_theme_light.menu_bg = lv_color_hex(0xF8F9FA);
  // music_theme_light.exit_button = lv_color_hex(0xFF6B6B);
  music_theme_light.cover_bg = lv_color_hex(0xF8F9FA);
  music_theme_light.cover_icon = lv_color_hex(0x4DABF7);

  music_theme_dark.bg_primary = lv_color_hex(0x1E1E24);
  music_theme_dark.bg_secondary = lv_color_hex(0x2A2A35);
  music_theme_dark.bg_elevated = lv_color_hex(0x363645);
  music_theme_dark.text_primary = lv_color_hex(0xE0E0E0);
  music_theme_dark.text_secondary = lv_color_hex(0x9E9E9E);
  music_theme_dark.accent_color = lv_color_hex(0x7DD3FC);
  music_theme_dark.focus_color = lv_color_hex(0x7DD3FC);
  music_theme_dark.slider_bg = lv_color_hex(0x3A3A48);
  music_theme_dark.slider_indicator = lv_color_hex(0x7DD3FC);
  music_theme_dark.card_selected = lv_color_hex(0x7DD3FC);
  music_theme_dark.card_normal = lv_color_hex(0x2A2A35);
  music_theme_dark.menu_bg = lv_color_hex(0x1A1A2E);
  // music_theme_dark.exit_button = lv_color_hex(0xFF8787);
  music_theme_dark.cover_bg = lv_color_hex(0x363645);
  music_theme_dark.cover_icon = lv_color_hex(0x7DD3FC);
}

static bool get_current_theme_is_dark(void) {
  lv_obj_t *test_label = lv_label_create(lv_screen_active());
  lv_color_t text_color = lv_obj_get_style_text_color(test_label, 0);
  lv_obj_delete(test_label);

  uint8_t brightness = lv_color_brightness(text_color);
  return brightness > 128;
}

void music_view_update_page_navigation(music_view_t *view) {
  if (!view || view->view_mode != MUSIC_VIEW_MODE_LIST) {
    return;
  }

  char buf[32];
  snprintf(buf, sizeof(buf), "%d/%d", view->current_page + 1,
           view->total_pages);
  lv_label_set_text(view->ui.label_page_info, buf);

  lv_obj_clear_flag(view->ui.label_page_info_panel, LV_OBJ_FLAG_HIDDEN);

  if (view->page_info_timer) {
    lv_timer_delete(view->page_info_timer);
  }
  view->page_info_timer = lv_timer_create(page_info_timer_cb, 3000, view);
  lv_timer_set_repeat_count(view->page_info_timer, 1);
}

static const char *get_mode_symbol(music_play_mode_t mode) {
  switch (mode) {
  case MUSIC_MODE_NONE:
    return LV_SYMBOL_AUDIO;
  case MUSIC_MODE_REPEAT_ALL:
    return LV_SYMBOL_LIST;
  case MUSIC_MODE_REPEAT_ONE:
    return LV_SYMBOL_LOOP;
  case MUSIC_MODE_SHUFFLE:
    return LV_SYMBOL_SHUFFLE;
  default:
    return LV_SYMBOL_CLOSE;
  }
}

void music_view_refresh_theme(music_view_t *view) {
  if (!view) {
    return;
  }

  init_theme_colors();

  bool is_dark = get_current_theme_is_dark();
  current_music_theme = is_dark ? &music_theme_dark : &music_theme_light;

  music_theme_colors_t *theme = current_music_theme;

  lv_obj_set_style_bg_color(view->ui.img_cover, theme->cover_bg, 0);
  lv_obj_set_style_shadow_color(view->ui.img_cover, theme->cover_bg, 0);
  lv_obj_set_style_text_color(view->ui.img_cover_icon, theme->cover_icon, 0);

  lv_obj_set_style_text_color(view->ui.label_title, theme->text_primary, 0);

  lv_obj_set_style_bg_color(view->ui.slider_progress, theme->slider_bg, 0);
  lv_obj_set_style_bg_color(view->ui.slider_progress, theme->slider_indicator,
                            LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(view->ui.slider_progress, theme->focus_color,
                            LV_PART_KNOB);

  lv_obj_set_style_text_color(view->ui.label_time_cur, theme->text_secondary,
                              0);
  lv_obj_set_style_text_color(view->ui.label_time_total, theme->text_secondary,
                              0);

  lv_obj_set_style_bg_color(view->ui.btn_prev, theme->bg_elevated, 0);
  lv_obj_set_style_text_color(view->ui.label_prev, theme->text_primary, 0);
  lv_obj_set_style_shadow_color(view->ui.btn_prev, theme->bg_secondary, 0);

  lv_obj_set_style_bg_color(view->ui.btn_play, theme->focus_color, 0);
  lv_obj_set_style_text_color(view->ui.label_play, lv_color_white(), 0);
  lv_obj_set_style_shadow_color(view->ui.btn_play, theme->bg_secondary, 0);

  lv_obj_set_style_bg_color(view->ui.btn_next, theme->bg_elevated, 0);
  lv_obj_set_style_text_color(view->ui.label_next, theme->text_primary, 0);
  lv_obj_set_style_shadow_color(view->ui.btn_next, theme->bg_secondary, 0);

  lv_obj_set_style_bg_color(view->ui.btn_mode, theme->bg_elevated, 0);
  lv_obj_set_style_text_color(view->ui.label_mode, theme->text_primary, 0);
  lv_obj_set_style_shadow_color(view->ui.btn_mode, theme->bg_secondary, 0);

  lv_obj_set_style_bg_color(view->ui.menu_panel, theme->menu_bg, 0);
  for (int i = 0; i < MENU_ITEM_COUNT; i++) {
    if (i == view->selected_menu_item) {
      lv_obj_set_style_bg_color(view->ui.menu_items[i], theme->card_selected,
                                0);
      lv_obj_set_style_text_color(view->ui.menu_labels[i], lv_color_white(), 0);
    } else {
      lv_obj_set_style_bg_color(view->ui.menu_items[i], theme->card_normal, 0);
      lv_obj_set_style_text_color(view->ui.menu_labels[i], theme->text_primary,
                                  0);
    }
  }

  lv_obj_set_style_bg_color(view->ui.list_panel, theme->bg_primary, 0);
  for (int i = 0; i < MUSIC_LIST_ITEMS_PER_PAGE; i++) {
    if (i == view->selected_list_item &&
        view->view_mode == MUSIC_VIEW_MODE_LIST) {
      lv_obj_set_style_bg_color(view->ui.list_items[i], theme->card_selected,
                                0);
      lv_obj_set_style_text_color(view->ui.list_labels[i], lv_color_white(), 0);
      lv_obj_set_style_text_color(view->ui.list_numbers[i], lv_color_white(),
                                  0);
    } else {
      lv_obj_set_style_bg_color(view->ui.list_items[i], theme->card_normal, 0);
      lv_obj_set_style_text_color(view->ui.list_labels[i], theme->text_primary,
                                  0);
      lv_obj_set_style_text_color(view->ui.list_numbers[i],
                                  theme->text_secondary, 0);
    }
  }

  // lv_obj_set_style_bg_color(view->ui.btn_exit_list, theme->exit_button, 0);
  lv_obj_set_style_text_color(view->ui.label_page_info, theme->text_primary, 0);

  music_view_update_focus(view);
}

void music_view_update_player(music_view_t *view) {
  const char *name = system_music_get_current_name();
  bool is_playing = system_music_is_playing();
  bool is_paused = system_music_is_paused();
  bool is_stopped = system_music_is_stopped();
  int32_t progress = system_music_get_progress();
  int32_t time_length = system_music_get_time_length();

  const char *default_name = app_i18n_text(APP_I18N_MUSIC_NOT_FOUND);

  if (name == NULL || strcmp(name, "") == 0) {
    name = default_name;
  }

  if (strcmp(lv_label_get_text(view->ui.label_title), name) != 0) {
    lv_label_set_text(view->ui.label_title, name);
  }

  char first_char_buf[5] = {0};
  if ((name[0] & 0x80) == 0) {
    first_char_buf[0] = name[0];
  } else if ((name[0] & 0xE0) == 0xC0) {
    first_char_buf[0] = name[0];
    first_char_buf[1] = name[1];
  } else if ((name[0] & 0xF0) == 0xE0) {
    first_char_buf[0] = name[0];
    first_char_buf[1] = name[1];
    first_char_buf[2] = name[2];
  } else if ((name[0] & 0xF8) == 0xF0) {
    first_char_buf[0] = name[0];
    first_char_buf[1] = name[1];
    first_char_buf[2] = name[2];
    first_char_buf[3] = name[3];
  }

  const char *current_icon = lv_label_get_text(view->ui.img_cover_icon);
  if (strcmp(current_icon, first_char_buf) != 0) {
    lv_label_set_text(view->ui.img_cover_icon, first_char_buf);
  }

  lv_slider_set_range(view->ui.slider_progress, 0, time_length);
  lv_slider_set_value(view->ui.slider_progress, progress, LV_ANIM_ON);

  char buf[8];
  snprintf(buf, sizeof(buf), "%02d:%02d", progress / 60, progress % 60);
  lv_label_set_text(view->ui.label_time_cur, buf);
  snprintf(buf, sizeof(buf), "%02d:%02d", time_length / 60, time_length % 60);
  lv_label_set_text(view->ui.label_time_total, buf);

  if (is_playing) {
    if (strcmp(lv_label_get_text(view->ui.label_play), LV_SYMBOL_PAUSE) != 0) {
      lv_label_set_text(view->ui.label_play, LV_SYMBOL_PAUSE);
    }
  } else if (is_paused || is_stopped) {
    if (strcmp(lv_label_get_text(view->ui.label_play), LV_SYMBOL_PLAY) != 0) {
      lv_label_set_text(view->ui.label_play, LV_SYMBOL_PLAY);
    }
  } else {
    if (strcmp(lv_label_get_text(view->ui.label_play), LV_SYMBOL_PLAY) != 0) {
      lv_label_set_text(view->ui.label_play, LV_SYMBOL_PLAY);
    }
  }

  music_play_mode_t mode = system_music_get_play_mode();
  const char *mode_symbol = get_mode_symbol(mode);
  if (view->ui.label_mode != NULL) {
    lv_label_set_text(view->ui.label_mode, mode_symbol);
  }
}

void music_view_update_focus(music_view_t *view) {
  music_theme_colors_t *theme = current_music_theme;

  if (view->focus == MUSIC_FOCUS_PREV) {
    lv_obj_set_style_bg_color(view->ui.btn_prev, theme->focus_color, 0);
    lv_obj_set_style_text_color(view->ui.label_prev, lv_color_white(), 0);
    lv_obj_set_style_bg_color(view->ui.btn_play, theme->bg_elevated, 0);
    lv_obj_set_style_text_color(view->ui.label_play, theme->text_primary, 0);
    lv_obj_set_style_bg_color(view->ui.btn_next, theme->bg_elevated, 0);
    lv_obj_set_style_text_color(view->ui.label_next, theme->text_primary, 0);
    lv_obj_set_style_bg_color(view->ui.btn_mode, theme->bg_elevated, 0);
    lv_obj_set_style_text_color(view->ui.label_mode, theme->text_primary, 0);
  } else if (view->focus == MUSIC_FOCUS_PLAY) {
    lv_obj_set_style_bg_color(view->ui.btn_prev, theme->bg_elevated, 0);
    lv_obj_set_style_text_color(view->ui.label_prev, theme->text_primary, 0);
    lv_obj_set_style_bg_color(view->ui.btn_play, theme->focus_color, 0);
    lv_obj_set_style_text_color(view->ui.label_play, lv_color_white(), 0);
    lv_obj_set_style_bg_color(view->ui.btn_next, theme->bg_elevated, 0);
    lv_obj_set_style_text_color(view->ui.label_next, theme->text_primary, 0);
    lv_obj_set_style_bg_color(view->ui.btn_mode, theme->bg_elevated, 0);
    lv_obj_set_style_text_color(view->ui.label_mode, theme->text_primary, 0);
  } else if (view->focus == MUSIC_FOCUS_NEXT) {
    lv_obj_set_style_bg_color(view->ui.btn_prev, theme->bg_elevated, 0);
    lv_obj_set_style_text_color(view->ui.label_prev, theme->text_primary, 0);
    lv_obj_set_style_bg_color(view->ui.btn_play, theme->bg_elevated, 0);
    lv_obj_set_style_text_color(view->ui.label_play, theme->text_primary, 0);
    lv_obj_set_style_bg_color(view->ui.btn_next, theme->focus_color, 0);
    lv_obj_set_style_text_color(view->ui.label_next, lv_color_white(), 0);
    lv_obj_set_style_bg_color(view->ui.btn_mode, theme->bg_elevated, 0);
    lv_obj_set_style_text_color(view->ui.label_mode, theme->text_primary, 0);
  } else if (view->focus == MUSIC_FOCUS_MODE) {
    lv_obj_set_style_bg_color(view->ui.btn_prev, theme->bg_elevated, 0);
    lv_obj_set_style_text_color(view->ui.label_prev, theme->text_primary, 0);
    lv_obj_set_style_bg_color(view->ui.btn_play, theme->bg_elevated, 0);
    lv_obj_set_style_text_color(view->ui.label_play, theme->text_primary, 0);
    lv_obj_set_style_bg_color(view->ui.btn_next, theme->bg_elevated, 0);
    lv_obj_set_style_text_color(view->ui.label_next, theme->text_primary, 0);
    lv_obj_set_style_bg_color(view->ui.btn_mode, theme->focus_color, 0);
    lv_obj_set_style_text_color(view->ui.label_mode, lv_color_white(), 0);
  }
}

static void volume_timer_cb(lv_timer_t *tm) {
  music_view_t *view = (music_view_t *)lv_timer_get_user_data(tm);

  if (view->volume_direction > 0) {
    volume_bar_volume_up();
  } else if (view->volume_direction < 0) {
    volume_bar_volume_down();
  }
}

static void list_nav_timer_cb(lv_timer_t *tm) {
  music_view_t *view = (music_view_t *)lv_timer_get_user_data(tm);

  if (view->list_nav_direction > 0) {
    music_view_list_down(view);
  } else if (view->list_nav_direction < 0) {
    music_view_list_up(view);
  }
}

static void page_info_timer_cb(lv_timer_t *tm) {
  music_view_t *view = (music_view_t *)lv_timer_get_user_data(tm);

  if (view->ui.label_page_info_panel) {
    lv_obj_add_flag(view->ui.label_page_info_panel, LV_OBJ_FLAG_HIDDEN);
  }

  if (view->page_info_timer) {
    lv_timer_delete(view->page_info_timer);
    view->page_info_timer = NULL;
  }
}

void music_view_start_volume_adjust(music_view_t *view, int direction) {
  if (!view) {
    return;
  }

  if (view->volume_timer) {
    lv_timer_delete(view->volume_timer);
  }

  view->volume_direction = direction;
  view->volume_timer = lv_timer_create(volume_timer_cb, 400, view);
  lv_timer_set_repeat_count(view->volume_timer, -1);
}

void music_view_stop_volume_adjust(music_view_t *view) {
  if (!view || !view->volume_timer) {
    return;
  }

  lv_timer_delete(view->volume_timer);
  view->volume_timer = NULL;
  view->volume_direction = 0;
}

void music_view_start_list_nav(music_view_t *view, int direction) {
  if (!view || view->view_mode != MUSIC_VIEW_MODE_LIST) {
    return;
  }

  if (view->list_nav_timer) {
    lv_timer_delete(view->list_nav_timer);
  }

  view->list_nav_direction = direction;
  view->list_nav_timer = lv_timer_create(list_nav_timer_cb, 150, view);
  lv_timer_set_repeat_count(view->list_nav_timer, -1);
}

void music_view_stop_list_nav(music_view_t *view) {
  if (!view || !view->list_nav_timer) {
    return;
  }

  lv_timer_delete(view->list_nav_timer);
  view->list_nav_timer = NULL;
  view->list_nav_direction = 0;
}

void music_view_open_menu(music_view_t *view) {
  if (!view || view->view_mode != MUSIC_VIEW_MODE_PLAYER) {
    return;
  }

  view->view_mode = MUSIC_VIEW_MODE_MENU;
  view->selected_menu_item = MENU_ITEM_BACK;

  lv_obj_clear_flag(view->ui.menu_panel, LV_OBJ_FLAG_HIDDEN);
  music_view_menu_select(view);
}

void music_view_close_menu(music_view_t *view) {
  if (!view || view->view_mode != MUSIC_VIEW_MODE_MENU) {
    return;
  }

  view->view_mode = MUSIC_VIEW_MODE_PLAYER;
  lv_obj_add_flag(view->ui.menu_panel, LV_OBJ_FLAG_HIDDEN);
}

void music_view_menu_up(music_view_t *view) {
  if (!view || view->view_mode != MUSIC_VIEW_MODE_MENU) {
    return;
  }

  if ((int)(view->selected_menu_item) > 0) {
    view->selected_menu_item--;
    music_view_menu_select(view);
  } else {
    view->selected_menu_item = MENU_ITEM_COUNT - 1;
    music_view_menu_select(view);
  }
}

void music_view_menu_down(music_view_t *view) {
  if (!view || view->view_mode != MUSIC_VIEW_MODE_MENU) {
    return;
  }

  if ((int)(view->selected_menu_item) < MENU_ITEM_COUNT - 1) {
    view->selected_menu_item++;
    music_view_menu_select(view);
  } else {
    view->selected_menu_item = 0;
    music_view_menu_select(view);
  }
}

void music_view_menu_select(music_view_t *view) {
  if (!view || view->view_mode != MUSIC_VIEW_MODE_MENU) {
    return;
  }

  music_theme_colors_t *theme = current_music_theme;

  for (int i = 0; i < MENU_ITEM_COUNT; i++) {
    lv_obj_t *item = view->ui.menu_items[i];
    lv_obj_t *label = view->ui.menu_labels[i];

    if (!item || !label)
      continue;

    if (i == view->selected_menu_item) {
      lv_obj_set_style_bg_color(item, theme->card_selected, 0);
      lv_obj_set_style_text_color(label, lv_color_white(), 0);
    } else {
      lv_obj_set_style_bg_color(item, theme->card_normal, 0);
      lv_obj_set_style_text_color(label, theme->text_primary, 0);
    }
  }
}

void music_view_open_list(music_view_t *view) {
  if (!view) {
    return;
  }

  if (system_get_device_type() == SYSTEM_DEVICE_TYPE_GEN_5) {
    toast_open(2000, app_i18n_text(APP_I18N_MUSIC_TOAST_BACK_GEN5));
  } else if (system_get_device_type() == SYSTEM_DEVICE_TYPE_CAM_1) {
    toast_open(2000, app_i18n_text(APP_I18N_MUSIC_TOAST_BACK_CAM1));
  }

  music_view_close_menu(view);

  view->view_mode = MUSIC_VIEW_MODE_LIST;

  int current_index = system_get_current_music_index();
  int total_count = system_get_music_list_count();

  view->current_page = current_index / MUSIC_LIST_ITEMS_PER_PAGE;
  view->selected_list_item = current_index % MUSIC_LIST_ITEMS_PER_PAGE;

  view->total_pages =
      (total_count + MUSIC_LIST_ITEMS_PER_PAGE - 1) / MUSIC_LIST_ITEMS_PER_PAGE;

  lv_obj_clear_flag(view->ui.list_panel, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(view->ui.img_cover, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(view->ui.label_title, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(view->ui.slider_progress, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(view->ui.label_time_cur, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(view->ui.label_time_total, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(view->ui.btn_prev, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(view->ui.btn_play, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(view->ui.btn_next, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(view->ui.btn_mode, LV_OBJ_FLAG_HIDDEN);

  music_view_update_list(view);
  music_view_update_page_navigation(view);
}

void music_view_close_list(music_view_t *view) {
  if (!view || view->view_mode != MUSIC_VIEW_MODE_LIST) {
    return;
  }

  view->view_mode = MUSIC_VIEW_MODE_PLAYER;
  lv_obj_add_flag(view->ui.list_panel, LV_OBJ_FLAG_HIDDEN);
  lv_obj_clear_flag(view->ui.img_cover, LV_OBJ_FLAG_HIDDEN);
  lv_obj_clear_flag(view->ui.label_title, LV_OBJ_FLAG_HIDDEN);
  lv_obj_clear_flag(view->ui.slider_progress, LV_OBJ_FLAG_HIDDEN);
  lv_obj_clear_flag(view->ui.label_time_cur, LV_OBJ_FLAG_HIDDEN);
  lv_obj_clear_flag(view->ui.label_time_total, LV_OBJ_FLAG_HIDDEN);
  lv_obj_clear_flag(view->ui.btn_prev, LV_OBJ_FLAG_HIDDEN);
  lv_obj_clear_flag(view->ui.btn_play, LV_OBJ_FLAG_HIDDEN);
  lv_obj_clear_flag(view->ui.btn_next, LV_OBJ_FLAG_HIDDEN);
  lv_obj_clear_flag(view->ui.btn_mode, LV_OBJ_FLAG_HIDDEN);
}

void music_view_update_list(music_view_t *view) {
  if (!view || view->view_mode != MUSIC_VIEW_MODE_LIST) {
    return;
  }

  music_theme_colors_t *theme = current_music_theme;
  int start_index = view->current_page * MUSIC_LIST_ITEMS_PER_PAGE;
  int total_count = system_get_music_list_count();

  for (int i = 0; i < MUSIC_LIST_ITEMS_PER_PAGE; i++) {
    int global_index = start_index + i;
    lv_obj_t *item = view->ui.list_items[i];
    lv_obj_t *label = view->ui.list_labels[i];
    lv_obj_t *number_label = view->ui.list_numbers[i];

    if (global_index < total_count) {
      lv_obj_clear_flag(item, LV_OBJ_FLAG_HIDDEN);

      char num_buf[8];
      snprintf(num_buf, sizeof(num_buf), "%d", global_index + 1);
      lv_label_set_text(number_label, num_buf);

      const char *name = system_get_music_by_index(global_index);
      if (name != NULL) {
        lv_label_set_text(label, name);
      } else {
        lv_label_set_text(label, app_i18n_text(APP_I18N_MUSIC_UNKNOWN));
      }

      if (i == view->selected_list_item) {
        lv_obj_set_style_bg_color(item, theme->card_selected, 0);
        lv_obj_set_style_text_color(label, lv_color_white(), 0);
        lv_obj_set_style_text_color(number_label, lv_color_white(), 0);
      } else {
        lv_obj_set_style_bg_color(item, theme->card_normal, 0);
        lv_obj_set_style_text_color(label, theme->text_primary, 0);
        lv_obj_set_style_text_color(number_label, theme->text_secondary, 0);
      }
    } else {
      lv_obj_add_flag(item, LV_OBJ_FLAG_HIDDEN);
    }
  }
}

void music_view_list_up(music_view_t *view) {
  if (!view || view->view_mode != MUSIC_VIEW_MODE_LIST) {
    return;
  }

  if (view->selected_list_item > 0) {
    view->selected_list_item--;
    music_view_update_list(view);
  } else {
    if (view->current_page > 0) {
      view->current_page--;
      int total_count = system_get_music_list_count();
      int items_on_prev_page = MUSIC_LIST_ITEMS_PER_PAGE;
      if (view->current_page == view->total_pages - 1) {
        items_on_prev_page = total_count % MUSIC_LIST_ITEMS_PER_PAGE;
        if (items_on_prev_page == 0) {
          items_on_prev_page = MUSIC_LIST_ITEMS_PER_PAGE;
        }
      }
      view->selected_list_item = items_on_prev_page - 1;
      music_view_update_list(view);
      music_view_update_page_navigation(view);
    } else {
      int total_count = system_get_music_list_count();
      int last_page = view->total_pages - 1;
      view->current_page = last_page;
      int items_on_last_page = total_count % MUSIC_LIST_ITEMS_PER_PAGE;
      if (items_on_last_page == 0) {
        items_on_last_page = MUSIC_LIST_ITEMS_PER_PAGE;
      }
      view->selected_list_item = items_on_last_page - 1;
      music_view_update_list(view);
      music_view_update_page_navigation(view);
    }
  }
}

void music_view_list_down(music_view_t *view) {
  if (!view || view->view_mode != MUSIC_VIEW_MODE_LIST) {
    return;
  }

  int total_on_page = MUSIC_LIST_ITEMS_PER_PAGE;
  int total_count = system_get_music_list_count();

  if (view->current_page == view->total_pages - 1) {
    total_on_page = total_count % MUSIC_LIST_ITEMS_PER_PAGE;
    if (total_on_page == 0) {
      total_on_page = MUSIC_LIST_ITEMS_PER_PAGE;
    }
  }

  if (view->selected_list_item < total_on_page - 1) {
    view->selected_list_item++;
    music_view_update_list(view);
  } else {
    if (view->current_page < view->total_pages - 1) {
      view->current_page++;
      view->selected_list_item = 0;
      music_view_update_list(view);
      music_view_update_page_navigation(view);
    } else {
      view->current_page = 0;
      view->selected_list_item = 0;
      music_view_update_list(view);
      music_view_update_page_navigation(view);
    }
  }
}

void music_view_list_select(music_view_t *view) {
  if (!view || view->view_mode != MUSIC_VIEW_MODE_LIST) {
    return;
  }

  int global_index =
      view->current_page * MUSIC_LIST_ITEMS_PER_PAGE + view->selected_list_item;
  int total_count = system_get_music_list_count();

  if (global_index >= 0 && global_index < total_count) {
    system_music_play_at_index(global_index);
    music_view_close_list(view);
  }
}

static void update_player_display(music_view_t *view) {
  const char *name = system_music_get_current_name();
  bool is_playing = system_music_is_playing();
  bool is_paused = system_music_is_paused();
  bool is_stopped = system_music_is_stopped();
  int32_t progress = system_music_get_progress();
  int32_t time_length = system_music_get_time_length();

  const char *default_name =
      app_i18n_text(APP_I18N_MUSIC_NOT_FOUND_DETAIL);

  if (name == NULL || strcmp(name, "") == 0) {
    name = default_name;
  }

  if (strcmp(lv_label_get_text(view->ui.label_title), name) != 0) {
    lv_label_set_text(view->ui.label_title, name);
  }

  char first_char_buf[5] = {0};
  if ((name[0] & 0x80) == 0) {
    first_char_buf[0] = name[0];
  } else if ((name[0] & 0xE0) == 0xC0) {
    first_char_buf[0] = name[0];
    first_char_buf[1] = name[1];
  } else if ((name[0] & 0xF0) == 0xE0) {
    first_char_buf[0] = name[0];
    first_char_buf[1] = name[1];
    first_char_buf[2] = name[2];
  } else if ((name[0] & 0xF8) == 0xF0) {
    first_char_buf[0] = name[0];
    first_char_buf[1] = name[1];
    first_char_buf[2] = name[2];
    first_char_buf[3] = name[3];
  }

  const char *current_icon = lv_label_get_text(view->ui.img_cover_icon);
  if (strcmp(current_icon, first_char_buf) != 0) {
    lv_label_set_text(view->ui.img_cover_icon, first_char_buf);
  }

  lv_slider_set_range(view->ui.slider_progress, 0, time_length);
  lv_slider_set_value(view->ui.slider_progress, progress, LV_ANIM_ON);

  char buf[8];
  snprintf(buf, sizeof(buf), "%02d:%02d", progress / 60, progress % 60);
  lv_label_set_text(view->ui.label_time_cur, buf);
  snprintf(buf, sizeof(buf), "%02d:%02d", time_length / 60, time_length % 60);
  lv_label_set_text(view->ui.label_time_total, buf);

  if (is_playing) {
    if (strcmp(lv_label_get_text(view->ui.label_play), LV_SYMBOL_PAUSE) != 0) {
      lv_label_set_text(view->ui.label_play, LV_SYMBOL_PAUSE);
    }
  } else if (is_paused || is_stopped) {
    if (strcmp(lv_label_get_text(view->ui.label_play), LV_SYMBOL_PLAY) != 0) {
      lv_label_set_text(view->ui.label_play, LV_SYMBOL_PLAY);
    }
  } else {
    if (strcmp(lv_label_get_text(view->ui.label_play), LV_SYMBOL_PLAY) != 0) {
      lv_label_set_text(view->ui.label_play, LV_SYMBOL_PLAY);
    }
  }

  music_play_mode_t mode = system_music_get_play_mode();
  const char *mode_symbol = get_mode_symbol(mode);
  if (view->ui.label_mode != NULL) {
    lv_label_set_text(view->ui.label_mode, mode_symbol);
  }
}

static void update_timer_cb(lv_timer_t *tm) {
  music_view_t *view = (music_view_t *)lv_timer_get_user_data(tm);

  if (view->view_mode == MUSIC_VIEW_MODE_PLAYER) {
    update_player_display(view);
  }
}

music_view_t *music_view_create(lv_obj_t *root) {
  init_theme_colors();

  bool is_dark = get_current_theme_is_dark();
  current_music_theme = is_dark ? &music_theme_dark : &music_theme_light;
  music_theme_colors_t *theme = current_music_theme;

  style_utils_set_root_style(root);
  music_view_t *music_view = (music_view_t *)calloc(1, sizeof(music_view_t));

  lv_obj_t *cont = lv_obj_create(root);
  style_utils_set_main_cont_style(cont);
  lv_obj_set_style_pad_all(cont, 0, 0);
  lv_obj_set_style_pad_top(cont, STATUS_BAR_HEIGHT, 0);
  music_view->ui.cont = cont;

  music_view->view_mode = MUSIC_VIEW_MODE_PLAYER;
  music_view->focus = MUSIC_FOCUS_PLAY;
  music_view->volume_timer = NULL;
  music_view->page_info_timer = NULL;
  music_view->list_nav_timer = NULL;
  music_view->volume_direction = 0;
  music_view->list_nav_direction = 0;

  lv_obj_t *img_cover = lv_obj_create(cont);
  lv_obj_set_style_pad_all(img_cover, 0, 0);
  lv_obj_set_size(img_cover, 90, 90);
  lv_obj_align(img_cover, LV_ALIGN_TOP_MID, 0, 0);
  lv_obj_set_style_bg_color(img_cover, theme->cover_bg, 0);
  lv_obj_set_style_shadow_color(img_cover, theme->cover_bg, 0);
  lv_obj_set_style_shadow_width(img_cover, 16, 0);
  lv_obj_set_style_shadow_spread(img_cover, 4, 0);
  lv_obj_set_style_shadow_opa(img_cover, LV_OPA_40, 0);
  lv_obj_set_style_radius(img_cover, 20, 0);
  lv_obj_set_style_border_width(img_cover, 0, 0);
  music_view->ui.img_cover = img_cover;

  lv_obj_t *img_cover_panel = lv_obj_create(img_cover);
  lv_obj_remove_style_all(img_cover_panel);
  lv_obj_set_size(img_cover_panel, 90, 90);

  lv_obj_t *img_cover_icon = lv_label_create(img_cover_panel);
  lv_label_set_text(img_cover_icon, FONT_AWESOME_MUSIC);
  lv_obj_set_style_text_font(img_cover_icon, system_get_text_font(), 0);
  lv_obj_set_style_text_color(img_cover_icon, theme->cover_icon, 0);
  lv_obj_set_style_text_align(img_cover_icon, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_center(img_cover_icon);
  lv_obj_set_style_transform_pivot_x(img_cover_icon, LV_PCT(50), 0);
  lv_obj_set_style_transform_pivot_y(img_cover_icon, LV_PCT(50), 0);
  lv_obj_set_style_transform_scale(img_cover_icon, 512, 0);

  music_view->ui.img_cover_icon = img_cover_icon;

  lv_obj_t *label_title = lv_label_create(cont);
  lv_label_set_text(label_title, "");
  lv_obj_set_width(label_title, 200);
  lv_label_set_long_mode(label_title, LV_LABEL_LONG_SCROLL_CIRCULAR);
  lv_obj_align(label_title, LV_ALIGN_TOP_MID, 0, 96);
  lv_obj_set_style_text_align(label_title, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_color(label_title, theme->text_primary, 0);
  music_view->ui.label_title = label_title;

  lv_obj_t *slider_progress = lv_slider_create(cont);
  lv_obj_set_width(slider_progress, 128);
  lv_obj_set_height(slider_progress, 6);
  // lv_obj_align(slider_progress, LV_ALIGN_TOP_MID, 0, 156);
  lv_obj_align_to(slider_progress, label_title, LV_ALIGN_OUT_BOTTOM_MID, 0, 8);
  lv_obj_set_style_pad_all(slider_progress, 0, 0);
  lv_obj_set_style_bg_color(slider_progress, theme->slider_bg, 0);
  lv_obj_set_style_bg_color(slider_progress, theme->slider_indicator,
                            LV_PART_INDICATOR);
  lv_obj_set_style_radius(slider_progress, 3, 0);
  lv_obj_set_style_radius(slider_progress, 3, LV_PART_INDICATOR);
  lv_obj_set_style_pad_all(slider_progress, 0, LV_PART_KNOB);
  lv_obj_set_style_opa(slider_progress, LV_OPA_COVER, LV_PART_KNOB);
  lv_obj_set_style_size(slider_progress, 12, 12, LV_PART_KNOB);
  lv_obj_set_style_bg_color(slider_progress, theme->focus_color, LV_PART_KNOB);
  lv_obj_set_style_radius(slider_progress, 6, LV_PART_KNOB);
  lv_obj_set_style_shadow_width(slider_progress, 4, LV_PART_KNOB);
  lv_obj_set_style_shadow_color(slider_progress, theme->slider_indicator,
                                LV_PART_KNOB);
  lv_obj_set_style_shadow_opa(slider_progress, LV_OPA_40, LV_PART_KNOB);
  music_view->ui.slider_progress = slider_progress;

  lv_obj_t *label_time_cur = lv_label_create(cont);
  lv_label_set_text(label_time_cur, "00:00");
  lv_obj_align_to(label_time_cur, slider_progress, LV_ALIGN_OUT_LEFT_MID, -8,
                  0);
  lv_obj_set_style_text_color(label_time_cur, theme->text_secondary, 0);
  music_view->ui.label_time_cur = label_time_cur;

  lv_obj_t *label_time_total = lv_label_create(cont);
  lv_label_set_text(label_time_total, "00:00");
  lv_obj_align_to(label_time_total, slider_progress, LV_ALIGN_OUT_RIGHT_MID, 8,
                  0);
  lv_obj_set_style_text_color(label_time_total, theme->text_secondary, 0);
  music_view->ui.label_time_total = label_time_total;

  lv_obj_t *btn_prev = lv_button_create(cont);
  lv_obj_set_style_text_font(btn_prev, system_get_icon_font(), 0);
  lv_obj_set_size(btn_prev, 44, 44);
  lv_obj_align(btn_prev, LV_ALIGN_TOP_MID, -60, 146);
  lv_obj_set_style_radius(btn_prev, 22, 0);
  lv_obj_set_style_bg_color(btn_prev, theme->bg_elevated, 0);
  lv_obj_set_style_border_width(btn_prev, 0, 0);
  lv_obj_set_style_shadow_width(btn_prev, 6, 0);
  lv_obj_set_style_shadow_color(btn_prev, theme->bg_secondary, 0);
  lv_obj_set_style_shadow_opa(btn_prev, LV_OPA_30, 0);
  lv_obj_set_style_shadow_offset_y(btn_prev, 3, 0);
  lv_obj_set_style_shadow_spread(btn_prev, 0, 0);
  music_view->ui.btn_prev = btn_prev;

  lv_obj_t *label_prev = lv_label_create(btn_prev);
  lv_label_set_text(label_prev, LV_SYMBOL_PREV);
  lv_obj_center(label_prev);
  lv_obj_set_style_text_color(label_prev, theme->text_primary, 0);
  music_view->ui.label_prev = label_prev;

  lv_obj_t *btn_play = lv_button_create(cont);
  lv_obj_set_style_text_font(btn_play, system_get_icon_font(), 0);
  lv_obj_set_size(btn_play, 50, 50);
  lv_obj_align(btn_play, LV_ALIGN_TOP_MID, 0, 142);
  lv_obj_set_style_radius(btn_play, 28, 0);
  lv_obj_set_style_bg_color(btn_play, theme->focus_color, 0);
  lv_obj_set_style_border_width(btn_play, 0, 0);
  // lv_obj_set_style_shadow_width(btn_play, 8, 0);
  // lv_obj_set_style_shadow_color(btn_play, theme->focus_color, 0);
  // lv_obj_set_style_shadow_opa(btn_play, LV_OPA_30, 0);
  // lv_obj_set_style_shadow_offset_y(btn_play, 4, 0);
  // lv_obj_set_style_shadow_spread(btn_play, 0, 0);
  music_view->ui.btn_play = btn_play;

  lv_obj_t *label_play = lv_label_create(btn_play);
  lv_label_set_text(label_play, LV_SYMBOL_PLAY);
  lv_obj_center(label_play);
  lv_obj_set_style_text_color(label_play, lv_color_white(), 0);
  music_view->ui.label_play = label_play;

  lv_obj_t *btn_next = lv_button_create(cont);
  lv_obj_set_style_text_font(btn_next, system_get_icon_font(), 0);
  lv_obj_set_size(btn_next, 44, 44);
  lv_obj_align(btn_next, LV_ALIGN_TOP_MID, 60, 146);
  lv_obj_set_style_radius(btn_next, 22, 0);
  lv_obj_set_style_bg_color(btn_next, theme->bg_elevated, 0);
  lv_obj_set_style_border_width(btn_next, 0, 0);
  lv_obj_set_style_shadow_width(btn_next, 6, 0);
  lv_obj_set_style_shadow_color(btn_next, theme->bg_secondary, 0);
  lv_obj_set_style_shadow_opa(btn_next, LV_OPA_30, 0);
  lv_obj_set_style_shadow_offset_y(btn_next, 3, 0);
  lv_obj_set_style_shadow_spread(btn_next, 0, 0);
  music_view->ui.btn_next = btn_next;

  lv_obj_t *label_next = lv_label_create(btn_next);
  lv_label_set_text(label_next, LV_SYMBOL_NEXT);
  lv_obj_center(label_next);
  lv_obj_set_style_text_color(label_next, theme->text_primary, 0);
  music_view->ui.label_next = label_next;

  lv_obj_t *btn_mode = lv_button_create(cont);
  lv_obj_set_style_text_font(btn_mode, system_get_icon_font(), 0);
  lv_obj_set_size(btn_mode, 44, 44);
  lv_obj_align(btn_mode, LV_ALIGN_TOP_RIGHT, -10, 6);
  lv_obj_set_style_radius(btn_mode, 22, 0);
  lv_obj_set_style_bg_color(btn_mode, theme->bg_elevated, 0);
  lv_obj_set_style_border_width(btn_mode, 0, 0);
  lv_obj_set_style_shadow_width(btn_mode, 6, 0);
  lv_obj_set_style_shadow_color(btn_mode, theme->bg_secondary, 0);
  lv_obj_set_style_shadow_opa(btn_mode, LV_OPA_30, 0);
  lv_obj_set_style_shadow_offset_y(btn_mode, 3, 0);
  lv_obj_set_style_shadow_spread(btn_mode, 0, 0);
  music_view->ui.btn_mode = btn_mode;

  lv_obj_t *label_mode = lv_label_create(btn_mode);
  lv_label_set_text(label_mode, "");
  lv_obj_set_style_text_font(label_mode, system_get_icon_font(), 0);
  lv_obj_center(label_mode);
  lv_obj_set_style_text_color(label_mode, theme->text_primary, 0);
  music_view->ui.label_mode = label_mode;

  lv_obj_t *menu_panel = lv_obj_create(cont);
  lv_obj_set_size(menu_panel, 240, 190);
  lv_obj_align(menu_panel, LV_ALIGN_CENTER, 0, -6);
  lv_obj_set_style_bg_color(menu_panel, theme->menu_bg, 0);
  lv_obj_set_style_radius(menu_panel, 20, 0);
  lv_obj_set_style_border_width(menu_panel, 0, 0);
  lv_obj_set_style_shadow_width(menu_panel, 20, 0);
  lv_obj_set_style_shadow_color(menu_panel, lv_color_black(), 0);
  lv_obj_set_style_shadow_opa(menu_panel, LV_OPA_50, 0);
  lv_obj_set_style_shadow_spread(menu_panel, 0, 0);
  lv_obj_set_style_pad_all(menu_panel, 12, 0);
  lv_obj_set_flex_flow(menu_panel, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(menu_panel, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(menu_panel, 8, 0);
  lv_obj_clear_flag(menu_panel, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(menu_panel, LV_OBJ_FLAG_HIDDEN);
  music_view->ui.menu_panel = menu_panel;

  // lv_obj_t *menu_title = lv_label_create(menu_panel);
  // lv_label_set_text(menu_title, "菜单");
  // lv_obj_set_style_text_color(menu_title, theme->text_primary, 0);

  for (int i = 0; i < MENU_ITEM_COUNT; i++) {
    lv_obj_t *menu_item = lv_button_create(menu_panel);
    lv_obj_set_size(menu_item, 180, 44);
    lv_obj_set_style_radius(menu_item, 12, 0);
    lv_obj_set_style_border_width(menu_item, 0, 0);
    lv_obj_set_style_pad_all(menu_item, 10, 0);

    lv_obj_t *label = lv_label_create(menu_item);
    lv_obj_set_style_text_font(label, system_get_text_font(), 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_align(label, LV_ALIGN_LEFT_MID, 12, 0);
    lv_obj_set_style_text_color(label, theme->text_primary, 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_SCROLL);

    if (i == MENU_ITEM_BACK) {
      lv_label_set_text(label, app_i18n_text(APP_I18N_MUSIC_MENU_BACK));
    } else if (i == MENU_ITEM_LIST) {
      lv_label_set_text(label, app_i18n_text(APP_I18N_MUSIC_MENU_LIST));
    } else if (i == MENU_ITEM_EXIT) {
      lv_label_set_text(label, app_i18n_text(APP_I18N_MUSIC_MENU_EXIT));
    }

    music_view->ui.menu_items[i] = menu_item;
    music_view->ui.menu_labels[i] = label;
  }

  lv_obj_t *list_panel = lv_obj_create(cont);
  lv_obj_set_size(list_panel, LV_HOR_RES, LV_VER_RES);
  lv_obj_set_style_border_width(list_panel, 0, 0);
  lv_obj_set_style_radius(list_panel, 0, 0);
  lv_obj_set_style_bg_color(list_panel, theme->bg_primary, 0);
  lv_obj_set_style_pad_all(list_panel, 1, 0);
  lv_obj_align(list_panel, LV_ALIGN_TOP_MID, 0, -STATUS_BAR_HEIGHT);
  lv_obj_set_style_pad_top(list_panel, 16, 0);
  lv_obj_clear_flag(list_panel, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(list_panel, LV_OBJ_FLAG_HIDDEN);
  music_view->ui.list_panel = list_panel;

  lv_obj_t *list_items_container = lv_obj_create(list_panel);
  lv_obj_set_width(list_items_container, LV_SIZE_CONTENT);
  lv_obj_set_height(list_items_container, LV_SIZE_CONTENT);
  lv_obj_align(list_items_container, LV_ALIGN_CENTER, 0, 0);
  lv_obj_set_style_pad_all(list_items_container, 1, 0);
  lv_obj_set_flex_flow(list_items_container, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(list_items_container, LV_FLEX_ALIGN_START,
                        LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(list_items_container, 4, 0);
  lv_obj_set_style_bg_opa(list_items_container, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(list_items_container, 0, 0);
  lv_obj_clear_flag(list_items_container, LV_OBJ_FLAG_SCROLLABLE);

  for (int i = 0; i < MUSIC_LIST_ITEMS_PER_PAGE; i++) {
    lv_obj_t *list_item = lv_button_create(list_items_container);
    lv_obj_set_size(list_item, 220, 44);
    lv_obj_set_style_radius(list_item, 12, 0);
    lv_obj_set_style_border_width(list_item, 0, 0);
    lv_obj_set_style_pad_all(list_item, 8, 0);

    lv_obj_t *number_label = lv_label_create(list_item);
    lv_obj_set_style_text_font(number_label, system_get_text_font(), 0);
    lv_obj_set_style_text_align(number_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_width(number_label, 36);
    lv_obj_align(number_label, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_style_text_color(number_label, theme->text_secondary, 0);
    lv_label_set_long_mode(number_label, LV_LABEL_LONG_SCROLL);

    lv_obj_t *label = lv_label_create(list_item);
    lv_obj_set_style_text_font(label, system_get_text_font(), 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_align(label, LV_ALIGN_LEFT_MID, 36, 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_SCROLL);
    lv_obj_set_width(label, 172);

    music_view->ui.list_items[i] = list_item;
    music_view->ui.list_numbers[i] = number_label;
    music_view->ui.list_labels[i] = label;
  }

  lv_obj_t *label_page_info_panel = lv_obj_create(list_panel);
  lv_obj_set_size(label_page_info_panel, LV_SIZE_CONTENT, 40);
  lv_obj_align(label_page_info_panel, LV_ALIGN_BOTTOM_MID, 0, -12);
  lv_obj_set_style_bg_color(label_page_info_panel, theme->bg_elevated, 0);
  lv_obj_set_style_border_width(label_page_info_panel, 0, 0);
  lv_obj_set_style_radius(label_page_info_panel, 20, 0);
  lv_obj_set_style_pad_all(label_page_info_panel, 6, 0);
  lv_obj_set_style_bg_opa(label_page_info_panel, LV_OPA_80, 0);
  // lv_obj_set_flex_flow(label_page_info_panel, LV_FLEX_FLOW_ROW);
  // lv_obj_set_flex_align(label_page_info_panel, LV_FLEX_ALIGN_CENTER,
  // LV_FLEX_ALIGN_CENTER,
  //                       LV_FLEX_ALIGN_CENTER);
  // lv_obj_set_style_pad_column(label_page_info_panel, 8, 0);
  // lv_obj_set_style_shadow_width(label_page_info_panel, 4, 0);
  // lv_obj_set_style_shadow_color(label_page_info_panel, theme->bg_secondary,
  // 0); lv_obj_set_style_shadow_opa(label_page_info_panel, LV_OPA_20, 0);
  // lv_obj_set_style_shadow_offset_y(label_page_info_panel, 2, 0);
  lv_obj_clear_flag(label_page_info_panel, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(label_page_info_panel, LV_OBJ_FLAG_HIDDEN);
  music_view->ui.label_page_info_panel = label_page_info_panel;

  // lv_obj_t *btn_exit_list = lv_button_create(label_page_info_panel);
  // lv_obj_set_size(btn_exit_list, 40, 28);
  // lv_obj_set_style_radius(btn_exit_list, 14, 0);
  // lv_obj_set_style_bg_color(btn_exit_list, theme->exit_button, 0);
  // lv_obj_set_style_border_width(btn_exit_list, 0, 0);
  // music_view->ui.btn_exit_list = btn_exit_list;

  // lv_obj_t *exit_list_label = lv_label_create(btn_exit_list);
  // lv_label_set_text(exit_list_label, LV_SYMBOL_CLOSE);
  // lv_obj_center(exit_list_label);
  // lv_obj_set_style_text_font(exit_list_label, system_get_icon_font(), 0);
  // lv_obj_set_style_text_color(exit_list_label, lv_color_white(), 0);

  lv_obj_t *label_page_info = lv_label_create(label_page_info_panel);
  lv_label_set_text(label_page_info, "1/1");
  lv_obj_align(label_page_info, LV_ALIGN_CENTER, 0, 0);
  lv_obj_set_style_text_font(label_page_info, system_get_text_font(), 0);
  lv_obj_set_style_text_color(label_page_info, theme->text_primary, 0);
  // lv_obj_set_flex_grow(label_page_info, 1);
  music_view->ui.label_page_info = label_page_info;

  lv_timer_t *update_timer = lv_timer_create(update_timer_cb, 500, music_view);
  lv_timer_set_repeat_count(update_timer, -1);
  music_view->update_timer = update_timer;

  music_view_update_player(music_view);
  music_view_update_focus(music_view);

  return music_view;
}

void music_view_delete(music_view_t *self) {
  lv_timer_delete(self->update_timer);
  if (self->volume_timer) {
    lv_timer_delete(self->volume_timer);
  }
  if (self->page_info_timer) {
    lv_timer_delete(self->page_info_timer);
  }
  if (self->list_nav_timer) {
    lv_timer_delete(self->list_nav_timer);
  }
  free(self);
}
