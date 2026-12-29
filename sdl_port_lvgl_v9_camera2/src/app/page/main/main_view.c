#include "main_view.h"

#include "../../app_i18n.h"
#include "../../resource/resource_pool.h"
#include "../../utils/anim_helper/anim_helper.h"
#include "../statusbar/statusbar.h"
#include "../ai_chat_floating/ai_chat_floating.h"
#include "../dialog_yes_no/dialog_yes_no.h"

#include "../style_utils.h"
#include "main.h"
#include "main_config.h"
#include <math.h>
#include <src/core/lv_obj.h>
#include <src/core/lv_obj_pos.h>
#include <src/core/lv_obj_style_gen.h>
#include <src/display/lv_display.h>
#include <src/misc/lv_anim.h>
#include <src/misc/lv_anim_timeline.h>
#include <src/misc/lv_area.h>
#include <src/misc/lv_color.h>
#include <src/misc/lv_timer.h>
#include <src/misc/lv_types.h>
#include <src/widgets/button/lv_button.h>
#include <src/widgets/image/lv_image.h>
#include <src/widgets/label/lv_label.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void set_sub_cont_size(main_view_t *view) {
  lv_obj_t *conts[3] = {};
  lv_obj_t *cont_subs[3] = {};
  // 强制刷新位置，防止设了但没更新
  lv_obj_refr_pos(view->ui.cont_1);
  lv_obj_refr_pos(view->ui.cont_2);
  lv_obj_refr_pos(view->ui.cont_3);
  int32_t cont_1_x = lv_obj_get_x(view->ui.cont_1);
  int32_t cont_2_x = lv_obj_get_x(view->ui.cont_2);
  int32_t cont_3_x = lv_obj_get_x(view->ui.cont_3);
  if (cont_1_x < cont_2_x && cont_2_x < cont_3_x) {
    conts[0] = view->ui.cont_1;
    conts[1] = view->ui.cont_2;
    conts[2] = view->ui.cont_3;
    cont_subs[0] = view->ui.cont_1_image;
    cont_subs[1] = view->ui.cont_2_image;
    cont_subs[2] = view->ui.cont_3_image;
  } else if (cont_2_x < cont_3_x && cont_3_x < cont_1_x) {
    conts[0] = view->ui.cont_2;
    conts[1] = view->ui.cont_3;
    conts[2] = view->ui.cont_1;
    cont_subs[0] = view->ui.cont_2_image;
    cont_subs[1] = view->ui.cont_3_image;
    cont_subs[2] = view->ui.cont_1_image;
  } else if (cont_3_x < cont_1_x && cont_1_x < cont_2_x) {
    conts[0] = view->ui.cont_3;
    conts[1] = view->ui.cont_1;
    conts[2] = view->ui.cont_2;
    cont_subs[0] = view->ui.cont_3_image;
    cont_subs[1] = view->ui.cont_1_image;
    cont_subs[2] = view->ui.cont_2_image;
  }
  cont_1_x = lv_obj_get_x(conts[0]);
  cont_2_x = lv_obj_get_x(conts[1]);
  cont_3_x = lv_obj_get_x(conts[2]);
  int32_t center_x = (LV_HOR_RES / 2 - CONT_WIDTH / 2);
  int32_t cont_1_delta = CONT_WIDTH * 3 / 2 - abs(center_x - cont_1_x);
  int32_t cont_2_delta = CONT_WIDTH * 3 / 2 - abs(center_x - cont_2_x);
  int32_t cont_3_delta = CONT_WIDTH * 3 / 2 - abs(center_x - cont_3_x);

  float scale_0 = fabs((float)cont_1_delta / (CONT_WIDTH * 3.0 / 2));
  float scale_1 = fabs((float)cont_2_delta / (CONT_WIDTH * 3.0 / 2));
  float scale_2 = fabs((float)cont_3_delta / (CONT_WIDTH * 3.0 / 2));
  // PM_LOG_INFO("scale_0:%f,scale_1:%f,scale_2:%f", scale_0, scale_1, scale_2);

  // lv_obj_set_width(cont_subs[0], 90 + (CONT_WIDTH - 90) *
  //                                         (cont_1_delta / CONT_WIDTH * 3 /
  //                                         2));
  // lv_obj_set_width(cont_subs[1], 90 + (CONT_WIDTH - 90) *
  //                                         (cont_2_delta / CONT_WIDTH * 3 /
  //                                         2));
  // lv_obj_set_width(cont_subs[2], 90 + (CONT_WIDTH - 90) *
  //                                         (cont_3_delta / CONT_WIDTH * 3 /
  //                                         2));
  // lv_obj_set_height(cont_subs[0], 90 + (CONT_WIDTH - 90) *
  //                                          (cont_1_delta / CONT_WIDTH * 3 /
  //                                          2));
  // lv_obj_set_height(cont_subs[1], 90 + (CONT_WIDTH - 90) *
  //                                          (cont_2_delta / CONT_WIDTH * 3 /
  //                                          2));
  // lv_obj_set_height(cont_subs[2], 90 + (CONT_WIDTH - 90) *
  //                                          (cont_3_delta / CONT_WIDTH * 3 /
  //                                          2));

  lv_image_set_scale(cont_subs[0], 128 + 128 * scale_0);
  lv_image_set_scale(cont_subs[1], 128 + 128 * scale_1);
  lv_image_set_scale(cont_subs[2], 128 + 128 * scale_2);

  int scale_0_image = lv_image_get_scale(cont_subs[0]);
  int scale_1_image = lv_image_get_scale(cont_subs[1]);
  int scale_2_image = lv_image_get_scale(cont_subs[2]);
  // PM_LOG_INFO("scale_0_i:%d,scale_1_i:%d,scale_2_i:%d", scale_0_image,
  //             scale_1_image, scale_2_image);
}

