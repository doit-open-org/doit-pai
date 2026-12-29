// app_floating_menu.c
#include "app_floating_menu.h"
#include "../../app_config.h"
#include "../../app_i18n.h"
#ifdef CONFIG_APP_ENABLE_GAMES
#include "../../anti_addiction.h"
#endif
#include "../../page/page.h"
#include "../../resource/resource_pool.h"
#include "../../system.h"
#include "../../utils/page_manager/inc/page_manager.h"
#include "../statusbar/statusbar.h"
#include "../style_utils.h"
#include "../toast/toast.h"
#include "../volume_bar/volume_bar.h"
#include "lvgl.h"
#include <src/core/lv_obj.h>
#include <src/core/lv_obj_event.h>
#include <src/core/lv_obj_pos.h>
#include <src/core/lv_obj_style.h>
#include <src/core/lv_obj_style_gen.h>
#include <src/display/lv_display.h>
#include <src/layouts/flex/lv_flex.h>
#include <src/misc/lv_anim_timeline.h>
#include <src/misc/lv_area.h>
#include <src/misc/lv_color.h>
#include <src/misc/lv_event.h>
#include <src/misc/lv_text.h>
#include <src/misc/lv_timer.h>
#include <src/misc/lv_types.h>
#include <src/widgets/image/lv_image.h>
#include <src/widgets/label/lv_label.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  lv_obj_t *cont;
  lv_obj_t *list_cont;    // 列表容器
  lv_obj_t *items[3];     // 只显示3个列表项
  int selected_index;     // 当前选中项索引(0-3)
  int display_indices[3]; // 当前显示的3个项的索引

  int32_t items_init_y[3];
  lv_anim_timeline_t *timeline;
  bool in_game_menu; // 是否在游戏子菜单中
} cont_t;

static cont_t view;

static const int ITEM_SPACING = 10;
static const int ITEM_HEIGHT = 55;

// usb_msc的索引位置,为了在没有sd卡插入的情况下排除usb_msc,这里是最后一个
#define USB_MSC_INDEX (sizeof(menu_item_icons) / sizeof(menu_item_icons[0]) - 1) - 1
#define GAME_INDEX 5

// 菜单项文本（主菜单）
static const char *menu_item_icons[] = {
    "qoi_ai_chat_text", "qoi_ai_chat", "qoi_camera",
    // "qoi_camera_chat",
    "qoi_gallery", "qoi_music",
#ifdef CONFIG_APP_ENABLE_GAMES
    "qoi_game",
#endif
    "qoi_usb_msc", "qoi_settings"};
static const char *page_name_items[] = {"ai_chat_text", "ai_chat", "camera",
                                        // "camera_chat",
                                        "gallery", "music",
#ifdef CONFIG_APP_ENABLE_GAMES
                                        "game",
#endif
                                        "usb_msc", "settings"};
static const app_i18n_key_t page_show_name_keys[] = {
    APP_I18N_FLOATING_AI_TEXT_CHAT, APP_I18N_FLOATING_AI_CHAT,
    APP_I18N_FLOATING_CAMERA,
                                             // "视频聊天",
    APP_I18N_FLOATING_GALLERY, APP_I18N_MAIN_MUSIC,
#ifdef CONFIG_APP_ENABLE_GAMES
    APP_I18N_MAIN_GAME,
#endif
    APP_I18N_FLOATING_USB_MSC, APP_I18N_MAIN_SETTINGS};

#ifdef CONFIG_APP_ENABLE_GAMES
// // 游戏子菜单项
// static const char *game_item_icons[] = {"qoi_back",         "qoi_flappy_bird",
//                                         "qoi_jumping",      "qoi_plane_shooter",
//                                         "qoi_mastermind",   "qoi_tetris",
//                                         "qoi_brick_breaker", "qoi_pals"};
// 游戏子菜单项
static const char *game_item_icons[] = {"qoi_back",         "qoi_flappy_bird",
                                        "qoi_jumping",      "qoi_plane_shooter",
                                        "qoi_mastermind",   "qoi_tetris",
                                        "qoi_brick_breaker"};

