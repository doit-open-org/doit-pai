#include "startup_view.h"

#include "../../resource/font/font_awesome_symbols.h"
#include "../../resource/resource_pool.h"
#include "../../system.h"
#include "../../utils/anim_helper/anim_helper.h"

#include "../style_utils.h"
#include "startup.h"
#include <src/core/lv_obj_pos.h>
#include <src/core/lv_obj_style_gen.h>
#include <src/misc/lv_anim_timeline.h>
#include <src/misc/lv_area.h>
#include <src/misc/lv_color.h>
#include <src/widgets/image/lv_image.h>
#include <src/widgets/label/lv_label.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static startup_view_t *startup_view = NULL;

void anim_set_opa(lv_obj_t *obj, uint8_t opa) {
  lv_obj_set_style_opa(obj, opa, 0);
}

startup_view_t *startup_view_create(lv_obj_t *root) {
  startup_view = (startup_view_t *)malloc(sizeof(startup_view_t));
  memset(startup_view, 0, sizeof(startup_view_t));

  style_utils_set_root_style(root);
  lv_obj_set_style_bg_color(root, lv_color_black(), 0);

  lv_obj_t *cont = lv_obj_create(root);
  style_utils_set_main_cont_style(cont);
  lv_obj_set_style_bg_color(cont, lv_color_black(), 0);
  startup_view->ui.cont = cont;

  lv_obj_t *logo = lv_image_create(cont);
#ifdef ESP_PLATFORM
  if (system_is_4g_supported()) {
    lv_image_set_src(logo, resource_pool_get_image("qoi_startup_white"));
  } else {
    lv_image_set_src(logo, resource_pool_get_image("qoi_startup_blue"));
  }
#else
  if (system_is_4g_supported()) {
    lv_image_set_src(logo, "A:../../../icon_png/startup_white.png");
  } else {
    lv_image_set_src(logo, "A:../../../icon_png/startup_blue.png");
  }
#endif
  // lv_obj_set_size(logo, LV_HOR_RES, LV_VER_RES);
  lv_obj_center(logo);

  // lv_obj_t *label = lv_label_create(cont);
  // lv_obj_set_style_text_font(label, system_get_large_number_font(), 0);
  // // lv_label_set_text(label, "\uf5b8");
  // lv_label_set_text(label, "Hello");
  // lv_obj_set_style_text_color(label, lv_color_white(), 0);
  // lv_obj_align(label, LV_ALIGN_CENTER, 0, 0);

  startup_view->ui.logo = cont;

  startup_view->ui.anim_timeline = lv_anim_timeline_create();

  lv_anim_timeline_wrapper_t wrapper[] = {
      {0, startup_view->ui.logo, (lv_anim_exec_xcb_t)anim_set_opa, 0, 255,
       STARTUP_DURATION / 2, lv_anim_path_ease_in, false},
      {STARTUP_DURATION / 2, startup_view->ui.logo,
       (lv_anim_exec_xcb_t)anim_set_opa, 255, 0, STARTUP_DURATION / 2,
       lv_anim_path_ease_out, false},
      LV_ANIM_TIMELINE_WRAPPER_END};

  lv_anim_timeline_add_wrapper(startup_view->ui.anim_timeline, wrapper);

  return startup_view;
}

void startup_view_delete(void) {
  if (startup_view->ui.anim_timeline) {
    lv_anim_timeline_delete(startup_view->ui.anim_timeline);
    startup_view->ui.anim_timeline = NULL;
  }
}

void startup_view_appear_anim_start(bool reverse) {
  lv_anim_timeline_set_reverse(startup_view->ui.anim_timeline, reverse);
  lv_anim_timeline_start(startup_view->ui.anim_timeline);
}
