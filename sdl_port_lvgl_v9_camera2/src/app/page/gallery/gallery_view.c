#include "gallery_view.h"

#include "../../app_i18n.h"
#include "../../page/page.h"
#include "../../page/toast/toast.h"
#include "../../resource/resource_pool.h"
#include "../../utils/anim_helper/anim_helper.h"

#include "../style_utils.h"
#include "gallery.h"
#include <src/core/lv_obj.h>
#include <src/core/lv_obj_pos.h>
#include <src/core/lv_obj_style_gen.h>
#include <src/display/lv_display.h>
#include <src/font/lv_symbol_def.h>
#include <src/misc/lv_anim_timeline.h>
#include <src/misc/lv_area.h>
#include <src/misc/lv_color.h>
#include <src/misc/lv_text.h>
#include <src/misc/lv_timer.h>
#include <src/misc/lv_types.h>
#include <src/widgets/button/lv_button.h>
#include <src/widgets/image/lv_image.h>
#include <src/widgets/label/lv_label.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void index_label_hide_cb(lv_timer_t *timer) {
  gallery_view_t *gallery_view =
      (gallery_view_t *)lv_timer_get_user_data(timer);
  if (gallery_view->ui.index_label) {
    lv_obj_add_flag(gallery_view->ui.index_label, LV_OBJ_FLAG_HIDDEN);
  }
}

void gallery_view_show_index_label_with_timer(gallery_view_t *self) {
  if (self->ui.index_label) {
    lv_obj_clear_flag(self->ui.index_label, LV_OBJ_FLAG_HIDDEN);

    if (self->index_label_timer) {
      lv_timer_del(self->index_label_timer);
      self->index_label_timer = NULL;
    }

    self->index_label_timer = lv_timer_create(index_label_hide_cb, 3000, self);
  }
}

static void update_menu_focus(gallery_view_t *self) {
  if (system_has_pictures()) {
    lv_obj_t *buttons[] = {self->ui.menu_back_btn, self->ui.menu_delete_btn,
                           self->ui.menu_exit_btn};
    for (int i = 0; i < 3; i++) {
      if (i == self->menu_index) {
        lv_obj_set_style_bg_color(buttons[i], lv_color_hex(0x3B82F6), 0);
        lv_obj_set_style_bg_opa(buttons[i], LV_OPA_80, 0);
      } else {
        lv_obj_set_style_bg_color(buttons[i], lv_color_hex(0x374151), 0);
        lv_obj_set_style_bg_opa(buttons[i], LV_OPA_100, 0);
      }
    }
  } else {
    lv_obj_t *buttons[] = {self->ui.menu_back_btn, self->ui.menu_exit_btn};
    for (int i = 0; i < 2; i++) {
      if (i == self->menu_index) {
        lv_obj_set_style_bg_color(buttons[i], lv_color_hex(0x3B82F6), 0);
        lv_obj_set_style_bg_opa(buttons[i], LV_OPA_80, 0);
      } else {
        lv_obj_set_style_bg_color(buttons[i], lv_color_hex(0x374151), 0);
        lv_obj_set_style_bg_opa(buttons[i], LV_OPA_100, 0);
      }
    }
  }
}