// static const char *game_page_name_items[] = {
//     "back",       "flappy_bird", "jumping",      "plane_shooter",
//     "mastermind", "tetris",      "brick_breaker", "virtual_pet"};
static const char *game_page_name_items[] = {
    "back",       "flappy_bird", "jumping",      "plane_shooter",
    "mastermind", "tetris",      "brick_breaker"};
// static const app_i18n_key_t game_page_show_name_keys[] = {
//     APP_I18N_COMMON_BACK, APP_I18N_FLOATING_FLAPPY_BIRD,
//     APP_I18N_FLOATING_JUMPING, APP_I18N_FLOATING_PLANE_SHOOTER,
//     APP_I18N_FLOATING_MASTERMIND, APP_I18N_FLOATING_TETRIS,
//     APP_I18N_FLOATING_BRICK_BREAKER, APP_I18N_FLOATING_VIRTUAL_PET};
static const app_i18n_key_t game_page_show_name_keys[] = {
    APP_I18N_COMMON_BACK, APP_I18N_FLOATING_FLAPPY_BIRD,
    APP_I18N_FLOATING_JUMPING, APP_I18N_FLOATING_PLANE_SHOOTER,
    APP_I18N_FLOATING_MASTERMIND, APP_I18N_FLOATING_TETRIS,
    APP_I18N_FLOATING_BRICK_BREAKER};
#endif

#ifndef ESP_PLATFORM
static const char *menu_item_icons_files[] = {
    "A:../../../icon_png/55x55/ai_chat_text.png",
    "A:../../../icon_png/55x55/ai_chat.png",
    "A:../../../icon_png/55x55/camera.png",
    // "A:../../../icon_png/55x55/camera_chat.png",
    "A:../../../icon_png/55x55/gallery.png",
    "A:../../../icon_png/55x55/music.png",
#ifdef CONFIG_APP_ENABLE_GAMES
    "A:../../../icon_png/55x55/game.png",
#endif
    "A:../../../icon_png/55x55/usb_msc.png",
    "A:../../../icon_png/55x55/settings.png"};
#ifdef CONFIG_APP_ENABLE_GAMES
static const char *game_item_icons_files[] = {
    "A:../../../icon_png/55x55/back.png",
    "A:../../../icon_png/55x55/flappy_bird.png",
    "A:../../../icon_png/55x55/jumping.png",
    "A:../../../icon_png/55x55/plane_shooter.png",
    "A:../../../icon_png/55x55/mastermind.png",
    "A:../../../icon_png/55x55/tetris.png",
    "A:../../../icon_png/55x55/brick_breaker.png",
    "A:../../../icon_png/55x55/pals.png"
};
#endif
#endif

// 当前使用的菜单项指针
static const char **current_menu_icons = menu_item_icons;
static const char **current_page_names = page_name_items;
static int current_item_count = 0;

// 将逻辑索引转换为实际数组索引（考虑SD卡状态）
static int get_actual_index(int logical_index) {
  if (view.in_game_menu) {
#ifdef CONFIG_APP_ENABLE_GAMES
    return logical_index;
#else
    return 0;
#endif
  } else {
    int actual = logical_index;
    bool skip_game = false;
#ifdef CONFIG_APP_ENABLE_GAMES
    skip_game = anti_addiction_is_game_blocked();
#endif
    bool skip_usb = !system_is_sd_inserted();
    if (skip_game && actual >= GAME_INDEX) {
      actual++;
    }
    if (skip_usb && actual >= USB_MSC_INDEX) {
      actual++;
    }
    return actual;
  }
}

// 根据逻辑索引获取页面名称
static const char *get_page_name_by_logical_index(int logical_index) {
  int actual_index = get_actual_index(logical_index);
  return current_page_names[actual_index];
}