static void exec_swipe_to_left(void *obj, int32_t value) {
  // PM_LOG_INFO("swip value:%d", (int)value);
  main_view_t *view = (main_view_t *)obj;
  bool is_reverse = lv_anim_timeline_get_reverse(view->anim_timeline);
  int32_t delta;
  delta = value - view->last_anim_value;

  // PM_LOG_INFO("delta:%d, value:%d", (int)delta, (int)value);
  if (delta == 0) {
    return;
  }
  // 排顺序
  int32_t cont_1_x = lv_obj_get_x(view->ui.cont_1);
  int32_t cont_2_x = lv_obj_get_x(view->ui.cont_2);
  int32_t cont_3_x = lv_obj_get_x(view->ui.cont_3);
  lv_obj_t *conts[3] = {};
  lv_obj_t *images[3] = {};
  lv_obj_t *labels[3] = {};
  if (cont_1_x < cont_2_x && cont_2_x < cont_3_x) {
    conts[0] = view->ui.cont_1;
    conts[1] = view->ui.cont_2;
    conts[2] = view->ui.cont_3;

    images[0] = view->ui.cont_1_image;
    images[1] = view->ui.cont_2_image;
    images[2] = view->ui.cont_3_image;

    labels[0] = view->ui.cont_1_label;
    labels[1] = view->ui.cont_2_label;
    labels[2] = view->ui.cont_3_label;
  } else if (cont_2_x < cont_3_x && cont_3_x < cont_1_x) {
    conts[0] = view->ui.cont_2;
    conts[1] = view->ui.cont_3;
    conts[2] = view->ui.cont_1;

    images[0] = view->ui.cont_2_image;
    images[1] = view->ui.cont_3_image;
    images[2] = view->ui.cont_1_image;

    labels[0] = view->ui.cont_2_label;
    labels[1] = view->ui.cont_3_label;
    labels[2] = view->ui.cont_1_label;
  } else if (cont_3_x < cont_1_x && cont_1_x < cont_2_x) {
    conts[0] = view->ui.cont_3;
    conts[1] = view->ui.cont_1;
    conts[2] = view->ui.cont_2;

    images[0] = view->ui.cont_3_image;
    images[1] = view->ui.cont_1_image;
    images[2] = view->ui.cont_2_image;

    labels[0] = view->ui.cont_3_label;
    labels[1] = view->ui.cont_1_label;
    labels[2] = view->ui.cont_2_label;
  }
  cont_1_x = lv_obj_get_x(conts[0]);
  cont_2_x = lv_obj_get_x(conts[1]);
  cont_3_x = lv_obj_get_x(conts[2]);
  lv_obj_set_x(conts[0], cont_1_x - delta);
  lv_obj_set_x(conts[1], cont_2_x - delta);
  lv_obj_set_x(conts[2], cont_3_x - delta);
  cont_1_x = cont_1_x - delta;
  cont_2_x = cont_2_x - delta;
  cont_3_x = cont_3_x - delta;
  if (is_reverse == false) {
    if (cont_1_x + CONT_WIDTH <= 0) {
      // 当出了范围，就换位置，然后切图
      cont_1_x = cont_3_x + CONT_WIDTH * 3 / 2;
      lv_obj_set_x(conts[0], cont_1_x);
      int next_index = (view->current_select_index + 2) % ITEM_SIZE;
      // 切换图标
      lv_image_set_src(images[0], view->imgs[next_index]);
      lv_label_set_text(labels[0], view->texts[next_index]);
      view->current_select_index += 1;
      view->current_select_index %= ITEM_SIZE;
      // printf("index:%d\n", (int)view->current_select_index);
    }

    view->last_anim_value = value;
    if (value >= CONT_WIDTH * 3 / 2) {
      view->last_anim_value = CONT_WIDTH * 3 / 2;
      // PM_LOG_INFO("end");
    }
  } else {
    if (cont_3_x >= LV_HOR_RES) {
      // 当出了范围，就换位置，然后切图
      cont_3_x = cont_1_x - CONT_WIDTH * 3 / 2;
      lv_obj_set_x(conts[2], cont_3_x);
      int next_index = view->current_select_index - 2;
      next_index =
          next_index < 0 ? ITEM_SIZE + next_index : next_index % ITEM_SIZE;
      // 切换图标
      lv_image_set_src(images[2], view->imgs[next_index]);
      lv_label_set_text(labels[2], view->texts[next_index]);
      view->current_select_index -= 1;
      if (view->current_select_index < 0) {
        view->current_select_index = ITEM_SIZE - 1;
      } else {
        view->current_select_index %= ITEM_SIZE;
      }
      // printf("index:%d\n", (int)view->current_select_index);
    }
    view->last_anim_value = value;
    if (value <= 0) {
      view->last_anim_value = 0;
      // PM_LOG_INFO("end");
    }
  }
  set_sub_cont_size(view);
}

