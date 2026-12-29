#include "wifi_configuration_view.h"

#include "../../page/page.h"
#include "../../resource/resource_pool.h"
#include "../../utils/anim_helper/anim_helper.h"

#include "../style_utils.h"
#include "wifi_configuration.h"
#include <src/core/lv_obj.h>
#include <src/core/lv_obj_pos.h>
#include <src/core/lv_obj_style_gen.h>
#include <src/display/lv_display.h>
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

wifi_configuration_view_t *wifi_configuration_view_create(lv_obj_t *root) {
  style_utils_set_root_style(root);
  wifi_configuration_view_t *wifi_configuration_view =
      (wifi_configuration_view_t *)calloc(1, sizeof(wifi_configuration_view_t));

  lv_obj_t *cont = lv_obj_create(root);
  style_utils_set_main_cont_style(cont);
  wifi_configuration_view->ui.cont = cont;

  lv_obj_t* label = lv_label_create(cont);
  lv_obj_center(label);
  lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_text_fmt(label, "%s",system_wifi_configuration_get_message());

  return wifi_configuration_view;
}

void wifi_configuration_view_delete(wifi_configuration_view_t *self) {
  free(self);
}