static int get_current_item_count() {
  if (view.in_game_menu) {
#ifdef CONFIG_APP_ENABLE_GAMES
    return sizeof(game_item_icons) / sizeof(game_item_icons[0]);
#else
    return 0;
#endif
  } else {
    int count = sizeof(menu_item_icons) / sizeof(menu_item_icons[0]);
    if (!system_is_sd_inserted()) {
      count--;
    }
#ifdef CONFIG_APP_ENABLE_GAMES
    if (anti_addiction_is_game_blocked()) {
      count--;
    }
#endif
    return count;
  }
}

// 更新显示的项目索引
static void update_display_indices() {
  // 计算当前应显示的3个项目索引
  // 选中的项目始终在中间(索引1)
  int item_count = get_current_item_count();
  int prev_index =
      (view.selected_index + (item_count - 1)) % item_count; // 前一个项目
  int next_index = (view.selected_index + 1) % item_count;   // 后一个项目

  // 转换逻辑索引为实际数组索引
  view.display_indices[0] = get_actual_index(prev_index);
  view.display_indices[1] = get_actual_index(view.selected_index);
  view.display_indices[2] = get_actual_index(next_index);
}

// 更新列表显示
static void update_list_display() {
  update_display_indices();

  // 更新每个显示项目的文本和样式
  for (int i = 0; i < 3; i++) {
    int item_index = view.display_indices[i];

    // 更新图标
    lv_obj_t *image = lv_obj_get_child(view.items[i], 0);
    if (image) {
#ifndef ESP_PLATFORM
      if (view.in_game_menu) {
#ifdef CONFIG_APP_ENABLE_GAMES
        lv_image_set_src(image, game_item_icons_files[item_index]);
#endif
      } else {
        lv_image_set_src(image, menu_item_icons_files[item_index]);
      }
#else
      lv_image_set_src(image,
                       resource_pool_get_image(current_menu_icons[item_index]));
#endif
    }

    // 更新样式
    if (i == 1) { // 中间的项目(选中项)
      // 使用outline替代border
      lv_obj_set_style_outline_width(view.items[i], 4, 0);
      lv_obj_set_style_outline_color(view.items[i], lv_color_hex(0x00DD00), 0);
      lv_obj_set_style_outline_pad(view.items[i], 2,
                                   0); // 可调整outline与对象的距离
      lv_obj_set_style_border_width(view.items[i], 0, 0);
      lv_obj_set_style_clip_corner(view.items[i], false, 0);
    } else {                                               // 其他项目
      lv_obj_set_style_outline_width(view.items[i], 0, 0); // 移除outline
      lv_obj_set_style_border_width(view.items[i], 0, 0);
      lv_obj_set_style_clip_corner(view.items[i], false, 0);
    }
  }

  int item_index = view.display_indices[1];
  if (current_page_names == page_name_items) {
    if (page_show_name_keys[item_index] == APP_I18N_FLOATING_AI_TEXT_CHAT &&
        system_get_device_type() == SYSTEM_DEVICE_TYPE_CAM_1) {
      toast_open(2000, app_i18n_text(APP_I18N_FLOATING_AI_TEXT_CHAT));
    } else {
      toast_open(2000, "%s", app_i18n_text(page_show_name_keys[item_index]));
    }
  }
#ifdef CONFIG_APP_ENABLE_GAMES
  else if (current_page_names == game_page_name_items) {
    toast_open(2000, "%s", app_i18n_text(game_page_show_name_keys[item_index]));
  }
#endif
}

