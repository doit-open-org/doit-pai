// flappy_bird_view.c
#include "flappy_bird_view.h"
#include "../../system.h"
#include "../style_utils.h"
#include <src/core/lv_obj.h>
#include <src/display/lv_display.h>
#include <src/misc/lv_color.h>
#include <src/misc/lv_timer.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

// 添加新的静态函数声明在文件开头
static void create_cloud(flappy_bird_view_t *view);

static const char *get_main_key_name(void) {
  system_device_type_t device_type = system_get_device_type();
  if (device_type == SYSTEM_DEVICE_TYPE_GEN_5) {
    return "主按键";
  } else {
    return "拍照键";
  }
}
static void update_clouds(flappy_bird_view_t *view);
static void destroy_clouds(flappy_bird_view_t *view);
static void set_status_text(flappy_bird_view_t *view, const char *text,
                            bool hidden);
static void update_status_timer(flappy_bird_view_t *view, float elapsed);
static void hide_object(lv_obj_t *obj, bool hide);
static void update_score_label(flappy_bird_view_t *view);
static void update_pause_menu_focus(flappy_bird_view_t *view);
static void handle_game_over(flappy_bird_view_t *view);
static void update_sky(flappy_bird_view_t *view, float elapsed);

typedef struct {
  lv_coord_t width;
  lv_coord_t height;
  lv_coord_t radius;
  lv_coord_t x;
  lv_coord_t y;
  uint32_t color;
  lv_opa_t opa;
} cloud_part_desc_t;

typedef struct {
  lv_coord_t width;
  lv_coord_t height;
  const cloud_part_desc_t *parts;
  size_t part_count;
} cloud_desc_t;

#define ARRAY_SIZE(arr) (sizeof(arr) / sizeof((arr)[0]))

static lv_obj_t *create_pipe_body(lv_obj_t *parent);
static lv_obj_t *create_pipe_cap(lv_obj_t *parent);
static void create_cloud_parts(lv_obj_t *cloud, const cloud_part_desc_t *parts,
                               size_t part_count);

static void game_timer_cb(lv_timer_t *timer);
static void wing_timer_cb(lv_timer_t *timer);

static void hide_object(lv_obj_t *obj, bool hide) {
  if (!obj) {
    return;
  }
  if (hide) {
    lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_HIDDEN);
  }
}

static void set_status_text(flappy_bird_view_t *view, const char *text,
                            bool hidden) {
  if (!view || !view->ui.status_label) {
    return;
  }
  if (text) {
    lv_label_set_text(view->ui.status_label, text);
  }
  if (hidden) {
    hide_object(view->ui.status_label, true);
    view->status_timer = 0.0f;
  } else {
    hide_object(view->ui.status_label, false);
    view->status_timer = 2600.0f;
  }
}

static void update_status_timer(flappy_bird_view_t *view, float elapsed) {
  if (!view || view->status_timer <= 0.0f) {
    return;
  }
  view->status_timer -= elapsed;
  if (view->status_timer <= 0.0f && view->ui.status_label) {
    hide_object(view->ui.status_label, true);
  }
}

static void update_score_label(flappy_bird_view_t *view) {
  if (!view || !view->ui.score_label) {
    return;
  }
  char buf[64];
  snprintf(buf, sizeof(buf), "分数 %d | 最高 %d", view->score,
           view->high_score);
  lv_label_set_text(view->ui.score_label, buf);
}

static void update_pause_menu_focus(flappy_bird_view_t *view) {
  if (!view) {
    return;
  }
  lv_obj_t *btns[2] = {view->ui.pause_continue_btn, view->ui.pause_exit_btn};
  for (int i = 0; i < 2; i++) {
    lv_obj_t *btn = btns[i];
    if (!btn) {
      continue;
    }
    lv_color_t base = (i == view->pause_menu_index) ? lv_color_hex(0x2F80ED)
                                                    : lv_color_hex(0x263042);
    lv_obj_set_style_bg_color(btn, base, 0);
    lv_obj_set_style_border_width(btn, 0, 0);
    lv_obj_set_style_radius(btn, 12, 0);
    lv_obj_set_style_text_color(btn, lv_color_hex(0xFFFFFF), 0);
  }
}

static float scroll_step(float factor) {
  float step = FLAPPY_BIRD_SCROLL_BASE * factor * FLAPPY_BIRD_SPEED_SCALE;
  if (step < 0.2f) {
    step = 0.2f;
  }
  return step;
}

static void scroll_ground_with_step(flappy_bird_view_t *view, float step) {
  if (!view || !view->ui.ground_scroll) {
    return;
  }
  view->ground_offset -= step;
  float width = (float)FLAPPY_BIRD_SCREEN_WIDTH;
  if (view->ground_offset <= -width) {
    view->ground_offset += width;
  }
  lv_obj_set_x(view->ui.ground_scroll, (lv_coord_t)view->ground_offset);
}

static lv_color_t lerp_color(lv_color_t a, lv_color_t b, float t) {
  if (t < 0.0f) {
    t = 0.0f;
  } else if (t > 1.0f) {
    t = 1.0f;
  }
  uint8_t ratio = (uint8_t)(t * 255.0f);
  return lv_color_mix(b, a, ratio);
}

static void update_sky(flappy_bird_view_t *view, float elapsed) {
  if (!view || !view->ui.game_area) {
    return;
  }

  view->sky_time += elapsed;
  view->sky_update_counter++;

  // 降低天空更新频率：每 10 帧更新一次（约 330ms）
  if (view->sky_update_counter < 10) {
    return;
  }
  view->sky_update_counter = 0;

  if (view->sky_time >= FLAPPY_BIRD_DAY_CYCLE_MS) {
    view->sky_time -= FLAPPY_BIRD_DAY_CYCLE_MS;
  }
  float phase = view->sky_time / FLAPPY_BIRD_DAY_CYCLE_MS;
  struct {
    float stop;
    lv_color_t color;
  } stops[] = {
      {0.0f, lv_color_hex(0xBFE9FF)},  // 清晨
      {0.25f, lv_color_hex(0x7CC8FF)}, // 日间
      {0.55f, lv_color_hex(0xFFB36B)}, // 黄昏
      {0.8f, lv_color_hex(0x0B1B36)},  // 夜晚
      {1.0f, lv_color_hex(0xBFE9FF)},  // 循环回清晨
  };

  lv_color_t color = stops[0].color;
  for (int i = 0; i < (int)(sizeof(stops) / sizeof(stops[0])) - 1; i++) {
    if (phase >= stops[i].stop && phase <= stops[i + 1].stop) {
      float span = stops[i + 1].stop - stops[i].stop;
      float local_t = (phase - stops[i].stop) / (span > 0.0f ? span : 1.0f);
      color = lerp_color(stops[i].color, stops[i + 1].color, local_t);
      break;
    }
  }
  lv_obj_set_style_bg_color(view->ui.game_area, color, 0);
}
static void update_bird_position(flappy_bird_view_t *view) {
  lv_obj_set_x(view->ui.bird, (int)view->bird.x); // 添加这行来设置x坐标
  lv_obj_set_y(view->ui.bird, (int)view->bird.y);

  // 根据速度调整小鸟的旋转角度，模拟飞行姿态
  int16_t angle = (int16_t)(view->bird.velocity * 3);
  if (angle > 30)
    angle = 30;
  if (angle < -30)
    angle = -30;
  lv_obj_set_style_transform_angle(view->ui.bird, angle * 10,
                                   0); // LVGL角度单位是0.1度
}