static void set_cont_style(lv_obj_t *cont) {
  lv_obj_set_style_border_width(cont, 0, 0);
  lv_obj_set_style_radius(cont, 0, 0);
  lv_obj_set_style_pad_all(cont, 0, 0);
  lv_obj_set_style_bg_opa(cont, LV_OPA_MIN, 0);
}

static void set_sub_cont_style(lv_obj_t *cont) {
  lv_obj_set_size(cont, CONT_WIDTH, CONT_WIDTH);
  lv_obj_set_style_border_width(cont, 0, 0);
  // lv_obj_set_style_radius(cont, 18, 0);
  lv_obj_set_style_bg_opa(cont, 0, 0);
  lv_obj_remove_flag(cont, LV_OBJ_FLAG_SCROLLABLE);
}

static void set_label_style(lv_obj_t *label) {
  lv_obj_align(label, LV_ALIGN_BOTTOM_MID, 0, 0);
  // lv_obj_set_style_text_color(label, lv_color_white(), 0);
}

// static void update_timer_cb(lv_timer_t *timer) {
//   main_view_t *view = (main_view_t *)lv_timer_get_user_data(timer);
//   if (view && view->anim_timeline) {
//     lv_anim_refr_now(); // 强制刷新，不然的话，在esp32上动画刷新频率会很低
//   }
// }

// static void dialog_cb(dialog_yes_no_result_t result, void *user_data) {
//   if (result == DIALOG_YES_NO_RESULT_YES) {
//     PM_LOG_INFO("User selected YES");
//   } else {
//     PM_LOG_INFO("User selected NO");
//   }
// }

