#include "ota_upgrade_view.h"

#include "../../app_i18n.h"
#include "../../page/page.h"
#include "../../page/statusbar/statusbar.h"
#include "../../resource/font/font_awesome_symbols.h"
#include "../../resource/resource_pool.h"
#include "../../utils/anim_helper/anim_helper.h"

#include "../style_utils.h"
#include "ota_upgrade.h"
#include <src/core/lv_obj.h>
#include <src/core/lv_obj_pos.h>
#include <src/core/lv_obj_style_gen.h>
#include <src/display/lv_display.h>
#include <src/layouts/flex/lv_flex.h>
#include <src/misc/lv_anim_timeline.h>
#include <src/misc/lv_area.h>
#include <src/misc/lv_color.h>
#include <src/misc/lv_timer.h>
#include <src/misc/lv_types.h>
#include <src/widgets/image/lv_image.h>
#include <src/widgets/label/lv_label.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

ota_upgrade_view_t *ota_upgrade_view_create(lv_obj_t *root) {
  style_utils_set_root_style(root);
  ota_upgrade_view_t *ota_upgrade_view =
      (ota_upgrade_view_t *)calloc(1, sizeof(ota_upgrade_view_t));

  lv_obj_t *cont = lv_obj_create(root);
  style_utils_set_main_cont_style(cont);
  lv_obj_set_size(cont, LV_HOR_RES, LV_VER_RES);
  lv_obj_set_style_pad_top(cont, STATUS_BAR_HEIGHT, 0);
  lv_obj_set_style_layout(cont, LV_LAYOUT_FLEX, 0);
  lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(cont, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER);
  ota_upgrade_view->ui.cont = cont;

  lv_obj_t *label_icon = lv_label_create(cont);
  lv_obj_center(label_icon);
  lv_obj_set_style_text_align(label_icon, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_text(label_icon, FONT_AWESOME_DOWNLOAD);
  lv_obj_set_style_text_font(label_icon, system_get_icon_font_30(), 0);

  lv_obj_t *label_msg = lv_label_create(cont);
  // lv_obj_center(label_msg);
  lv_obj_set_style_text_align(label_msg, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_long_mode(label_msg, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(label_msg, LV_HOR_RES - 20);
  lv_label_set_text(label_msg, app_i18n_text(APP_I18N_COMMON_LOADING));
  // lv_obj_add_flag(label_msg, LV_OBJ_FLAG_HIDDEN);
  ota_upgrade_view->ui.label_msg = label_msg;

  lv_obj_t *progress_bar = lv_bar_create(cont);
  lv_obj_set_size(progress_bar, 200, 20);
  lv_bar_set_value(progress_bar, 0, LV_ANIM_OFF);
  lv_obj_add_flag(progress_bar, LV_OBJ_FLAG_HIDDEN);
  ota_upgrade_view->ui.progress_bar = progress_bar;

  // 进度文字
  lv_obj_t *progress_label = lv_label_create(cont);
  lv_obj_center(progress_label);
  lv_obj_set_style_text_align(progress_label, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_text(progress_label, "");
  lv_obj_add_flag(progress_label, LV_OBJ_FLAG_HIDDEN);
  ota_upgrade_view->ui.progress_label = progress_label;

  return ota_upgrade_view;
}

void ota_upgrade_view_delete(ota_upgrade_view_t *self) { free(self); }