// 创建列表项
static lv_obj_t *create_list_item(lv_obj_t *parent) {
  lv_obj_t *item = lv_obj_create(parent);
  // 设置为正方形 - 宽度和高度相等
  lv_obj_set_size(item, ITEM_HEIGHT, ITEM_HEIGHT);
  lv_obj_set_style_pad_all(item, 0, 0);
  lv_obj_set_style_border_width(item, 0, 0);
  // lv_obj_set_style_radius(item, 16, 0);
  lv_obj_set_flag(item, LV_OBJ_FLAG_SCROLLABLE, false);

  lv_obj_t *image = lv_image_create(item);
  lv_obj_set_style_pad_all(image, 0, 0);
  lv_obj_set_size(image, ITEM_HEIGHT, ITEM_HEIGHT);
  // lv_image_set_inner_align(image, LV_IMAGE_ALIGN_CONTAIN);
  // lv_obj_set_style_radius(image, 16, 0);
  lv_obj_center(image);

  return item;
}

static void enter_game_menu() {
#ifdef CONFIG_APP_ENABLE_GAMES
  view.in_game_menu = true;
  view.selected_index = 1; // 默认选中第一个游戏，跳过back选项
  current_menu_icons = game_item_icons;
  current_page_names = game_page_name_items;
  update_list_display();
#endif
}

static void exit_game_menu() {
  view.in_game_menu = false;
#ifdef CONFIG_APP_ENABLE_GAMES
  view.selected_index = get_current_item_count() - 1; // 返回到game项
#else
  view.selected_index = 0;
#endif
  current_menu_icons = menu_item_icons;
  current_page_names = page_name_items;
  update_list_display();
}

static void start_jump_to_page() {
  const char *page_name = get_page_name_by_logical_index(view.selected_index);

  if (view.in_game_menu) {
    // 在游戏菜单中
    if (strcmp(page_name, "back") == 0) {
      // 选择返回选项，返回主菜单
      exit_game_menu();
    } else {
      // 跳转到对应游戏
      if (page_get_current_name() != page_name) {
        if (page_last_has_name(page_name)) {
          page_pop_until(page_name);
        } else {
          page_start(page_name);
        }
      }
    }
  } else {
    // 在主菜单中，如果是game项则进入游戏子菜单
#ifdef CONFIG_APP_ENABLE_GAMES
    if (strcmp(page_name, "game") == 0) {
      enter_game_menu();
    } else {
#endif
      if (page_get_current_name() != page_name) {
        if (page_last_has_name(page_name)) {
          page_pop_until(page_name);
        } else {
          page_start(page_name);
        }
      }
#ifdef CONFIG_APP_ENABLE_GAMES
    }
#endif
  }
}

/* ↓↓↓按键事件回调 */
static key_event_cb_t key_cbs;
static void key_any_cb(key_btn_event_t e) {}
static void key_up_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    PM_LOG_INFO("up click");
    // 向上切换选项并添加滚动动画
    int item_count = get_current_item_count();
    view.selected_index =
        (view.selected_index + (item_count - 1)) % item_count; // 循环减1
    // 更新显示内容
    update_list_display();
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("up double click");
    break;
  default:
    break;
  }
}

static void key_down_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_PRESS_DOWN:
    PM_LOG_INFO("down click");
    // 向下切换选项并添加滚动动画
    int item_count = get_current_item_count();
    view.selected_index = (view.selected_index + 1) % item_count; // 循环加1
    // 更新显示内容
    update_list_display();
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("down double click");
    break;
  default:
    break;
  }
}
static void key_left_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    PM_LOG_INFO("left click");
    if (view.in_game_menu) {
      exit_game_menu();
    }
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("left double click");
    break;
  default:
    break;
  }
}
static void key_right_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    PM_LOG_INFO("right click");
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("right double click");
    break;
  default:
    break;
  }
}
static void key_onoff_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    // PM_LOG_INFO("onoff click");
    // 先判断是否需要关闭菜单
