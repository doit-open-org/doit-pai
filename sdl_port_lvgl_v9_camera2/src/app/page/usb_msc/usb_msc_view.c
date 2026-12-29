#include "usb_msc_view.h"

#include "../../app_i18n.h"
#include "../../page/page.h"
#include "../../resource/resource_pool.h"
#include "../../utils/anim_helper/anim_helper.h"

#include "../style_utils.h"
#include "usb_msc.h"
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

#define FONT_AWESOME_USB_DRIVE "\xef\xa3\xa9"

usb_msc_view_t *usb_msc_view_create(lv_obj_t *root) {
  style_utils_set_root_style(root);
  usb_msc_view_t *usb_msc_view =
      (usb_msc_view_t *)calloc(1, sizeof(usb_msc_view_t));

  lv_obj_t *cont = lv_obj_create(root);
  style_utils_set_main_cont_style(cont);
  lv_obj_set_style_pad_top(cont, 10, 0);
  lv_obj_set_style_layout(cont, LV_LAYOUT_FLEX, 0);
  lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(cont, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  usb_msc_view->ui.cont = cont;

  // lv_obj_t* qrcode = lv_image_create(cont);
  // lv_image_set_src(qrcode, resource_pool_get_image("qoi_qrcode_sibo"));
  // lv_obj_set_size(qrcode, 140, 140);
  lv_obj_t* icon = lv_label_create(cont);
  lv_obj_set_style_text_font(icon, system_get_icon_font_30(), 0);
  lv_label_set_text_fmt(icon, "%s", FONT_AWESOME_USB_DRIVE);

  lv_obj_t* label = lv_label_create(cont);
  lv_obj_center(label);
  lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_text(label, app_i18n_text(APP_I18N_USB_MSC_MESSAGE));
  lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_set_style_text_font(label, system_get_text_font(), 0);

  usb_msc_view->ui.label = label;

  return usb_msc_view;
}

void usb_msc_view_delete(usb_msc_view_t *self) {
  free(self);
}
