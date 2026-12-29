#include "blufi_configuration_view.h"

#include "../../page/page.h"
#include "../../resource/resource_pool.h"
#include "../../utils/anim_helper/anim_helper.h"

#include "../style_utils.h"
#include "blufi_configuration.h"
#include <src/core/lv_obj.h>
#include <src/core/lv_obj_pos.h>
#include <src/core/lv_obj_style_gen.h>
#include <src/display/lv_display.h>
#include <src/layouts/flex/lv_flex.h>
#include <src/layouts/lv_layout.h>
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

blufi_configuration_view_t *blufi_configuration_view_create(lv_obj_t *root) {
  style_utils_set_root_style(root);
  blufi_configuration_view_t *blufi_configuration_view =
      (blufi_configuration_view_t *)calloc(1, sizeof(blufi_configuration_view_t));

  lv_obj_t *cont = lv_obj_create(root);
  style_utils_set_main_cont_style(cont);
  lv_obj_set_style_pad_top(cont, 10, 0);
  lv_obj_set_style_layout(cont, LV_LAYOUT_FLEX, 0);
  lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(cont, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  blufi_configuration_view->ui.cont = cont;

  lv_obj_t* qrcode = lv_image_create(cont);
  lv_image_set_src(qrcode, resource_pool_get_image("qoi_qrcode_sibo"));
  lv_obj_set_size(qrcode, 140, 140);

  lv_obj_t* label = lv_label_create(cont);
  lv_obj_center(label);
  lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_text(label, "");
  lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_set_style_text_font(label, system_get_text_font(), 0);

  blufi_configuration_view->ui.label = label;

  return blufi_configuration_view;
}

void blufi_configuration_view_delete(blufi_configuration_view_t *self) {
  free(self);
}
