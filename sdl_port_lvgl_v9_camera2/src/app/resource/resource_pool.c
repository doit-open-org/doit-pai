#include "resource_pool.h"

#include "../app_config.h"
#include "../system.h"
#include "../utils/resource_manager/resource_manager.h"
#include <src/misc/lv_types.h>
#include <stdint.h>

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl/lvgl.h"
#endif

#define IMPORT_FONT(name)                                                      \
  do {                                                                         \
    LV_FONT_DECLARE(font_##name)                                               \
    rm_add_rescoure(g_font_manager, #name, (void *)&font_##name);              \
  } while (0)

#define IMPORT_IMG(name)                                                       \
  do {                                                                         \
    LV_IMG_DECLARE(name)                                                       \
    rm_add_rescoure(g_image_manager, #name, (void *)&name);                    \
  } while (0)

rescoure_manager_t *g_font_manager = NULL;
rescoure_manager_t *g_image_manager = NULL;

void resource_pool_init(void) {
  g_font_manager = resource_manager_create();
  g_image_manager = resource_manager_create();

  // #ifdef DEBUG_USE_SYMPLE_FONT
  //   // LV_FONT_DECLARE(font_noto_thin_16_1_no_korean_no_arab)
  //   // rm_add_rescoure(g_font_manager, "noto_regular_16_2",
  //   //                 (void *)&font_noto_thin_16_1_no_korean_no_arab);
  //   LV_FONT_DECLARE(font_puhui_basic_20_4)
  //   rm_add_rescoure(g_font_manager, "noto_regular_16_2",
  //                   (void *)&font_puhui_basic_20_4);
  //   // LV_FONT_DECLARE(font_puhui_common_20_2_no_compress)
  //   // rm_add_rescoure(g_font_manager, "noto_regular_16_2",
  //   //                 (void *)&font_puhui_common_20_2_no_compress);
  // #else
  //   LV_FONT_DECLARE(font_noto_regular_16_4)
  //   rm_add_rescoure(g_font_manager, "noto_regular_16_2",
  //                   (void *)&font_noto_regular_16_4);
  // #endif
  // IMPORT_FONT(noto_regular_14_4);
  // IMPORT_FONT(noto_regular_16_1);
  // IMPORT_FONT(noto_regular_14_1);
  // IMPORT_FONT(noto_regular_24_4);

  // IMPORT_FONT(noto_thin_16_4);
  // IMPORT_FONT(noto_thin_14_4);
  // IMPORT_FONT(noto_thin_16_1);
  // IMPORT_FONT(noto_thin_14_1);

  // IMPORT_FONT(din2014_16_4);
  // IMPORT_FONT(din2014_24_4);
  // IMPORT_FONT(din2014_30_4);
  // IMPORT_FONT(din2014_50_4);
  // IMPORT_FONT(din2014_60_4);
  // IMPORT_FONT(din2014_100_4);

  // LV_FONT_DECLARE(font_din2014_100_4_english)
  // rm_add_rescoure(g_font_manager, "din2014_100_4",
  //                 (void *)&font_din2014_100_4_english);
  // IMPORT_FONT(diner_60_4);
  // IMPORT_FONT(diner_50_4);
  // IMPORT_FONT(diner_40_4);
  // IMPORT_FONT(fa_regular_16_4);
  // IMPORT_FONT(awesome_16_4);
  LV_FONT_DECLARE(font_awesome_20_2)
  rm_add_rescoure(g_font_manager, "awesome_16_4",
                  (void *)&font_awesome_20_2);
  // IMPORT_FONT(fa_regular_30_4);
  // IMPORT_FONT(fa_regular_50_4);
  // IMPORT_FONT(fa_regular_60_4);

  // extern const lv_font_t font_noto_regular_16_4;
  // rm_set_default(g_font_manager, (void *)&font_noto_regular_16_4);

  // IMPORT_IMG(img_wallpaper);
  // IMPORT_IMG(icon_ai_chat);
  // IMPORT_IMG(icon_camera);
  // IMPORT_IMG(icon_camera_realtime);
  // IMPORT_IMG(icon_music);
  // IMPORT_IMG(icon_settings);
  // IMPORT_IMG(icon_recorder);
  // IMPORT_IMG(icon_gallery);
  // IMPORT_IMG(gif_staticstate);
  // IMPORT_IMG(gif_happy);
  // IMPORT_IMG(gif_sad);
  // IMPORT_IMG(gif_anger);
  // IMPORT_IMG(gif_confuse);
  // IMPORT_IMG(gif_scare);

  // IMPORT_IMG(vpg_surprised);
  // IMPORT_IMG(vpg_happy);
  // IMPORT_IMG(vpg_sad);
  // IMPORT_IMG(vpg_cry);
  // IMPORT_IMG(vpg_neutral);
  // IMPORT_IMG(vpg_angry);

  // IMPORT_IMG(vpg_pink_girl_angry);
  // IMPORT_IMG(vpg_pink_girl_happy);
  // IMPORT_IMG(vpg_pink_girl_neutral);
  // IMPORT_IMG(vpg_pink_girl_sad);
  // IMPORT_IMG(vpg_pink_girl_surprised);
  // IMPORT_IMG(vpg_pink_girl_think);

  IMPORT_IMG(vpg_lxh_neutral);
  IMPORT_IMG(vpg_lxh_happy);
  IMPORT_IMG(vpg_lxh_sad);
  IMPORT_IMG(vpg_lxh_angry);
  IMPORT_IMG(vpg_lxh_shocked);
  IMPORT_IMG(vpg_lxh_think);

  IMPORT_IMG(qoi_camera);
  IMPORT_IMG(qoi_camera_chat);
  IMPORT_IMG(qoi_ai_chat);
  IMPORT_IMG(qoi_ai_chat_text);
  IMPORT_IMG(qoi_gallery);
  IMPORT_IMG(qoi_music);
#ifdef CONFIG_APP_ENABLE_GAMES
  IMPORT_IMG(qoi_flappy_bird);
  IMPORT_IMG(qoi_jumping);
  IMPORT_IMG(qoi_plane_shooter);
  IMPORT_IMG(qoi_mastermind);
  IMPORT_IMG(qoi_tetris);
  IMPORT_IMG(qoi_brick_breaker);
  IMPORT_IMG(qoi_pals);
#endif

  IMPORT_IMG(qoi_settings);
#ifdef CONFIG_APP_ENABLE_GAMES
  IMPORT_IMG(qoi_game);
#endif
  IMPORT_IMG(qoi_back);
  IMPORT_IMG(qoi_usb_msc);

  IMPORT_IMG(qoi_qrcode_sibo);

  if (system_is_4g_supported()) {
    IMPORT_IMG(qoi_startup_white);
  } else {
    IMPORT_IMG(qoi_startup_blue);
  }

  rm_add_rescoure(g_font_manager, "emoji_64",
                  (void *)system_get_emoji_font_64());
}

void resource_pool_deinit(void) {}

lv_font_t *resource_pool_get_font(const char *name) {
  return rm_get_rescoure(g_font_manager, name);
}

const void *resource_pool_get_image(const char *name) {
  return rm_get_rescoure(g_image_manager, name);
}
