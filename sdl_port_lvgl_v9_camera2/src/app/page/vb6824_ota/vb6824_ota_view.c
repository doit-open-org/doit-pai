#include "vb6824_ota_view.h"

#include "../../page/page.h"
#include "../../resource/resource_pool.h"
#include "../../utils/anim_helper/anim_helper.h"

#include "../style_utils.h"
#include "vb6824_ota.h"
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

vb6824_ota_view_t *vb6824_ota_view_create(lv_obj_t *root) {
  style_utils_set_root_style(root);
  vb6824_ota_view_t *vb6824_ota_view =
      (vb6824_ota_view_t *)calloc(1, sizeof(vb6824_ota_view_t));

  lv_obj_t *cont = lv_obj_create(root);
  style_utils_set_main_cont_style(cont);
  vb6824_ota_view->ui.cont = cont;

  lv_obj_t *label = lv_label_create(cont);
  lv_obj_center(label);
  lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_text(label, system_vb6824_ota_get_message());
  vb6824_ota_view->ui.label = label;

  return vb6824_ota_view;
}

void vb6824_ota_view_delete(vb6824_ota_view_t *self) { free(self); }