static void update_pipes(flappy_bird_view_t *view) {
  for (int i = 0; i < 5; i++) {
    int gap_size = view->pipes[i].gap_size;
    if (gap_size < FLAPPY_BIRD_PIPE_GAP_MIN) {
      gap_size = FLAPPY_BIRD_PIPE_GAP_MIN;
    } else if (gap_size > FLAPPY_BIRD_PIPE_GAP_MAX) {
      gap_size = FLAPPY_BIRD_PIPE_GAP_MAX;
    }
    if (view->pipes[i].x > -FLAPPY_BIRD_PIPE_WIDTH) {
      // 上管道主体
      lv_obj_set_x(view->ui.pipes[i * 2], view->pipes[i].x);
      // 上管道边缘
      lv_obj_set_x(view->ui.pipes[(i + 5) * 2], view->pipes[i].x - 2);

      // 下管道主体
      lv_obj_set_x(view->ui.pipes[i * 2 + 1], view->pipes[i].x);
      // 下管道边缘
      lv_obj_set_x(view->ui.pipes[(i + 5) * 2 + 1], view->pipes[i].x - 2);

      // 限制管道的最大和最小高度
      int max_pipe_height = FLAPPY_BIRD_PIPE_MAX_HEIGHT; // 使用宏
      int min_pipe_height = FLAPPY_BIRD_PIPE_MIN_HEIGHT; // 使用宏

      // 计算上管道高度
      int top_pipe_height = view->pipes[i].gap_y - gap_size / 2;
      if (top_pipe_height > max_pipe_height) {
        top_pipe_height = max_pipe_height;
      }
      if (top_pipe_height < min_pipe_height) {
        top_pipe_height = min_pipe_height;
      }

      // 计算下管道高度
      int bottom_pipe_height = FLAPPY_BIRD_SCREEN_HEIGHT -
                               FLAPPY_BIRD_GROUND_HEIGHT -
                               (view->pipes[i].gap_y + gap_size / 2);
      if (bottom_pipe_height > max_pipe_height) {
        bottom_pipe_height = max_pipe_height;
      }
      if (bottom_pipe_height < min_pipe_height) {
        bottom_pipe_height = min_pipe_height;
      }

      // 设置管道高度
      lv_obj_set_height(view->ui.pipes[i * 2], top_pipe_height);
      lv_obj_set_height(view->ui.pipes[i * 2 + 1], bottom_pipe_height);

      // 设置管道位置
      lv_obj_set_y(view->ui.pipes[i * 2 + 1],
                   view->pipes[i].gap_y + gap_size / 2);

      // 设置管道边缘位置
      lv_obj_set_y(view->ui.pipes[(i + 5) * 2],
                   view->pipes[i].gap_y - gap_size / 2 -
                       24); // 上边缘在管道顶部
      lv_obj_set_y(view->ui.pipes[(i + 5) * 2 + 1],
                   view->pipes[i].gap_y + gap_size / 2); // 下边缘在管道底部
    } else {
      // 隐藏管道主体
      lv_obj_set_x(view->ui.pipes[i * 2], -100);
      lv_obj_set_x(view->ui.pipes[i * 2 + 1], -100);

      // 隐藏管道边缘
      lv_obj_set_x(view->ui.pipes[(i + 5) * 2], -100);
      lv_obj_set_x(view->ui.pipes[(i + 5) * 2 + 1], -100);
    }
  }
}
// 替换 reset_game 函数中云朵初始化部分的代码

static void reset_game(flappy_bird_view_t *view) {
  // 初始化小鸟
  view->bird.x = FLAPPY_BIRD_SCREEN_WIDTH / 4; // 调整初始位置
  view->bird.y = FLAPPY_BIRD_SCREEN_HEIGHT / 2.0f;
  view->bird.velocity = 0;

  // 初始化地面偏移量
  view->ground_offset = 0;

  // // 重置云朵系统
  destroy_clouds(view); // 销毁现有云朵
  view->cloud_has_create_init = 0;
  view->cloud_generation_timer = 0;
  view->next_cloud_frame = 30 + (rand() % 70); // 重置下一朵云生成时间

  // 重新创建初始云朵，分布在不同位置
  for (int i = 0; i < 3; i++) {
    if (view->cloud_count < view->max_clouds) {
      create_cloud(view);
      // 确保云朵被成功创建后再设置位置
      if (view->cloud_count > 0 && view->clouds[view->cloud_count - 1]) {
        // 将初始云朵按照屏幕宽度三等分布置，避免扎堆
        int section_width = FLAPPY_BIRD_SCREEN_WIDTH / 3;
        int cloud_x = (section_width * i) + (rand() % section_width);

        // 垂直方向扩展到屏幕的上半部分，增加层次感
        int cloud_y = rand() % (FLAPPY_BIRD_SCREEN_HEIGHT / 2);

        lv_obj_set_x(view->clouds[view->cloud_count - 1], cloud_x);
        lv_obj_set_y(view->clouds[view->cloud_count - 1], cloud_y);
        view->cloud_x[view->cloud_count - 1] = (float)cloud_x;
      }
    }
  }

  // 定义管道高度限制
  int min_pipe_height = FLAPPY_BIRD_PIPE_MIN_HEIGHT;

  // 初始化管道 - 增加最小间距检查
  for (int i = 0; i < 5; i++) {
    view->pipes[i].x = FLAPPY_BIRD_SCREEN_WIDTH + i * 120; // 增加间距到120

    int gap_size =
        FLAPPY_BIRD_PIPE_GAP_MIN +
        (rand() % (FLAPPY_BIRD_PIPE_GAP_MAX - FLAPPY_BIRD_PIPE_GAP_MIN + 1));
    view->pipes[i].gap_size = gap_size;

    int min_gap_y = min_pipe_height + gap_size / 2;
    int max_gap_y = FLAPPY_BIRD_SCREEN_HEIGHT - FLAPPY_BIRD_GROUND_HEIGHT -
                    min_pipe_height - gap_size / 2;
    int gap_span = max_gap_y - min_gap_y;
    if (gap_span < 1) {
      gap_span = 1;
    }

    // 确保管道间隙在合理范围内，并满足管道高度限制
    view->pipes[i].gap_y = min_gap_y + (rand() % gap_span);
    view->pipes[i].passed = false;
  }

  view->score = 0;
  view->game_state = FLAPPY_BIRD_GAME_READY; // 初始状态为准备状态
  view->frame_count = 0;
  view->pause_menu_visible = false;
  view->pause_menu_index = 0;
  view->status_timer = 0.0f;
  hide_object(view->ui.pause_layer, true);
  update_pause_menu_focus(view);

  update_bird_position(view);
  update_pipes(view);

  update_score_label(view);
  const char *main_key = get_main_key_name();
  char buf[64];
  snprintf(buf, sizeof(buf), "按%s起跳", main_key);
  set_status_text(view, buf, false);
  update_sky(view, 0.0f);
}

static void handle_game_over(flappy_bird_view_t *view) {
  if (!view) {
    return;
  }
  if (view->score > view->high_score) {
    view->high_score = view->score;
    system_set_preference_int(FLAPPY_BIRD_HIGH_SCORE_KEY, view->high_score);
  }
  update_score_label(view);
  view->game_state = FLAPPY_BIRD_GAME_OVER;
  float max_y = FLAPPY_BIRD_SCREEN_HEIGHT - FLAPPY_BIRD_GROUND_HEIGHT -
                FLAPPY_BIRD_BIRD_SIZE;
  if (view->bird.y > max_y) {
    view->bird.y = max_y;
  }
  if (view->bird.y < 0) {
    view->bird.y = 0;
  }
  view->bird.velocity = 0;
  view->pause_menu_visible = false;
  hide_object(view->ui.pause_layer, true);
  const char *main_key = get_main_key_name();
  char buf[64];
  snprintf(buf, sizeof(buf), "游戏结束, 按%s重来", main_key);
  set_status_text(view, buf, false);
}