#ifdef CONFIG_APP_ENABLE_GAMES
    const char *page_name = get_page_name_by_logical_index(view.selected_index);
    if (!view.in_game_menu && strcmp(page_name, "game") == 0) {
      // 进入游戏子菜单，不关闭菜单
      start_jump_to_page();
    } else if (view.in_game_menu && strcmp(page_name, "back") == 0) {
      // 在游戏子菜单中点击back，不关闭菜单
      start_jump_to_page();
    } else {
#endif
      // 其他情况，关闭菜单并跳转
      app_floating_menu_close();
      start_jump_to_page();
#ifdef CONFIG_APP_ENABLE_GAMES
    }
#endif
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    app_floating_menu_close();
    // start_jump_to_page();
    break;
  default:
    // app_floating_menu_close();
    break;
  }
}
static void key_take_cb(key_btn_event_t e) {
  key_any_cb(e);
  switch (e) {
  case KEY_BTN_EVENT_CLICK:
    PM_LOG_INFO("take click");
    // 先判断是否需要关闭菜单
#ifdef CONFIG_APP_ENABLE_GAMES
    const char *page_name = get_page_name_by_logical_index(view.selected_index);
    if (!view.in_game_menu && strcmp(page_name, "game") == 0) {
      // 进入游戏子菜单，不关闭菜单
      start_jump_to_page();
    } else if (view.in_game_menu && strcmp(page_name, "back") == 0) {
      // 在游戏子菜单中点击back，不关闭菜单
      start_jump_to_page();
    } else {
#endif
      // 其他情况，关闭菜单并跳转
      app_floating_menu_close();
      start_jump_to_page();
#ifdef CONFIG_APP_ENABLE_GAMES
    }
#endif
    break;
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    PM_LOG_INFO("take double click");
    app_floating_menu_close();
    break;
  default:
    // app_floating_menu_close();
    break;
  }
}
static void key_event_init() {
  key_cbs.key_up_cb = key_up_cb;
  key_cbs.key_down_cb = key_down_cb;
  key_cbs.key_left_cb = key_left_cb;
  key_cbs.key_right_cb = key_right_cb;
  key_cbs.key_onoff_cb = key_onoff_cb;
  key_cbs.key_take_cb = key_take_cb;
  page_set_key_event_cb_app_floating_menu(&key_cbs);
}
static void key_event_deinit() {
  page_set_key_event_cb_app_floating_menu(NULL);
}
/* ↑↑↑按键事件回调 */

static void items_anim_size_show_up_cb(void *var, int32_t size) {
  lv_obj_t **item_list = (lv_obj_t **)var;
  lv_obj_set_size(item_list[0], size, size);
  lv_obj_set_size(item_list[1], size, size);
  lv_obj_set_size(item_list[2], size, size);

  lv_image_set_scale(lv_obj_get_child(item_list[0], 0),
                     LV_SCALE_NONE * (size / (float)ITEM_HEIGHT));
  lv_image_set_scale(lv_obj_get_child(item_list[1], 0),
                     LV_SCALE_NONE * (size / (float)ITEM_HEIGHT));
  lv_image_set_scale(lv_obj_get_child(item_list[2], 0),
                     LV_SCALE_NONE * (size / (float)ITEM_HEIGHT));
}