main_view_t *main_view_create(lv_obj_t *root) {
  style_utils_set_root_style(root);
  main_view_t *main_view = (main_view_t *)malloc(sizeof(main_view_t));
  memset(main_view, 0, sizeof(main_view_t));
  const int default_index_offset = 1;
  main_view->current_select_index = 1 + default_index_offset;
  const lv_image_dsc_t *images[] = {resource_pool_get_image("icon_ai_chat"),
                                    resource_pool_get_image("icon_music"),
                                    resource_pool_get_image("icon_camera"),
                                    // resource_pool_get_image("icon_camera_chat"),
                                    resource_pool_get_image("icon_gallery"),
#ifdef CONFIG_APP_ENABLE_GAMES
                                    resource_pool_get_image("qoi_game"),
#endif
                                    resource_pool_get_image("icon_settings")};
  const char *texts[] = {
      app_i18n_text(APP_I18N_MAIN_AI_CHAT),
      app_i18n_text(APP_I18N_MAIN_MUSIC),
      app_i18n_text(APP_I18N_MAIN_AI_CAMERA),
      app_i18n_text(APP_I18N_MAIN_GALLERY),
#ifdef CONFIG_APP_ENABLE_GAMES
      app_i18n_text(APP_I18N_MAIN_GAME),
#endif
      app_i18n_text(APP_I18N_MAIN_SETTINGS),
  };
  for (int i = 0; i < ITEM_SIZE; i++) {
    main_view->imgs[i] = images[i];
    main_view->texts[i] = texts[i];
  }

  lv_obj_t *cont = lv_obj_create(root);
  style_utils_set_main_cont_style(cont);
  lv_obj_set_style_pad_top(cont, STATUS_BAR_HEIGHT, 0);
  main_view->ui.cont = cont;

  lv_obj_t *cont_1 = lv_obj_create(cont);
  lv_obj_set_size(cont_1, CONT_WIDTH, CONT_HEIGHT);
  lv_obj_set_y(cont_1, (LV_VER_RES - STATUS_BAR_HEIGHT) / 2 - CONT_HEIGHT / 2);
  lv_obj_set_x(cont_1, LV_HOR_RES / 2 - 2 * CONT_WIDTH);
  set_cont_style(cont_1);
  main_view->ui.cont_1 = cont_1;

  lv_obj_t *cont_1_sub = lv_obj_create(cont_1);
  set_sub_cont_style(cont_1_sub);
  main_view->ui.cont_1_sub = cont_1_sub;

  lv_obj_t *cont_1_image = lv_image_create(cont_1_sub);
  lv_image_set_src(cont_1_image, main_view->imgs[default_index_offset]);
  lv_image_set_scale(cont_1_image, 128);
  lv_obj_center(cont_1_image);
  main_view->ui.cont_1_image = cont_1_image;

  lv_obj_t *cont_1_label = lv_label_create(cont_1);
  lv_label_set_text(cont_1_label, main_view->texts[default_index_offset]);
  set_label_style(cont_1_label);
  main_view->ui.cont_1_label = cont_1_label;

  lv_obj_t *cont_2 = lv_obj_create(cont);
  lv_obj_set_size(cont_2, CONT_WIDTH, CONT_HEIGHT);
  lv_obj_set_y(cont_2, (LV_VER_RES - STATUS_BAR_HEIGHT) / 2 - CONT_HEIGHT / 2);
  lv_obj_set_x(cont_2, LV_HOR_RES / 2 - CONT_WIDTH / 2);
  set_cont_style(cont_2);
  main_view->ui.cont_2 = cont_2;

  lv_obj_t *cont_2_sub = lv_obj_create(cont_2);
  set_sub_cont_style(cont_2_sub);
  main_view->ui.cont_2_sub = cont_2_sub;

  lv_obj_t *cont_2_image = lv_image_create(cont_2_sub);
  lv_image_set_src(cont_2_image, main_view->imgs[default_index_offset + 1]);
  lv_image_set_scale(cont_2_image, 256);
  lv_obj_center(cont_2_image);
  main_view->ui.cont_2_image = cont_2_image;

  lv_obj_t *cont_2_label = lv_label_create(cont_2);
  lv_label_set_text(cont_2_label, main_view->texts[default_index_offset + 1]);
  set_label_style(cont_2_label);
  main_view->ui.cont_2_label = cont_2_label;

  lv_obj_t *cont_3 = lv_obj_create(cont);
  lv_obj_set_size(cont_3, CONT_WIDTH, CONT_HEIGHT);
  lv_obj_set_y(cont_3, (LV_VER_RES - STATUS_BAR_HEIGHT) / 2 - CONT_HEIGHT / 2);
  lv_obj_set_x(cont_3, LV_HOR_RES / 2 + CONT_WIDTH);
  set_cont_style(cont_3);
  main_view->ui.cont_3 = cont_3;

  lv_obj_t *cont_3_sub = lv_obj_create(cont_3);
  set_sub_cont_style(cont_3_sub);
  main_view->ui.cont_3_sub = cont_3_sub;

  lv_obj_t *cont_3_image = lv_image_create(cont_3_sub);
  lv_image_set_src(cont_3_image, main_view->imgs[default_index_offset + 2]);
  lv_image_set_scale(cont_3_image, 128);
  lv_obj_center(cont_3_image);
  main_view->ui.cont_3_image = cont_3_image;

  lv_obj_t *cont_3_label = lv_label_create(cont_3);
  lv_label_set_text(cont_3_label, main_view->texts[default_index_offset + 2]);
  set_label_style(cont_3_label);
  main_view->ui.cont_3_label = cont_3_label;

  lv_anim_timeline_t *timeline = lv_anim_timeline_create();
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, (void *)(main_view));
  lv_anim_set_values(&a, 0, CONT_WIDTH * 3 / 2);
  lv_anim_set_exec_cb(&a, exec_swipe_to_left);
  lv_anim_set_duration(&a, 500);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
  lv_anim_set_early_apply(&a, true);
  lv_anim_timeline_add(timeline, 0, &a);

  main_view->anim_timeline = timeline;

  // lv_timer_t *update_timer = lv_timer_create(update_timer_cb, 66, main_view);
  // lv_timer_ready(update_timer);
  // main_view->update_timer = update_timer;

  // dialog_yes_no_open("提示", "是否删除这张照片？", dialog_cb, NULL);
  return main_view;
}

void main_view_delete(main_view_t *self) {
  if (self->anim_timeline) {
    lv_anim_timeline_delete(self->anim_timeline);
    self->anim_timeline = NULL;
  }
  // if (self->update_timer) {
  //   lv_timer_delete(self->update_timer);
  //   self->update_timer = NULL;
  // }
  free(self);
}