flappy_bird_view_t *flappy_bird_view_create(lv_obj_t *root) {
  style_utils_set_root_style(root);
  flappy_bird_view_t *flappy_bird_view =
      (flappy_bird_view_t *)calloc(1, sizeof(flappy_bird_view_t));

  lv_obj_t *cont = lv_obj_create(root);
  style_utils_set_main_cont_style(cont);
  lv_obj_set_size(cont, LV_HOR_RES, LV_VER_RES);
  lv_obj_set_style_pad_all(cont, 0, 0);
  lv_obj_set_style_radius(cont, 0, 0);
  lv_obj_set_style_border_width(cont, 0, 0);
  lv_obj_set_style_bg_color(cont, lv_color_hex(0x0A1A33), 0);
  lv_obj_clear_flag(cont, LV_OBJ_FLAG_SCROLLABLE);
  flappy_bird_view->ui.cont = cont;

  lv_obj_t *game_area = lv_obj_create(cont);
  lv_obj_set_size(game_area, FLAPPY_BIRD_SCREEN_WIDTH,
                  FLAPPY_BIRD_SCREEN_HEIGHT);
  lv_obj_center(game_area);
  lv_obj_set_style_pad_all(game_area, 0, 0);
  lv_obj_set_style_radius(game_area, 0, 0);
  lv_obj_set_style_border_width(game_area, 0, 0);
  lv_obj_set_style_bg_color(game_area, lv_color_hex(0xBFE9FF), 0);
  lv_obj_remove_flag(game_area, LV_OBJ_FLAG_SCROLLABLE);
  flappy_bird_view->ui.game_area = game_area;
  // 初始化云朵对象池
  flappy_bird_view->max_clouds = FLAPPY_BIRD_CLOAD_COUNT;
  flappy_bird_view->clouds = calloc(flappy_bird_view->max_clouds, sizeof(lv_obj_t *));
  flappy_bird_view->clouds_active = calloc(flappy_bird_view->max_clouds, sizeof(bool));
  flappy_bird_view->cloud_x = calloc(flappy_bird_view->max_clouds, sizeof(float));
  for (int i = 0; i < flappy_bird_view->max_clouds; i++) {
    flappy_bird_view->cloud_x[i] = 0.0f;
  }
  flappy_bird_view->cloud_count = 0;
  flappy_bird_view->cloud_generation_timer = 0;
  flappy_bird_view->sky_time = 0.0f;
  flappy_bird_view->sky_update_counter = 0;
  // 创建地面背景（基础层，不滚动）
  lv_obj_t *ground_bg = lv_obj_create(game_area);
  lv_obj_set_size(ground_bg, FLAPPY_BIRD_SCREEN_WIDTH,
                  FLAPPY_BIRD_GROUND_HEIGHT);
  lv_obj_set_pos(ground_bg, 0,
                 FLAPPY_BIRD_SCREEN_HEIGHT - FLAPPY_BIRD_GROUND_HEIGHT);

  // 土壤层 - 渐变效果
  lv_obj_set_style_bg_color(ground_bg, lv_color_hex(0x8B4513), 0); // 棕色土壤
  lv_obj_set_style_bg_grad_color(ground_bg, lv_color_hex(0x654321),
                                 0); // 深棕色渐变
  lv_obj_set_style_bg_grad_dir(ground_bg, LV_GRAD_DIR_VER, 0);
  lv_obj_set_style_radius(ground_bg, 0, 0);
  lv_obj_set_style_border_width(ground_bg, 0, 0);
  lv_obj_set_style_pad_all(ground_bg, 0, 0);
  flappy_bird_view->ui.ground = ground_bg;

  // 创建可滚动的地面纹理容器
  lv_obj_t *ground_scroll = lv_obj_create(game_area);
  lv_obj_set_size(ground_scroll, FLAPPY_BIRD_SCREEN_WIDTH * 2,
                  FLAPPY_BIRD_GROUND_HEIGHT);
  lv_obj_set_pos(ground_scroll, 0,
                 FLAPPY_BIRD_SCREEN_HEIGHT - FLAPPY_BIRD_GROUND_HEIGHT);
  lv_obj_set_style_bg_opa(ground_scroll, LV_OPA_TRANSP, 0);
  lv_obj_set_style_pad_all(ground_scroll, 0, 0);
  lv_obj_set_style_border_width(ground_scroll, 0, 0);
  lv_obj_set_style_radius(ground_scroll, 0, 0);
  lv_obj_remove_flag(ground_scroll, LV_OBJ_FLAG_SCROLLABLE);
  flappy_bird_view->ui.ground_scroll = ground_scroll;

  // 添加多层草地纹理效果（在滚动容器中）
  // 第一层：底层深草
  lv_obj_t *grass_bottom = lv_obj_create(ground_scroll);
  lv_obj_set_size(grass_bottom, FLAPPY_BIRD_SCREEN_WIDTH * 2, 6);
  lv_obj_set_style_bg_color(grass_bottom, lv_color_hex(0x3A5F0B), 0); // 深绿色
  lv_obj_set_style_radius(grass_bottom, 0, 0);
  lv_obj_set_style_border_width(grass_bottom, 0, 0);
  lv_obj_set_pos(grass_bottom, 0, 0);
  lv_obj_set_style_pad_all(grass_bottom, 0, 0);

  // 第二层：中层草绿
  lv_obj_t *grass_middle = lv_obj_create(ground_scroll);
  lv_obj_set_size(grass_middle, FLAPPY_BIRD_SCREEN_WIDTH * 2, 4);
  lv_obj_set_style_bg_color(grass_middle, lv_color_hex(0x556B2F), 0); // 橄榄绿
  lv_obj_set_style_bg_grad_color(grass_middle, lv_color_hex(0x6B8E23),
                                 0); // 青绿渐变
  lv_obj_set_style_bg_grad_dir(grass_middle, LV_GRAD_DIR_VER, 0);
  lv_obj_set_style_radius(grass_middle, 0, 0);
  lv_obj_set_style_border_width(grass_middle, 0, 0);
  lv_obj_set_pos(grass_middle, 0, 0);
  lv_obj_set_style_pad_all(grass_middle, 0, 0);

  // 第三层：顶层亮草（主要可见层）
  lv_obj_t *grass_top = lv_obj_create(ground_scroll);
  lv_obj_set_size(grass_top, FLAPPY_BIRD_SCREEN_WIDTH * 2, 3);
  lv_obj_set_style_bg_color(grass_top, lv_color_hex(0x7CFC00), 0); // 鲜绿色
  lv_obj_set_style_bg_grad_color(grass_top, lv_color_hex(0xADFF2F),
                                 0); // 黄绿渐变
  lv_obj_set_style_bg_grad_dir(grass_top, LV_GRAD_DIR_VER, 0);
  lv_obj_set_style_radius(grass_top, 0, 0);
  lv_obj_set_style_border_width(grass_top, 0, 0);
  lv_obj_set_pos(grass_top, 0, 0);
  lv_obj_set_style_pad_all(grass_top, 0, 0);

  // 添加草地纹理细节（草丛效果，双倍宽度用于无缝循环）
  for (int i = 0; i < FLAPPY_BIRD_SCREEN_WIDTH * 2; i += 15) {
    lv_obj_t *grass_detail = lv_obj_create(ground_scroll);
    int height = 2 + rand() % 3;
    int width = 2 + rand() % 2;
    lv_obj_set_size(grass_detail, width, height);
    lv_obj_set_style_bg_color(grass_detail, lv_color_hex(0x90EE90),
                              0); // 浅绿草色
    lv_obj_set_style_radius(grass_detail, 1, 0);
    lv_obj_set_style_border_width(grass_detail, 0, 0);
    lv_obj_set_style_pad_all(grass_detail, 0, 0);
    // 随机位置，在草地顶部附近
    int offset_x = i + rand() % 10;
    int offset_y = 0;
    lv_obj_set_pos(grass_detail, offset_x, offset_y);
  }

  // // 添加土壤纹理（小石子效果，双倍宽度用于无缝循环）
  // for (int i = 0; i < 40; i++) {
  //   lv_obj_t *stone = lv_obj_create(ground_scroll);
  //   int size = 1 + rand() % 2;
  //   lv_obj_set_size(stone, size, size);
  //   lv_obj_set_style_bg_color(stone, lv_color_hex(0x696969), 0); // 灰色石子
  //   lv_obj_set_style_radius(stone, LV_RADIUS_CIRCLE, 0);
  //   lv_obj_set_style_border_width(stone, 0, 0);
  //   lv_obj_set_style_pad_all(stone, 0, 0);
  //   // 随机分布在土壤区域
  //   int stone_x = rand() % (FLAPPY_BIRD_SCREEN_WIDTH * 2);
  //   int stone_y = 8 + rand() % (FLAPPY_BIRD_GROUND_HEIGHT - 8);
  //   lv_obj_set_pos(stone, stone_x, stone_y);
  // }

  // 在创建小鸟之前添加以下代码来创建云朵层
  lv_obj_t *cloud_layer = lv_obj_create(game_area);
  lv_obj_set_size(cloud_layer, FLAPPY_BIRD_SCREEN_WIDTH,
                  FLAPPY_BIRD_SCREEN_HEIGHT - FLAPPY_BIRD_GROUND_HEIGHT);
  lv_obj_set_style_pad_all(cloud_layer, 0, 0);
  lv_obj_set_style_border_width(cloud_layer, 0, 0);
  lv_obj_set_style_bg_opa(cloud_layer, LV_OPA_TRANSP, 0);
  lv_obj_set_style_radius(cloud_layer, 0, 0);
  lv_obj_remove_flag(cloud_layer, LV_OBJ_FLAG_SCROLLABLE);
  flappy_bird_view->ui.cloud_layer = cloud_layer; // 需要在头文件中添加这个字段

  // 在 flappy_bird_view_create 函数中找到创建小鸟的部分，并替换为以下代码

  // 创建小鸟 (模仿原版 Flappy Bird，但加入更多装饰细节)
  lv_obj_t *bird_container = lv_obj_create(game_area);
  lv_obj_set_size(bird_container, FLAPPY_BIRD_BIRD_SIZE + 10,
                  FLAPPY_BIRD_BIRD_SIZE + 8);
  lv_obj_set_style_pad_all(bird_container, 0, 0);
  lv_obj_set_style_border_width(bird_container, 0, 0);
  lv_obj_set_style_bg_opa(bird_container, LV_OPA_TRANSP, 0);
  lv_obj_set_style_radius(bird_container, 0, 0);
  lv_obj_clear_flag(bird_container, LV_OBJ_FLAG_SCROLLABLE);

  // 调整小鸟初始位置，离左边更远一些
  flappy_bird_view->bird.x =
      FLAPPY_BIRD_SCREEN_WIDTH / 4; // 从原来的0改为屏幕宽度的1/4处

  // // 身体阴影让体积更真实
  // lv_obj_t *bird_shadow = lv_obj_create(bird_container);
  // lv_obj_set_size(bird_shadow, FLAPPY_BIRD_BIRD_SIZE + 6,
  //                 FLAPPY_BIRD_BIRD_SIZE - 2);
  // lv_obj_set_style_radius(bird_shadow, LV_RADIUS_CIRCLE, 0);
  // lv_obj_set_style_bg_color(bird_shadow, lv_color_hex(0x2E2E2E), 0);
  // lv_obj_set_style_bg_opa(bird_shadow, LV_OPA_20, 0);
  // lv_obj_set_style_border_width(bird_shadow, 0, 0);
  // lv_obj_align(bird_shadow, LV_ALIGN_CENTER, 3, 4);
  // lv_obj_move_background(bird_shadow);

  // 小鸟主体：饱满的黄色圆体
  lv_obj_t *bird_body = lv_obj_create(bird_container);
  lv_obj_set_size(bird_body, FLAPPY_BIRD_BIRD_SIZE + 2,
                  FLAPPY_BIRD_BIRD_SIZE + 1);
  lv_obj_set_style_radius(bird_body, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(bird_body, lv_color_hex(0xF9DD35), 0);
  lv_obj_set_style_border_color(bird_body, lv_color_hex(0xB96601), 0);
  lv_obj_set_style_border_width(bird_body, 2, 0);
  lv_obj_set_style_bg_grad_color(bird_body, lv_color_hex(0xFFF671), 0);
  lv_obj_set_style_bg_grad_dir(bird_body, LV_GRAD_DIR_VER, 0);
  lv_obj_set_style_shadow_width(bird_body, 8, 0);
  lv_obj_set_style_shadow_color(bird_body, lv_color_hex(0xD6921A), 0);
  lv_obj_set_style_shadow_spread(bird_body, 1, 0);
  lv_obj_set_style_shadow_opa(bird_body, LV_OPA_40, 0);
  lv_obj_center(bird_body);

  // // 高光条让身体更立体
  // lv_obj_t *body_highlight = lv_obj_create(bird_container);
  // lv_obj_set_size(body_highlight, FLAPPY_BIRD_BIRD_SIZE - 6,
  //                 FLAPPY_BIRD_BIRD_SIZE - 10);
  // lv_obj_set_style_radius(body_highlight, LV_RADIUS_CIRCLE, 0);
  // lv_obj_set_style_bg_color(body_highlight, lv_color_hex(0xFFFCD0), 0);
  // lv_obj_set_style_bg_opa(body_highlight, LV_OPA_60, 0);
  // lv_obj_set_style_border_width(body_highlight, 0, 0);
  // lv_obj_align(body_highlight, LV_ALIGN_TOP_MID, -3, 0);

  // 肚皮的浅色块，让配色更接近原版
  lv_obj_t *belly = lv_obj_create(bird_container);
  lv_obj_set_size(belly, FLAPPY_BIRD_BIRD_SIZE - 1, FLAPPY_BIRD_BIRD_SIZE - 4);
  lv_obj_set_style_radius(belly, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(belly, lv_color_hex(0xFFE5A2), 0);
  lv_obj_set_style_bg_grad_color(belly, lv_color_hex(0xFFF4D6), 0);
  lv_obj_set_style_bg_grad_dir(belly, LV_GRAD_DIR_VER, 0);
  lv_obj_set_style_border_color(belly, lv_color_hex(0xF5C66C), 0);
  lv_obj_set_style_border_width(belly, 1, 0);
  lv_obj_align(belly, LV_ALIGN_LEFT_MID, 1, 4);

  // 腮红
  lv_obj_t *cheek = lv_obj_create(bird_container);
  lv_obj_set_size(cheek, 5, 5);
  lv_obj_set_style_radius(cheek, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(cheek, lv_color_hex(0xF7B5B5), 0);
  lv_obj_set_style_bg_opa(cheek, LV_OPA_70, 0);
  lv_obj_set_style_border_width(cheek, 0, 0);
  lv_obj_align(cheek, LV_ALIGN_LEFT_MID, 4, 7);

  // 尾巴的两个羽片
  lv_obj_t *tail_top = lv_obj_create(bird_container);
  lv_obj_set_size(tail_top, 6, 3);
  lv_obj_set_style_radius(tail_top, 1, 0);
  lv_obj_set_style_bg_color(tail_top, lv_color_hex(0xF5B942), 0);
  lv_obj_set_style_border_color(tail_top, lv_color_hex(0xC47911), 0);
  lv_obj_set_style_border_width(tail_top, 1, 0);
  lv_obj_align(tail_top, LV_ALIGN_LEFT_MID, -4, -1);

  lv_obj_t *tail_bottom = lv_obj_create(bird_container);
  lv_obj_set_size(tail_bottom, 6, 3);
  lv_obj_set_style_radius(tail_bottom, 1, 0);
  lv_obj_set_style_bg_color(tail_bottom, lv_color_hex(0xFDE16F), 0);
  lv_obj_set_style_border_color(tail_bottom, lv_color_hex(0xC47911), 0);
  lv_obj_set_style_border_width(tail_bottom, 1, 0);
  lv_obj_align_to(tail_bottom, tail_top, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 0);

  lv_obj_t *tail_tip = lv_obj_create(bird_container);
  lv_obj_set_size(tail_tip, 4, 2);
  lv_obj_set_style_radius(tail_tip, 1, 0);
  lv_obj_set_style_bg_color(tail_tip, lv_color_hex(0xFFF06A), 0);
  lv_obj_set_style_border_width(tail_tip, 0, 0);
  lv_obj_align_to(tail_tip, tail_bottom, LV_ALIGN_OUT_BOTTOM_LEFT, 1, -1);

  // 头顶羽毛
  lv_obj_t *crest = lv_obj_create(bird_container);
  lv_obj_set_size(crest, 4, 6);
  lv_obj_set_style_radius(crest, 2, 0);
  lv_obj_set_style_bg_color(crest, lv_color_hex(0xFFF06A), 0);
  lv_obj_set_style_border_color(crest, lv_color_hex(0xC47911), 0);
  lv_obj_set_style_border_width(crest, 1, 0);
  lv_obj_align(crest, LV_ALIGN_TOP_RIGHT, -9, -2);

  lv_obj_t *crest_small = lv_obj_create(bird_container);
  lv_obj_set_size(crest_small, 3, 4);
  lv_obj_set_style_radius(crest_small, 2, 0);
  lv_obj_set_style_bg_color(crest_small, lv_color_hex(0xFFE25A), 0);
  lv_obj_set_style_border_color(crest_small, lv_color_hex(0xC47911), 0);
  lv_obj_set_style_border_width(crest_small, 1, 0);
  lv_obj_align_to(crest_small, crest, LV_ALIGN_OUT_RIGHT_TOP, -2, 2);

  // 添加小鸟的眼睛，保留黑色描边和高光
  lv_obj_t *eye_white = lv_obj_create(bird_container);
  lv_obj_set_size(eye_white, 8, 8);
  lv_obj_set_style_radius(eye_white, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(eye_white, lv_color_hex(0xFFFFFF), 0);
  lv_obj_set_style_border_color(eye_white, lv_color_hex(0x2C2C2C), 0);
  lv_obj_set_style_border_width(eye_white, 2, 0);
  lv_obj_align(eye_white, LV_ALIGN_RIGHT_MID, -6, -4);

  lv_obj_t *eye_pupil = lv_obj_create(bird_container);
  lv_obj_set_size(eye_pupil, 3, 3);
  lv_obj_set_style_radius(eye_pupil, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(eye_pupil, lv_color_hex(0x000000), 0);
  lv_obj_set_style_border_width(eye_pupil, 0, 0);
  lv_obj_align(eye_pupil, LV_ALIGN_RIGHT_MID, -6, -4);

  lv_obj_t *eye_lid = lv_obj_create(bird_container);
  lv_obj_set_size(eye_lid, 8, 3);
  lv_obj_set_style_radius(eye_lid, 2, 0);
  lv_obj_set_style_bg_color(eye_lid, lv_color_hex(0xEAA228), 0);
  lv_obj_set_style_border_width(eye_lid, 0, 0);
  lv_obj_align(eye_lid, LV_ALIGN_RIGHT_MID, -6, -7);

  lv_obj_t *eye_glint = lv_obj_create(bird_container);
  lv_obj_set_size(eye_glint, 2, 2);
  lv_obj_set_style_radius(eye_glint, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(eye_glint, lv_color_hex(0xFFFFFF), 0);
  lv_obj_set_style_border_width(eye_glint, 0, 0);
  lv_obj_align(eye_glint, LV_ALIGN_RIGHT_MID, -4, -6);

  // 双层喙：仿照像素鸟的上下嘴巴
  lv_obj_t *beak_top = lv_obj_create(bird_container);
  lv_obj_set_size(beak_top, 10, 4);
  lv_obj_set_style_radius(beak_top, 2, 0);
  lv_obj_set_style_bg_color(beak_top, lv_color_hex(0xF78F1F), 0);
  lv_obj_set_style_bg_grad_color(beak_top, lv_color_hex(0xFFB340), 0);
  lv_obj_set_style_bg_grad_dir(beak_top, LV_GRAD_DIR_HOR, 0);
  lv_obj_set_style_border_color(beak_top, lv_color_hex(0x9A4A00), 0);
  lv_obj_set_style_border_width(beak_top, 1, 0);
  lv_obj_align(beak_top, LV_ALIGN_RIGHT_MID, -1, -2);

  lv_obj_t *beak_bottom = lv_obj_create(bird_container);
  lv_obj_set_size(beak_bottom, 9, 4);
  lv_obj_set_style_radius(beak_bottom, 2, 0);
  lv_obj_set_style_bg_color(beak_bottom, lv_color_hex(0xFFC13C), 0);
  lv_obj_set_style_border_color(beak_bottom, lv_color_hex(0x9A4A00), 0);
  lv_obj_set_style_border_width(beak_bottom, 1, 0);
  lv_obj_align(beak_bottom, LV_ALIGN_RIGHT_MID, -2, 1);

  lv_obj_t *wing = lv_obj_create(bird_container);
  lv_obj_set_size(wing, 11, 7);
  lv_obj_set_style_radius(wing, 4, 0);
  lv_obj_set_style_bg_color(wing, lv_color_hex(0xFED456), 0);
  lv_obj_set_style_bg_grad_color(wing, lv_color_hex(0xF6B031), 0);
  lv_obj_set_style_bg_grad_dir(wing, LV_GRAD_DIR_VER, 0);
  lv_obj_set_style_border_color(wing, lv_color_hex(0xB76804), 0);
  lv_obj_set_style_border_width(wing, 1, 0);
  lv_obj_set_style_shadow_width(wing, 4, 0);
  lv_obj_set_style_shadow_color(wing, lv_color_hex(0xB2650A), 0);
  lv_obj_set_style_shadow_opa(wing, LV_OPA_50, 0);
  lv_obj_align(wing, LV_ALIGN_LEFT_MID, 4, 4);
  flappy_bird_view->ui.wing = wing;

  flappy_bird_view->ui.bird = bird_container;

  // 管道创建
  for (int i = 0; i < 5; i++) {
    lv_obj_t *top_pipe = create_pipe_body(game_area);
    lv_obj_t *bottom_pipe = create_pipe_body(game_area);
    lv_obj_t *top_cap = create_pipe_cap(game_area);
    lv_obj_t *bottom_cap = create_pipe_cap(game_area);

    flappy_bird_view->ui.pipes[i * 2] = top_pipe;
    flappy_bird_view->ui.pipes[i * 2 + 1] = bottom_pipe;
    flappy_bird_view->ui.pipes[(i + 5) * 2] = top_cap;
    flappy_bird_view->ui.pipes[(i + 5) * 2 + 1] = bottom_cap;
  }

  // 分数面板
  lv_obj_t *score_panel = lv_obj_create(root);
  lv_obj_set_size(score_panel, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_align(score_panel, LV_ALIGN_TOP_LEFT, 8, 8);
  lv_obj_set_style_bg_color(score_panel, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(score_panel, LV_OPA_60, 0);
  lv_obj_set_style_radius(score_panel, 8, 0);
  lv_obj_set_style_border_width(score_panel, 0, 0);
  lv_obj_set_style_pad_hor(score_panel, 10, 0);
  lv_obj_set_style_pad_ver(score_panel, 6, 0);

  lv_obj_t *score_label = lv_label_create(score_panel);
  lv_obj_set_style_text_font(score_label, system_get_text_font(), 0);
  lv_obj_set_style_text_color(score_label, lv_color_hex(0xFFFFFF), 0);
  lv_label_set_text(score_label, "分数 0 | 最高 0");
  lv_obj_center(score_label);
  flappy_bird_view->ui.score_label = score_label;

  // 状态指示器
  lv_obj_t *status_label = lv_label_create(root);
  const char *main_key = get_main_key_name();
  char buf[64];
  snprintf(buf, sizeof(buf), "按%s起跳", main_key);
  lv_label_set_text(status_label, buf);
  lv_obj_set_style_text_font(status_label, system_get_text_font(), 0);
  lv_obj_set_style_text_color(status_label, lv_color_hex(0xFFFFFF), 0);
  lv_obj_set_style_bg_color(status_label, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(status_label, LV_OPA_70, 0);
  lv_obj_set_style_radius(status_label, 10, 0);
  lv_obj_set_style_border_width(status_label, 0, 0);
  lv_obj_set_style_pad_hor(status_label, 14, 0);
  lv_obj_set_style_pad_ver(status_label, 8, 0);
  lv_obj_align(status_label, LV_ALIGN_BOTTOM_MID, 0, -16);
  flappy_bird_view->ui.status_label = status_label;

  lv_obj_t *pause_layer = lv_obj_create(cont);
  lv_obj_set_size(pause_layer, LV_HOR_RES, LV_VER_RES);
  lv_obj_set_style_bg_color(pause_layer, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(pause_layer, LV_OPA_60, 0);
  lv_obj_set_style_border_width(pause_layer, 0, 0);
  lv_obj_set_style_pad_all(pause_layer, 0, 0);
  lv_obj_add_flag(pause_layer, LV_OBJ_FLAG_HIDDEN);
  lv_obj_clear_flag(pause_layer, LV_OBJ_FLAG_SCROLLABLE);
  flappy_bird_view->ui.pause_layer = pause_layer;

  lv_obj_t *pause_panel = lv_obj_create(pause_layer);
  lv_obj_set_size(pause_panel, LV_HOR_RES * 3 / 4, LV_VER_RES * 2 / 3);
  lv_obj_center(pause_panel);
  lv_obj_set_style_radius(pause_panel, 16, 0);
  lv_obj_set_style_pad_all(pause_panel, 14, 0);
  lv_obj_set_style_pad_row(pause_panel, 10, 0);
  lv_obj_set_style_pad_column(pause_panel, 10, 0);
  lv_obj_set_style_border_width(pause_panel, 0, 0);
  lv_obj_set_style_bg_color(pause_panel, lv_color_hex(0x1A2030), 0);
  lv_obj_set_style_bg_opa(pause_panel, LV_OPA_90, 0);
  lv_obj_set_flex_flow(pause_panel, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(pause_panel, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER);
  flappy_bird_view->ui.pause_panel = pause_panel;

  lv_obj_t *pause_title = lv_label_create(pause_panel);
  lv_label_set_text(pause_title, "暂停");
  lv_obj_set_style_text_font(pause_title, system_get_text_font(), 0);
  lv_obj_set_style_text_color(pause_title, lv_color_hex(0xFFFFFF), 0);

  lv_obj_t *pause_hint = lv_label_create(pause_panel);
  lv_label_set_text(pause_hint, "选择继续或退出");
  lv_obj_set_style_text_font(pause_hint, system_get_text_font(), 0);
  lv_obj_set_style_text_color(pause_hint, lv_color_hex(0xB0BEC5), 0);

  lv_obj_t *btn_row = lv_obj_create(pause_panel);
  lv_obj_set_width(btn_row, lv_pct(100));
  lv_obj_set_height(btn_row, LV_SIZE_CONTENT);
  lv_obj_set_style_pad_all(btn_row, 0, 0);
  lv_obj_set_style_border_width(btn_row, 0, 0);
  lv_obj_set_style_bg_opa(btn_row, LV_OPA_TRANSP, 0);
  lv_obj_set_flex_flow(btn_row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(btn_row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER);

  lv_obj_t *continue_btn = lv_button_create(btn_row);
  lv_obj_set_size(continue_btn, LV_HOR_RES / 4, 48);
  lv_obj_t *continue_label = lv_label_create(continue_btn);
  lv_label_set_text(continue_label, "继续");
  lv_obj_center(continue_label);
  flappy_bird_view->ui.pause_continue_btn = continue_btn;

  lv_obj_t *exit_btn = lv_button_create(btn_row);
  lv_obj_set_size(exit_btn, LV_HOR_RES / 4, 48);
  lv_obj_t *exit_label = lv_label_create(exit_btn);
  lv_label_set_text(exit_label, "退出");
  lv_obj_center(exit_label);
  flappy_bird_view->ui.pause_exit_btn = exit_btn;

  flappy_bird_view->game_timer = lv_timer_create(
      game_timer_cb, FLAPPY_BIRD_TIMER_PERIOD, flappy_bird_view);
  lv_timer_pause(flappy_bird_view->game_timer);

  flappy_bird_view->high_score = system_get_preference_int(FLAPPY_BIRD_HIGH_SCORE_KEY, 0);

  srand(system_get_rand_seed());
  reset_game(flappy_bird_view);

  

  return flappy_bird_view;
}

void flappy_bird_view_delete(flappy_bird_view_t *self) {
  if (self) {
    // 清理云朵对象池
    if (self->clouds) {
      for (int i = 0; i < self->max_clouds; i++) {
        if (self->clouds[i]) {
          lv_obj_del(self->clouds[i]);
        }
      }
      free(self->clouds);
    }
    if (self->clouds_active) {
      free(self->clouds_active);
    }
    if (self->cloud_x) {
      free(self->cloud_x);
    }

    if (self->game_timer) {
      lv_timer_delete(self->game_timer);
    }
    free(self);
  }
}

void flappy_bird_view_start_game(flappy_bird_view_t *self) {
  if (!self) {
    return;
  }
  reset_game(self);
  lv_timer_resume(self->game_timer);
}

void flappy_bird_view_flap(flappy_bird_view_t *self) {
  if (!self) {
    return;
  }
  if (self->game_state == FLAPPY_BIRD_GAME_OVER) {
    flappy_bird_view_start_game(self);
  }
  if (self->pause_menu_visible) {
    flappy_bird_view_hide_pause_menu(self);
  }
  if (self->game_state == FLAPPY_BIRD_GAME_READY ||
      self->game_state == FLAPPY_BIRD_GAME_PAUSED) {
                printf("--------------\n");
    flappy_bird_view_resume_game(self);
  }
  if (self->game_state == FLAPPY_BIRD_GAME_RUNNING) {
    self->bird.velocity = -5.0f * FLAPPY_BIRD_SPEED_SCALE; // 向上飞

    // 添加翅膀拍打效果
    lv_obj_set_style_transform_zoom(self->ui.wing, 120, 0); // 放大翅膀

    // 创建一次性定时器来恢复翅膀状态
    lv_timer_t *wing_timer = lv_timer_create(wing_timer_cb, 100, self);
    lv_timer_set_repeat_count(wing_timer, 1); // 只执行一次
  }
}

void flappy_bird_view_pause_game(flappy_bird_view_t *self) {
  if (!self || self->game_state != FLAPPY_BIRD_GAME_RUNNING) {
    return;
  }
  self->game_state = FLAPPY_BIRD_GAME_PAUSED;
  set_status_text(self, "游戏已暂停", false);
}

void flappy_bird_view_resume_game(flappy_bird_view_t *self) {
  if (!self) {
    return;
  }
  if (self->game_state == FLAPPY_BIRD_GAME_OVER) {
    return;
  }
  self->game_state = FLAPPY_BIRD_GAME_RUNNING;
  set_status_text(self, "", true);
  self->pause_menu_visible = false;
  hide_object(self->ui.pause_layer, true);
  lv_timer_resume(self->game_timer);
}

void flappy_bird_view_show_pause_menu(flappy_bird_view_t *self) {
  if (!self) {
    return;
  }
  if (self->game_state == FLAPPY_BIRD_GAME_RUNNING) {
    flappy_bird_view_pause_game(self);
  }
  lv_timer_pause(self->game_timer);
  self->pause_menu_visible = true;
  self->pause_menu_index = 0;
  update_pause_menu_focus(self);
  hide_object(self->ui.pause_layer, false);
}

void flappy_bird_view_hide_pause_menu(flappy_bird_view_t *self) {
  if (!self) {
    return;
  }
  self->pause_menu_visible = false;
  hide_object(self->ui.pause_layer, true);
  if (self->game_state == FLAPPY_BIRD_GAME_PAUSED ||
      self->game_state == FLAPPY_BIRD_GAME_READY) {
    lv_timer_resume(self->game_timer);
  }
}

void flappy_bird_view_pause_menu_next(flappy_bird_view_t *self, int dir) {
  if (!self || !self->pause_menu_visible) {
    return;
  }
  int next = self->pause_menu_index + dir;
  if (next < 0) {
    next = 1;
  } else if (next > 1) {
    next = 0;
  }
  self->pause_menu_index = next;
  update_pause_menu_focus(self);
}

bool flappy_bird_view_pause_menu_confirm(flappy_bird_view_t *self) {
  if (!self || !self->pause_menu_visible) {
    return false;
  }
  bool exit_game = (self->pause_menu_index == 1);
  if (!exit_game) {
    flappy_bird_view_hide_pause_menu(self);
    flappy_bird_view_resume_game(self);
  }
  return exit_game;
}

static void game_timer_cb(lv_timer_t *timer) {
  flappy_bird_view_t *view =
      (flappy_bird_view_t *)lv_timer_get_user_data(timer);

  if (!view) {
    return;
  }

  const float elapsed = (float)FLAPPY_BIRD_TIMER_PERIOD;
  update_sky(view, elapsed);

  switch (view->game_state) {
  case FLAPPY_BIRD_GAME_READY:
    update_bird_position(view);
    update_status_timer(view, elapsed);
    break;
  case FLAPPY_BIRD_GAME_PAUSED:
    update_bird_position(view);
    update_status_timer(view, elapsed);
    break;
  case FLAPPY_BIRD_GAME_OVER:
    update_bird_position(view);
    update_status_timer(view, elapsed);
    break;
  case FLAPPY_BIRD_GAME_RUNNING: {
    float scroll_px = scroll_step(1.0f);
    scroll_ground_with_step(view, scroll_px);
    update_clouds(view);

    const float speed = FLAPPY_BIRD_SPEED_SCALE;
    const float scroll = scroll_step(1.0f);
    // 更新小鸟位置
    view->bird.velocity += 0.5f * speed; // 重力效果
    view->bird.y += view->bird.velocity * speed;

    // 检查是否撞地或撞天花板
    if (view->bird.y >= FLAPPY_BIRD_SCREEN_HEIGHT - FLAPPY_BIRD_GROUND_HEIGHT -
                            FLAPPY_BIRD_BIRD_SIZE ||
        view->bird.y <= 0) {
      handle_game_over(view);
      update_bird_position(view);
      break;
    }

    // 更新管道位置
    for (int i = 0; i < 5; i++) {
      view->pipes[i].x -= scroll;

      // 如果管道移出屏幕，重置位置
      if (view->pipes[i].x < -FLAPPY_BIRD_PIPE_WIDTH) {
        // 计算最右边的管道位置
        float max_x = -100.0f;
        for (int j = 0; j < 5; j++) {
          if (view->pipes[j].x > max_x) {
            max_x = view->pipes[j].x;
          }
        }

        // 新管道至少距离最右边的管道一定距离
        float min_distance = 100.0f; // 最小间距
        view->pipes[i].x = max_x + FLAPPY_BIRD_PIPE_WIDTH + min_distance +
                           (float)(rand() % 60);

        // 确保管道间隙在合理范围内
        int gap_size = FLAPPY_BIRD_PIPE_GAP_MIN +
                       (rand() % (FLAPPY_BIRD_PIPE_GAP_MAX -
                                  FLAPPY_BIRD_PIPE_GAP_MIN + 1));
        view->pipes[i].gap_size = gap_size;

        int min_pipe_height = FLAPPY_BIRD_PIPE_MIN_HEIGHT;
        int min_gap_y = min_pipe_height + gap_size / 2;
        int max_gap_y = FLAPPY_BIRD_SCREEN_HEIGHT - FLAPPY_BIRD_GROUND_HEIGHT -
                        min_pipe_height - gap_size / 2;
        int gap_span = max_gap_y - min_gap_y;
        if (gap_span < 1) {
          gap_span = 1;
        }
        view->pipes[i].gap_y = min_gap_y + (rand() % gap_span);
        view->pipes[i].passed = false;
      }

      // 检查是否通过管道
      if (!view->pipes[i].passed &&
          view->pipes[i].x + FLAPPY_BIRD_PIPE_WIDTH <
              view->bird.x + FLAPPY_BIRD_BIRD_RADIUS) {
        view->pipes[i].passed = true;
        view->score++;
        if (view->score > view->high_score) {
          view->high_score = view->score;
        }
        update_score_label(view);
        set_status_text(view, "得分 +1", false);
      }
    }

    // 检查碰撞（修正版本）
    int bird_center_x = view->bird.x + FLAPPY_BIRD_BIRD_RADIUS;
    int bird_center_y = view->bird.y + FLAPPY_BIRD_BIRD_RADIUS;

    for (int i = 0; i < 5; i++) {
      // 检查是否与管道相交
      if (bird_center_x + FLAPPY_BIRD_BIRD_RADIUS > view->pipes[i].x &&
          bird_center_x - FLAPPY_BIRD_BIRD_RADIUS <
              view->pipes[i].x + FLAPPY_BIRD_PIPE_WIDTH) {

        int gap_size = view->pipes[i].gap_size;
        if (gap_size < FLAPPY_BIRD_PIPE_GAP_MIN) {
          gap_size = FLAPPY_BIRD_PIPE_GAP_MIN;
        } else if (gap_size > FLAPPY_BIRD_PIPE_GAP_MAX) {
          gap_size = FLAPPY_BIRD_PIPE_GAP_MAX;
        }
        int top_pipe_bottom = view->pipes[i].gap_y - gap_size / 2;
        int bottom_pipe_top = view->pipes[i].gap_y + gap_size / 2;

        // 更精确的碰撞检测
        if (bird_center_y - FLAPPY_BIRD_BIRD_RADIUS < top_pipe_bottom ||
            bird_center_y + FLAPPY_BIRD_BIRD_RADIUS > bottom_pipe_top) {
          handle_game_over(view);
          update_bird_position(view);
          break;
        }
      }
    }

    // 更新显示
    update_bird_position(view);
    update_pipes(view);

    view->frame_count++;
    update_status_timer(view, elapsed);
    break;
  }
  default:
    break;
  }
}

static void wing_timer_cb(lv_timer_t *timer) {
  flappy_bird_view_t *view =
      (flappy_bird_view_t *)lv_timer_get_user_data(timer);
  if (view) {
    lv_obj_set_style_transform_zoom(view->ui.wing, 256, 0); // 恢复正常大小
  }
  lv_timer_delete(timer); // 删除定时器本身
}
// 在 create_cloud 函数末尾，修改云朵初始位置设置部分

static const cloud_part_desc_t cloud_large_parts[] = {
    {.width = 35, .height = 28, .radius = 18, .x = 25, .y = 6},
    {.width = 28, .height = 24, .radius = 14, .x = 10, .y = 8},
    {.width = 30, .height = 26, .radius = 15, .x = 40, .y = 7},
    {.width = 24, .height = 20, .radius = 12, .x = 30, .y = 0},
    {.width = 22, .height = 18, .radius = 11, .x = 32, .y = 22}};

static const cloud_part_desc_t cloud_medium_parts[] = {
    {.width = 28, .height = 22, .radius = 14, .x = 18, .y = 4},
    {.width = 22, .height = 18, .radius = 11, .x = 6, .y = 6},
    {.width = 24, .height = 20, .radius = 12, .x = 32, .y = 5},
    {.width = 18, .height = 14, .radius = 9, .x = 22, .y = 0}};

static const cloud_part_desc_t cloud_small_parts[] = {
    {.width = 40, .height = 18, .radius = 9, .x = 15, .y = 4},
    {.width = 20, .height = 14, .radius = 10, .x = 5, .y = 6},
    {.width = 22, .height = 16, .radius = 11, .x = 43, .y = 5}};

static const cloud_desc_t cloud_descs[] = {
    {.width = 80,
     .height = 40,
     .parts = cloud_large_parts,
     .part_count = ARRAY_SIZE(cloud_large_parts)},
    {.width = 60,
     .height = 30,
     .parts = cloud_medium_parts,
     .part_count = ARRAY_SIZE(cloud_medium_parts)},
    {.width = 70,
     .height = 25,
     .parts = cloud_small_parts,
     .part_count = ARRAY_SIZE(cloud_small_parts)},
};

static void create_cloud_parts(lv_obj_t *cloud, const cloud_part_desc_t *parts,
                               size_t part_count) {
  for (size_t i = 0; i < part_count; i++) {
    lv_obj_t *part = lv_obj_create(cloud);
    lv_obj_set_size(part, parts[i].width, parts[i].height);
    lv_obj_set_style_radius(part, parts[i].radius, 0);
    lv_obj_set_style_bg_color(part, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_border_width(part, 0, 0);
    lv_obj_set_style_pad_all(part, 0, 0);
    lv_obj_set_pos(part, parts[i].x, parts[i].y);
  }
}

static lv_obj_t *create_cloud_obj(flappy_bird_view_t *view) {
  const cloud_desc_t *desc = &cloud_descs[rand() % ARRAY_SIZE(cloud_descs)];

  lv_obj_t *cloud = lv_obj_create(view->ui.cloud_layer);
  lv_obj_set_style_bg_opa(cloud, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(cloud, 0, 0);
  lv_obj_set_style_pad_all(cloud, 0, 0);
  lv_obj_set_style_radius(cloud, 0, 0);
  lv_obj_remove_flag(cloud, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_set_size(cloud, desc->width, desc->height);
  create_cloud_parts(cloud, desc->parts, desc->part_count);

  return cloud;
}

static void create_cloud(flappy_bird_view_t *view) {
  int cloud_index = -1;

  // 查找对象池中的空闲位置
  for (int i = 0; i < view->max_clouds; i++) {
    if (!view->clouds_active[i]) {
      cloud_index = i;
      break;
    }
  }

  // 如果没有空闲位置，直接返回
  if (cloud_index == -1) {
    return;
  }

  // 如果位置还没有云朵对象，则创建
  if (!view->clouds[cloud_index]) {
    view->clouds[cloud_index] = create_cloud_obj(view);
  }

  lv_obj_t *cloud = view->clouds[cloud_index];
  int cloud_x;
  int cloud_y;

  if (view->cloud_count == 0 && view->cloud_has_create_init == false) {
    cloud_x = (FLAPPY_BIRD_SCREEN_WIDTH / 4) +
              (rand() % (FLAPPY_BIRD_SCREEN_WIDTH / 2));
    cloud_y = rand() % (FLAPPY_BIRD_SCREEN_HEIGHT / 3);
    view->cloud_has_create_init = true;
  } else {
    cloud_x = FLAPPY_BIRD_SCREEN_WIDTH + 10;
    cloud_y = rand() % (FLAPPY_BIRD_SCREEN_HEIGHT / 3);
  }

  lv_obj_set_pos(cloud, cloud_x, cloud_y);
  view->cloud_x[cloud_index] = (float)cloud_x;
  lv_obj_clear_flag(cloud, LV_OBJ_FLAG_HIDDEN);

  view->clouds_active[cloud_index] = true;
  view->cloud_count++;
}

static void update_clouds(flappy_bird_view_t *view) {
  if (!view) {
    return;
  }
  if (view->game_state == FLAPPY_BIRD_GAME_PAUSED ||
      view->game_state == FLAPPY_BIRD_GAME_OVER) {
    return;
  }

  for (int i = 0; i < view->max_clouds; i++) {
    if (view->clouds_active[i] && view->clouds[i]) {
      lv_obj_t *cloud = view->clouds[i];
      float x = view->cloud_x[i];
      x -= scroll_step(0.5f);

      if (x < -lv_obj_get_width(cloud)) {
        lv_obj_add_flag(cloud, LV_OBJ_FLAG_HIDDEN);
        view->clouds_active[i] = false;
        view->cloud_count--;
      } else {
        view->cloud_x[i] = x;
        lv_obj_set_x(cloud, (lv_coord_t)x);
      }
    }
  }

  view->cloud_generation_timer += 1;

  if (view->cloud_generation_timer >= view->next_cloud_frame) {
    view->cloud_generation_timer = 0;
    view->next_cloud_frame = 30 + (rand() % 70);

    if ((rand() % 100) < 70) {
      create_cloud(view);
    }
  }
}

static void destroy_clouds(flappy_bird_view_t *view) {
  // 重置对象池状态（隐藏而不是销毁）
  for (int i = 0; i < view->max_clouds; i++) {
    if (view->clouds[i]) {
      lv_obj_add_flag(view->clouds[i], LV_OBJ_FLAG_HIDDEN);
      view->clouds_active[i] = false;
    }
  }
  view->cloud_count = 0;
}

static lv_obj_t *create_pipe_body(lv_obj_t *parent) {
  lv_obj_t *pipe = lv_obj_create(parent);
  lv_obj_set_style_bg_color(pipe, lv_color_hex(0x70c440), 0);
  lv_obj_set_style_bg_grad_color(pipe, lv_color_hex(0x56a032), 0);
  lv_obj_set_style_bg_grad_dir(pipe, LV_GRAD_DIR_HOR, 0);
  lv_obj_set_style_radius(pipe, 0, 0);
  lv_obj_set_style_border_width(pipe, 0, 0);
  lv_obj_set_width(pipe, FLAPPY_BIRD_PIPE_WIDTH);
  lv_obj_set_style_pad_all(pipe, 0, 0);
  lv_obj_remove_flag(pipe, LV_OBJ_FLAG_SCROLLABLE);
  return pipe;
}

static lv_obj_t *create_pipe_cap(lv_obj_t *parent) {
  lv_obj_t *cap = lv_obj_create(parent);
  lv_obj_set_size(cap, FLAPPY_BIRD_PIPE_WIDTH + 4, 24);
  lv_obj_set_style_bg_color(cap, lv_color_hex(0x56a032), 0);
  lv_obj_set_style_bg_grad_color(cap, lv_color_hex(0x3d7a25), 0);
  lv_obj_set_style_bg_grad_dir(cap, LV_GRAD_DIR_HOR, 0);
  lv_obj_set_style_radius(cap, 2, 0);
  lv_obj_set_style_border_width(cap, 0, 0);
  lv_obj_set_style_pad_all(cap, 0, 0);
  lv_obj_remove_flag(cap, LV_OBJ_FLAG_SCROLLABLE);
  return cap;
}