static void items_anim_size_cb(void *var, int32_t size) {
  lv_obj_t *obj = (lv_obj_t *)var;
  lv_image_set_scale(lv_obj_get_child(obj, 0),
                     LV_SCALE_NONE * (size / (float)ITEM_HEIGHT));
}
static void app_floating_menu_create() {
  if (view.cont != NULL) {
    return;
  }

  lv_obj_t *cont = lv_obj_create(lv_layer_top());
  lv_obj_set_width(cont, ITEM_HEIGHT + 2 * ITEM_SPACING);
  lv_obj_set_height(cont, ITEM_HEIGHT * 3 + 4 * ITEM_SPACING);
  lv_obj_set_style_border_width(cont, 0, 0);
  lv_obj_set_style_pad_all(cont, 0, 0);
  lv_obj_set_style_margin_all(cont, 0, 0);
  lv_obj_set_flag(cont, LV_OBJ_FLAG_SCROLLABLE, false);
  lv_obj_refr_size(cont);
  view.cont = cont;

  // 定位到右侧
  if (statusbar_is_show()) {
    lv_obj_align(cont, LV_ALIGN_RIGHT_MID, 0, 12);
  } else {
    lv_obj_align(cont, LV_ALIGN_RIGHT_MID, 0, 0);
  }

  // 添加背景颜色
  // lv_obj_set_style_bg_color(cont, lv_color_hex(0x333333), 0);
  lv_obj_set_style_bg_opa(cont, LV_OPA_COVER, 0);

  // 添加阴影效果
  lv_obj_set_style_shadow_width(cont, 10, 0);
  lv_obj_set_style_shadow_color(cont, lv_color_black(), 0);
  lv_obj_set_style_shadow_opa(cont, LV_OPA_50, 0);
  lv_obj_set_style_shadow_offset_x(cont, 0, 0);
  lv_obj_set_style_shadow_spread(cont, 2, 0);

  lv_obj_set_style_radius(cont, 20, 0);

  // 创建3个列表项（只显示3个）
  for (int i = 0; i < 3; i++) {
    view.items[i] = create_list_item(cont);
    lv_obj_set_style_margin_all(view.items[i], 0, 0);
    // 手动设置位置
    lv_obj_set_align(view.items[i], LV_ALIGN_TOP_MID);
    view.items_init_y[i] = i * (ITEM_HEIGHT + ITEM_SPACING) + ITEM_SPACING;
    lv_obj_set_y(view.items[i], view.items_init_y[i]);
  }

  // 初始化选中项和菜单状态
  view.in_game_menu = false;
  current_menu_icons = menu_item_icons;
  current_page_names = page_name_items;

  view.selected_index = 0;

  const char *current_page_name = page_get_current_name();
  int actual_count = sizeof(page_name_items) / sizeof(page_name_items[0]);
  int logical_index = 0;
  for (int i = 0; i < actual_count; i++) {
    // 跳过SD卡未插入时的usb_msc选项
    if (!system_is_sd_inserted() &&
        strcmp(page_name_items[i], "usb_msc") == 0) {
      continue;
    }
    // 跳过游戏被禁止时的game选项
#ifdef CONFIG_APP_ENABLE_GAMES
    if (anti_addiction_is_game_blocked() &&
        strcmp(page_name_items[i], "game") == 0) {
      continue;
    }
#endif
    if (strcmp(page_name_items[i], current_page_name) == 0) {
      view.selected_index = logical_index;
    }
    logical_index++;
  }
  update_display_indices();
  update_list_display();

  lv_anim_timeline_t *timeline = lv_anim_timeline_create();
  view.timeline = timeline;

  lv_anim_t cont_anim_x;
  lv_anim_init(&cont_anim_x);
  lv_anim_set_var(&cont_anim_x, cont);
  lv_anim_set_values(&cont_anim_x, 80, lv_obj_get_x(cont) - 16);
  lv_anim_set_duration(&cont_anim_x, 200);
  lv_anim_set_path_cb(&cont_anim_x, lv_anim_path_bounce);
  lv_anim_set_exec_cb(&cont_anim_x, (lv_anim_exec_xcb_t)lv_obj_set_x);
  lv_anim_timeline_add(timeline, 0, &cont_anim_x);

  lv_anim_t cont_anim_height;
  lv_anim_init(&cont_anim_height);
  lv_anim_set_var(&cont_anim_height, cont);
  lv_anim_set_values(&cont_anim_height, 30, lv_obj_get_height(cont));
  lv_anim_set_duration(&cont_anim_height, 200);
  lv_anim_set_path_cb(&cont_anim_height, lv_anim_path_bounce);
  lv_anim_set_exec_cb(&cont_anim_height, (lv_anim_exec_xcb_t)lv_obj_set_height);
  lv_anim_timeline_add(timeline, 0, &cont_anim_height);

  lv_anim_t cont_anim_width;
  lv_anim_init(&cont_anim_width);
  lv_anim_set_var(&cont_anim_width, cont);
  lv_anim_set_values(&cont_anim_width, 5, lv_obj_get_width(cont));
  lv_anim_set_duration(&cont_anim_width, 200);
  lv_anim_set_path_cb(&cont_anim_width, lv_anim_path_bounce);
  lv_anim_set_exec_cb(&cont_anim_width, (lv_anim_exec_xcb_t)lv_obj_set_width);
  lv_anim_timeline_add(timeline, 0, &cont_anim_width);

  lv_anim_t items_anim_size_show_up;
  lv_anim_init(&items_anim_size_show_up);
  lv_anim_set_var(&items_anim_size_show_up, view.items);
  lv_anim_set_values(&items_anim_size_show_up, 5, ITEM_HEIGHT);
  lv_anim_set_duration(&items_anim_size_show_up, 200);
  lv_anim_set_path_cb(&items_anim_size_show_up, lv_anim_path_bounce);
  lv_anim_set_exec_cb(&items_anim_size_show_up,
                      (lv_anim_exec_xcb_t)items_anim_size_show_up_cb);
  lv_anim_timeline_add(timeline, 0, &items_anim_size_show_up);
}