void gallery_view_show_menu(gallery_view_t *self) {
  if (!self || self->menu_visible) {
    return;
  }
  self->menu_visible = true;
  lv_obj_clear_flag(self->ui.menu_layer, LV_OBJ_FLAG_HIDDEN);

  int menu_count = 3;
  if (!system_has_pictures()) {
    menu_count = 2;
    lv_obj_add_flag(self->ui.menu_delete_btn, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_clear_flag(self->ui.menu_delete_btn, LV_OBJ_FLAG_HIDDEN);
  }

  if (self->menu_index >= menu_count) {
    self->menu_index = 0;
  }
  update_menu_focus(self);
}

void gallery_view_hide_menu(gallery_view_t *self) {
  if (!self || !self->menu_visible) {
    return;
  }
  self->menu_visible = false;
  lv_obj_add_flag(self->ui.menu_layer, LV_OBJ_FLAG_HIDDEN);
}

void gallery_view_menu_next(gallery_view_t *self, int dir) {
  if (!self || !self->menu_visible) {
    return;
  }
  int menu_count = 3;
  if (!system_has_pictures()) {
    menu_count = 2;
  }
  self->menu_index = (self->menu_index + dir + menu_count) % menu_count;
  update_menu_focus(self);
}

int gallery_view_menu_confirm(gallery_view_t *self) {
  if (!self || !self->menu_visible) {
    return -1;
  }
  int action = self->menu_index;
  gallery_view_hide_menu(self);
  return action;
}

gallery_view_t *gallery_view_create(lv_obj_t *root) {
  style_utils_set_root_style(root);
  gallery_view_t *gallery_view =
      (gallery_view_t *)calloc(1, sizeof(gallery_view_t));

  lv_obj_t *cont = lv_obj_create(root);
  style_utils_set_main_cont_style(cont);
  gallery_view->ui.cont = cont;

  lv_obj_t *image_cont = lv_obj_create(cont);
  style_utils_set_main_cont_style(image_cont);
  lv_obj_set_size(image_cont, LV_PCT(100), LV_PCT(100));
  gallery_view->ui.image_cont = image_cont;

  lv_obj_t *top_cont = lv_obj_create(cont);
  style_utils_set_main_cont_style(top_cont);
  lv_obj_set_size(top_cont, LV_PCT(100), LV_PCT(100));
  lv_obj_set_style_bg_opa(top_cont, LV_OPA_0, 0);
  gallery_view->ui.top_cont = top_cont;

  // lv_obj_t *pre_btn = lv_button_create(top_cont);
  // lv_obj_set_style_bg_opa(pre_btn, LV_OPA_20, 0);
  // lv_obj_set_style_bg_color(pre_btn, lv_color_black(), 0);
  // lv_obj_set_width(pre_btn, 18);
  // lv_obj_set_style_border_width(pre_btn, 0, 0);
  // lv_obj_set_style_shadow_width(pre_btn, 0, 0);
  // lv_obj_set_style_pad_all(pre_btn, 0, 0);
  // lv_obj_set_style_pad_ver(pre_btn, 8, 0);
  // lv_obj_align(pre_btn, LV_ALIGN_LEFT_MID, 8, 0);
  // lv_obj_add_flag(pre_btn, LV_OBJ_FLAG_HIDDEN);
  // lv_obj_set_style_text_font(pre_btn, system_get_icon_font(),
  //                            0);
  // gallery_view->ui.pre_btn = pre_btn;

  // lv_obj_t *pre_btn_text = lv_label_create(pre_btn);
  // lv_label_set_text(pre_btn_text, LV_SYMBOL_LEFT);
  // lv_obj_center(pre_btn_text);
  // lv_obj_set_style_text_align(pre_btn_text, LV_TEXT_ALIGN_CENTER, 0);

  // lv_obj_t *next_btn = lv_button_create(top_cont);
  // lv_obj_set_style_bg_opa(next_btn, LV_OPA_20, 0);
  // lv_obj_set_style_bg_color(next_btn, lv_color_black(), 0);
  // lv_obj_set_width(next_btn, 18);
  // lv_obj_set_style_border_width(next_btn, 0, 0);
  // lv_obj_set_style_shadow_width(next_btn, 0, 0);
  // lv_obj_set_style_pad_all(next_btn, 0, 0);
  // lv_obj_set_style_pad_ver(next_btn, 8, 0);
  // lv_obj_align(next_btn, LV_ALIGN_RIGHT_MID, -8, 0);
  // lv_obj_add_flag(next_btn, LV_OBJ_FLAG_HIDDEN);
  // lv_obj_set_style_text_font(next_btn, system_get_icon_font(),
  //                            0);
  // gallery_view->ui.next_btn = next_btn;

  // lv_obj_t *next_btn_text = lv_label_create(next_btn);
  // lv_label_set_text(next_btn_text, LV_SYMBOL_RIGHT);
  // lv_obj_center(next_btn_text);
  // lv_obj_set_style_text_align(next_btn_text, LV_TEXT_ALIGN_CENTER, 0);

  if (system_is_sd_inserted()) {
    system_update_picture_list();
    if (system_has_pictures()) {
      lv_obj_t *image =
          system_create_picture(image_cont, system_get_current_picture());
      gallery_view->ui.image = image;
      int index = system_get_current_picture_index() + 1;
      int total = system_get_picture_list_count();
      if (total > 0) {
        lv_obj_t *index_label = lv_label_create(top_cont);
        lv_obj_align(index_label, LV_ALIGN_BOTTOM_MID, 0, -8);
        lv_obj_set_style_text_color(index_label, lv_color_white(), 0);
        lv_label_set_text_fmt(index_label, "%d/%d", index, total);
        // 为 index_label 添加背景
        lv_obj_set_style_bg_opa(index_label, LV_OPA_20,
                                0); // 设置背景不透明度为20%
        lv_obj_set_style_bg_color(index_label, lv_color_black(),
                                  0);                // 设置背景颜色为黑色
        lv_obj_set_style_pad_hor(index_label, 8, 0); // 水平内边距
        lv_obj_set_style_pad_ver(index_label, 4, 0); // 垂直内边距
        lv_obj_set_style_radius(index_label, 4, 0);  // 圆角
        gallery_view->ui.index_label = index_label;
        // lv_obj_clear_flag(next_btn, LV_OBJ_FLAG_HIDDEN);
        // lv_obj_clear_flag(pre_btn, LV_OBJ_FLAG_HIDDEN);
        gallery_view_show_index_label_with_timer(gallery_view);
      }
      toast_open(2000, app_i18n_text(APP_I18N_GALLERY_HELP));
    } else {
      gallery_view->ui.image = NULL;
      lv_obj_t *no_picture_label = lv_label_create(top_cont);
      lv_label_set_text(no_picture_label,
                        app_i18n_text(APP_I18N_GALLERY_NO_PICTURE));
      lv_obj_align(no_picture_label, LV_ALIGN_CENTER, 0, 0);
    }
  } else {
    gallery_view->ui.image = NULL;
    lv_obj_t *no_picture_label = lv_label_create(top_cont);
    lv_label_set_text(no_picture_label, app_i18n_text(APP_I18N_GALLERY_NO_SD));
    lv_obj_set_style_text_align(no_picture_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(no_picture_label, LV_ALIGN_CENTER, 0, 0);
    gallery_view->ui.no_picture_label = no_picture_label;
  }

  lv_obj_t *menu_layer = lv_obj_create(cont);
  lv_obj_set_size(menu_layer, LV_HOR_RES, LV_VER_RES);
  lv_obj_set_style_bg_color(menu_layer, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(menu_layer, LV_OPA_60, 0);
  lv_obj_set_style_pad_all(menu_layer, 0, 0);
  lv_obj_set_style_border_width(menu_layer, 0, 0);
  lv_obj_center(menu_layer);
  lv_obj_add_flag(menu_layer, LV_OBJ_FLAG_HIDDEN);
  gallery_view->ui.menu_layer = menu_layer;

  lv_obj_t *menu_panel = lv_obj_create(menu_layer);
  lv_obj_set_size(menu_panel, 240, 180);
  lv_obj_center(menu_panel);
  lv_obj_set_style_bg_color(menu_panel, lv_color_hex(0x111827), 0);
  lv_obj_set_style_bg_opa(menu_panel, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(menu_panel, 12, 0);
  lv_obj_set_style_border_width(menu_panel, 1, 0);
  lv_obj_set_style_border_color(menu_panel, lv_color_hex(0x1F2937), 0);
  lv_obj_set_style_pad_all(menu_panel, 12, 0);
  lv_obj_set_style_pad_column(menu_panel, 8, 0);
  lv_obj_set_flex_flow(menu_panel, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(menu_panel, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER);
  lv_obj_clear_flag(menu_panel, LV_OBJ_FLAG_SCROLLABLE);
  gallery_view->ui.menu_panel = menu_panel;

  lv_obj_t *menu_title = lv_label_create(menu_panel);
  lv_label_set_text(menu_title, app_i18n_text(APP_I18N_COMMON_MENU));
  lv_obj_set_style_text_color(menu_title, lv_color_hex(0xE5E7EB), 0);
  lv_obj_set_style_text_font(menu_title, system_get_text_font(), 0);
  lv_obj_t *back_btn = lv_btn_create(menu_panel);
  lv_obj_set_size(back_btn, 180, 30);
  lv_obj_t *back_label = lv_label_create(back_btn);
  lv_label_set_text(back_label, app_i18n_text(APP_I18N_COMMON_BACK));
  lv_obj_center(back_label);
  gallery_view->ui.menu_back_btn = back_btn;

  lv_obj_t *delete_btn = lv_btn_create(menu_panel);
  lv_obj_set_size(delete_btn, 180, 30);
  lv_obj_t *delete_label = lv_label_create(delete_btn);
  lv_label_set_text(delete_label, app_i18n_text(APP_I18N_COMMON_DELETE));
  lv_obj_center(delete_label);
  gallery_view->ui.menu_delete_btn = delete_btn;

  lv_obj_t *exit_btn = lv_btn_create(menu_panel);
  lv_obj_set_size(exit_btn, 180, 30);
  lv_obj_t *exit_label = lv_label_create(exit_btn);
  lv_label_set_text(exit_label, app_i18n_text(APP_I18N_COMMON_EXIT));
  lv_obj_center(exit_label);
  gallery_view->ui.menu_exit_btn = exit_btn;

  return gallery_view;
}

void gallery_view_delete(gallery_view_t *self) {
  if (self->index_label_timer) {
    lv_timer_del(self->index_label_timer);
    self->index_label_timer = NULL;
  }
  if (self->ui.menu_layer) {
    lv_obj_del(self->ui.menu_layer);
    self->ui.menu_layer = NULL;
  }
  free(self);
}
