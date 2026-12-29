#include "lock_screen_view.h"

#include "../../page/page.h"
#include "../../resource/resource_pool.h"
#include "../../utils/anim_helper/anim_helper.h"

#include "../style_utils.h"
#include "lock_screen.h"
#include <src/core/lv_obj.h>
#include <src/core/lv_obj_pos.h>
#include <src/core/lv_obj_style_gen.h>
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

// static void timer_cb_(lv_timer_t *t) { page_start("main"); }

// static void test_cb(void *obj, int32_t value){
//   lv_obj_set_y(obj,value);
//   printf("value:%d\n",value);
// }

static void update_timer_cb(lv_timer_t *tm) {
  lv_obj_t *clock_label = lv_timer_get_user_data(tm);
  if (true) {
    lv_label_set_text_fmt(clock_label, "%02d:%02d", system_get_time_hour(),
                          system_get_time_minute());
  } else {
    int hour = system_get_time_hour() % 12;
    if (hour == 0) {
      hour = 12;
    }
    lv_label_set_text_fmt(clock_label, "%02d:%02d", hour,
                          system_get_time_minute());
  }
}

lock_screen_view_t *lock_screen_view_create(lv_obj_t *root) {
  style_utils_set_root_style(root);
  lock_screen_view_t *lock_screen_view =
      (lock_screen_view_t *)calloc(1, sizeof(lock_screen_view_t));

  lv_obj_t *cont = lv_obj_create(root);
  style_utils_set_main_cont_style(cont);
  lock_screen_view->ui.cont = cont;

  lv_obj_t *image = lv_image_create(cont);
  lv_image_set_src(image, resource_pool_get_image("img_wallpaper"));

  /* 设置时间标题 */
  lv_obj_t *clock_label = lv_label_create(cont);
  lv_label_set_text(clock_label, "");
  lv_obj_center(clock_label);
  lv_obj_set_style_text_font(clock_label, system_get_large_number_font(), 0);
  lv_obj_set_style_text_color(clock_label, lv_color_white(), 0);

  lv_timer_t *update_timer =
      lv_timer_create(update_timer_cb, 1000, clock_label);
  lv_timer_ready(update_timer);
  lock_screen_view->update_timer = update_timer;

  return lock_screen_view;
}

void lock_screen_view_delete(lock_screen_view_t *self) {
  // if (self->ui.anim_timeline) {
  //   lv_anim_timeline_delete(self->ui.anim_timeline);
  //   self->ui.anim_timeline = NULL;
  // }
  lv_timer_delete(self->update_timer);
  free(self);
}

// void lock_screen_view_appear_anim_start(lock_screen_view_t *self, bool
// reverse) {
//   lv_anim_timeline_set_reverse(self->ui.anim_timeline, reverse);
//   lv_anim_timeline_start(self->ui.anim_timeline);
// }