static void app_floating_menu_delete() {
  if (view.cont == NULL) {
    return;
  }

  lv_anim_timeline_delete(view.timeline);

  lv_obj_delete(view.cont);
  view.cont = NULL;
}

static void app_floating_menu_delete_timer_cb(lv_timer_t *timer) {
  if (view.cont != NULL) {
    if (lv_anim_timeline_get_reverse(view.timeline) &&
        lv_anim_timeline_get_progress(view.timeline) == 0) {
      app_floating_menu_delete(); // 结束后才删除
      lv_timer_delete(timer);
    }
  } else {
    lv_timer_delete(timer);
  }
}

void app_floating_menu_open() {
  if (view.cont != NULL) {
    app_floating_menu_close();
  }
  app_floating_menu_create();

  // 重置到主菜单状态
  view.in_game_menu = false;
  current_menu_icons = menu_item_icons;
  current_page_names = page_name_items;

  const char *current_page_name = page_get_current_name();
  int actual_count = sizeof(page_name_items) / sizeof(page_name_items[0]);
  int logical_index = 0;
  bool found = false;
  for (int i = 0; i < actual_count; i++) {
    // 跳过SD卡未插入时的usb_msc选项
    if (!system_is_sd_inserted() &&
        strcmp(page_name_items[i], "usb_msc") == 0) {
      continue;
    }
    // 跳过游戏被禁止时的game选项
#ifdef CONFIG_APP_ENABLE_GAMES
    if (anti_addiction_is_game_blocked() &&
        strcmp(page_name_items[i], "game") == 0) {
      continue;
    }
#endif
    if (strcmp(page_name_items[i], current_page_name) == 0) {
      view.selected_index = logical_index;
      found = true;
    }
    logical_index++;
  }
  if (!found) {
    view.selected_index = 0;
  }
  update_display_indices();
  update_list_display();

  lv_anim_timeline_set_reverse(view.timeline, false);
  lv_anim_timeline_start(view.timeline);
  key_event_init();
}

void app_floating_menu_close() {
  key_event_deinit();
  lv_anim_timeline_set_reverse(view.timeline, true);
  lv_anim_timeline_start(view.timeline);
  lv_timer_t *delete_timer =
      lv_timer_create(app_floating_menu_delete_timer_cb, 40,
                      NULL); // 用来删除菜单(当timeline结束时才删除)
}

bool app_floating_menu_is_open() {
  if (view.cont == NULL) {
    return false;
  }
  return true;
}
