#include "snake_view.h"
#include "../../page/page.h"
#include "../../system.h"
#include "../../utils/page_manager/inc/page_manager.h"
#include "../dialog_yes_no/dialog_yes_no.h"
#include "../style_utils.h"
#include <src/core/lv_obj.h>
#include <src/display/lv_display.h>
#include <src/misc/lv_color.h>
#include <src/misc/lv_timer.h>
#include <stdlib.h>
#include <time.h>

static void game_timer_cb(lv_timer_t *timer);

// 简洁网格容器
static void create_grid(snake_view_t *view) {
  lv_obj_t *grid_cont = lv_obj_create(view->ui.game_area);
  lv_obj_set_style_pad_all(grid_cont, 8, 0);
  lv_obj_remove_flag(grid_cont, LV_OBJ_FLAG_SCROLLABLE);

  // 简洁边框和背景
  lv_obj_set_style_border_width(grid_cont, 2, 0);
  lv_obj_set_style_border_color(grid_cont, lv_color_hex(0x4A90E2), 0);
  lv_obj_set_style_bg_color(grid_cont, lv_color_hex(0xf8f9fa), 0);
  lv_obj_set_style_radius(grid_cont, 8, 0);
  lv_obj_set_style_shadow_width(grid_cont, 4, 0);
  lv_obj_set_style_shadow_color(grid_cont, lv_color_hex(0x4A90E2), 0);
  lv_obj_set_style_shadow_opa(grid_cont, LV_OPA_20, 0);

  // 计算网格大小
  int grid_width = SNAKE_GRID_WIDTH * SNAKE_CELL_SIZE + 16;
  int grid_height = SNAKE_GRID_HEIGHT * SNAKE_CELL_SIZE + 16;

  lv_obj_set_size(grid_cont, grid_width, grid_height);
  lv_obj_center(grid_cont);
  view->ui.grid_cont = grid_cont;

  // 创建网格单元格
  for (int row = 0; row < SNAKE_GRID_HEIGHT; row++) {
    for (int col = 0; col < SNAKE_GRID_WIDTH; col++) {
      lv_obj_t *cell = lv_obj_create(grid_cont);
      lv_obj_set_size(cell, SNAKE_CELL_SIZE - 4, SNAKE_CELL_SIZE - 4);
      lv_obj_set_pos(cell, col * SNAKE_CELL_SIZE + 2,
                     row * SNAKE_CELL_SIZE + 2);
      lv_obj_set_style_radius(cell, 3, 0);
      lv_obj_set_style_border_width(cell, 1, 0);
      lv_obj_set_style_border_color(cell, lv_color_hex(0xe0e0e0), 0);
      lv_obj_set_style_bg_color(cell, lv_color_hex(0xffffff), 0);
      lv_obj_set_style_pad_all(cell, 0, 0);
      lv_obj_clear_flag(cell, LV_OBJ_FLAG_SCROLLABLE);

      view->ui.grid_cells[row][col] = cell;
    }
  }
}

// 简洁 update_grid 函数
static void update_grid(snake_view_t *view) {
  // 清空网格
  for (int row = 0; row < SNAKE_GRID_HEIGHT; row++) {
    for (int col = 0; col < SNAKE_GRID_WIDTH; col++) {
      lv_obj_t *cell = view->ui.grid_cells[row][col];
      lv_obj_set_style_bg_color(cell, lv_color_hex(0xffffff), 0);
      lv_obj_set_style_radius(cell, 3, 0);
      lv_obj_set_style_border_width(cell, 1, 0);
      lv_obj_set_style_border_color(cell, lv_color_hex(0xe0e0e0), 0);
      lv_obj_set_style_transform_width(cell, 0, 0);
      lv_obj_set_style_transform_height(cell, 0, 0);
    }
  }

  // 绘制食物
  lv_obj_t *food_cell = view->ui.grid_cells[view->food.y][view->food.x];
  lv_obj_set_style_bg_color(food_cell, lv_color_hex(0xFF6B35), 0);
  lv_obj_set_style_radius(food_cell, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_border_width(food_cell, 1, 0);
  lv_obj_set_style_border_color(food_cell, lv_color_hex(0xFFA726), 0);
  lv_obj_set_style_transform_width(food_cell, 2, 0);
  lv_obj_set_style_transform_height(food_cell, 2, 0);

  // 绘制蛇身 - 现代扁平化设计
  for (int i = 0; i < view->snake_length; i++) {
    if (view->snake_body[i].x >= 0 &&
        view->snake_body[i].x < SNAKE_GRID_WIDTH &&
        view->snake_body[i].y >= 0 &&
        view->snake_body[i].y < SNAKE_GRID_HEIGHT) {

      lv_obj_t *snake_cell =
          view->ui.grid_cells[view->snake_body[i].y][view->snake_body[i].x];

      if (i == 0) {
        // 蛇头 - 简洁设计
        lv_obj_set_style_bg_color(snake_cell, lv_color_hex(0x27ae60), 0);
        lv_obj_set_style_radius(snake_cell, 6, 0);
        lv_obj_set_style_border_width(snake_cell, 1, 0);
        lv_obj_set_style_border_color(snake_cell, lv_color_hex(0x229954), 0);
        lv_obj_set_style_transform_width(snake_cell, 2, 0);
        lv_obj_set_style_transform_height(snake_cell, 2, 0);

        // 根据方向绘制蛇眼 - 更像蛇的设计
        static lv_obj_t *left_eye = NULL, *right_eye = NULL, *tongue = NULL;

        if (left_eye)
          lv_obj_del(left_eye);
        if (right_eye)
          lv_obj_del(right_eye);
        if (tongue)
          lv_obj_del(tongue);
        left_eye = right_eye = tongue = NULL;

        switch (view->direction) {
        case SNAKE_DIR_RIGHT:
          left_eye = lv_obj_create(snake_cell);
          lv_obj_set_size(left_eye, 3, 3);
          lv_obj_set_style_bg_color(left_eye, lv_color_hex(0xffd700), 0);
          lv_obj_set_style_radius(left_eye, LV_RADIUS_CIRCLE, 0);
          lv_obj_set_align(left_eye, LV_ALIGN_TOP_RIGHT);
          lv_obj_set_style_margin_top(left_eye, 3, 0);
          lv_obj_set_style_margin_right(left_eye, 2, 0);

          right_eye = lv_obj_create(snake_cell);
          lv_obj_set_size(right_eye, 3, 3);
          lv_obj_set_style_bg_color(right_eye, lv_color_hex(0xffd700), 0);
          lv_obj_set_style_radius(right_eye, LV_RADIUS_CIRCLE, 0);
          lv_obj_set_align(right_eye, LV_ALIGN_BOTTOM_RIGHT);
          lv_obj_set_style_margin_bottom(right_eye, 3, 0);
          lv_obj_set_style_margin_right(right_eye, 2, 0);

          // // 分叉舌头
          // tongue = lv_obj_create(snake_cell);
          // lv_obj_set_size(tongue, 4, 2);
          // lv_obj_set_style_bg_color(tongue, lv_color_hex(0xff4444), 0);
          // lv_obj_set_style_radius(tongue, 1, 0);
          // lv_obj_set_align(tongue, LV_ALIGN_RIGHT_MID);
          // lv_obj_set_style_margin_right(tongue, -2, 0);
          break;

        case SNAKE_DIR_LEFT:
          left_eye = lv_obj_create(snake_cell);
          lv_obj_set_size(left_eye, 3, 3);
          lv_obj_set_style_bg_color(left_eye, lv_color_hex(0xffd700), 0);
          lv_obj_set_style_radius(left_eye, LV_RADIUS_CIRCLE, 0);
          lv_obj_set_align(left_eye, LV_ALIGN_TOP_LEFT);
          lv_obj_set_style_margin_top(left_eye, 3, 0);
          lv_obj_set_style_margin_left(left_eye, 2, 0);

          right_eye = lv_obj_create(snake_cell);
          lv_obj_set_size(right_eye, 3, 3);
          lv_obj_set_style_bg_color(right_eye, lv_color_hex(0xffd700), 0);
          lv_obj_set_style_radius(right_eye, LV_RADIUS_CIRCLE, 0);
          lv_obj_set_align(right_eye, LV_ALIGN_BOTTOM_LEFT);
          lv_obj_set_style_margin_bottom(right_eye, 3, 0);
          lv_obj_set_style_margin_left(right_eye, 2, 0);

          // tongue = lv_obj_create(snake_cell);
          // lv_obj_set_size(tongue, 4, 2);
          // lv_obj_set_style_bg_color(tongue, lv_color_hex(0xff4444), 0);
          // lv_obj_set_style_radius(tongue, 1, 0);
          // lv_obj_set_align(tongue, LV_ALIGN_LEFT_MID);
          // lv_obj_set_style_margin_left(tongue, -2, 0);
          break;

        case SNAKE_DIR_UP:
          left_eye = lv_obj_create(snake_cell);
          lv_obj_set_size(left_eye, 3, 3);
          lv_obj_set_style_bg_color(left_eye, lv_color_hex(0xffd700), 0);
          lv_obj_set_style_radius(left_eye, LV_RADIUS_CIRCLE, 0);
          lv_obj_set_align(left_eye, LV_ALIGN_TOP_LEFT);
          lv_obj_set_style_margin_top(left_eye, 2, 0);
          lv_obj_set_style_margin_left(left_eye, 3, 0);

          right_eye = lv_obj_create(snake_cell);
          lv_obj_set_size(right_eye, 3, 3);
          lv_obj_set_style_bg_color(right_eye, lv_color_hex(0xffd700), 0);
          lv_obj_set_style_radius(right_eye, LV_RADIUS_CIRCLE, 0);
          lv_obj_set_align(right_eye, LV_ALIGN_TOP_RIGHT);
          lv_obj_set_style_margin_top(right_eye, 2, 0);
          lv_obj_set_style_margin_right(right_eye, 3, 0);

          // tongue = lv_obj_create(snake_cell);
          // lv_obj_set_size(tongue, 2, 4);
          // lv_obj_set_style_bg_color(tongue, lv_color_hex(0xff4444), 0);
          // lv_obj_set_style_radius(tongue, 1, 0);
          // lv_obj_set_align(tongue, LV_ALIGN_TOP_MID);
          // lv_obj_set_style_margin_top(tongue, -2, 0);
          break;

        case SNAKE_DIR_DOWN:
          left_eye = lv_obj_create(snake_cell);
          lv_obj_set_size(left_eye, 3, 3);
          lv_obj_set_style_bg_color(left_eye, lv_color_hex(0xffd700), 0);
          lv_obj_set_style_radius(left_eye, LV_RADIUS_CIRCLE, 0);
          lv_obj_set_align(left_eye, LV_ALIGN_BOTTOM_LEFT);
          lv_obj_set_style_margin_bottom(left_eye, 2, 0);
          lv_obj_set_style_margin_left(left_eye, 3, 0);

          right_eye = lv_obj_create(snake_cell);
          lv_obj_set_size(right_eye, 3, 3);
          lv_obj_set_style_bg_color(right_eye, lv_color_hex(0xffd700), 0);
          lv_obj_set_style_radius(right_eye, LV_RADIUS_CIRCLE, 0);
          lv_obj_set_align(right_eye, LV_ALIGN_BOTTOM_RIGHT);
          lv_obj_set_style_margin_bottom(right_eye, 2, 0);
          lv_obj_set_style_margin_right(right_eye, 3, 0);

          // tongue = lv_obj_create(snake_cell);
          // lv_obj_set_size(tongue, 2, 4);
          // lv_obj_set_style_bg_color(tongue, lv_color_hex(0xff4444), 0);
          // lv_obj_set_style_radius(tongue, 1, 0);
          // lv_obj_set_align(tongue, LV_ALIGN_BOTTOM_MID);
          // lv_obj_set_style_margin_bottom(tongue, -2, 0);
          break;
        }

      } else {
        // 蛇身 - 简洁设计
        lv_obj_set_style_bg_color(snake_cell, lv_color_hex(0x52c77e), 0);
        lv_obj_set_style_radius(snake_cell, 5, 0);
        lv_obj_set_style_border_width(snake_cell, 1, 0);
        lv_obj_set_style_border_color(snake_cell, lv_color_hex(0x40a05c), 0);
      }
    }
  }

  // 更新分数 - 现代简约风格
  char score_str[32];
  snprintf(score_str, sizeof(score_str), "分数: %d", view->score);
  lv_label_set_text(view->ui.score_label, score_str);
}

static void generate_food(snake_view_t *view) {
  bool on_snake;
  do {
    on_snake = false;
    view->food.x = rand() % SNAKE_GRID_WIDTH;
    view->food.y = rand() % SNAKE_GRID_HEIGHT;

    // Check if food is on snake
    for (int i = 0; i < view->snake_length; i++) {
      if (view->snake_body[i].x == view->food.x &&
          view->snake_body[i].y == view->food.y) {
        on_snake = true;
        break;
      }
    }
  } while (on_snake);
}

static void reset_game(snake_view_t *view) {
  if (view->score > view->high_score) {
    view->high_score = view->score;
  }

  // Initialize snake
  view->snake_length = 3;
  view->snake_body[0].x = SNAKE_GRID_WIDTH / 2;
  view->snake_body[0].y = SNAKE_GRID_HEIGHT / 2;
  view->snake_body[1].x = SNAKE_GRID_WIDTH / 2 - 1;
  view->snake_body[1].y = SNAKE_GRID_HEIGHT / 2;
  view->snake_body[2].x = SNAKE_GRID_WIDTH / 2 - 2;
  view->snake_body[2].y = SNAKE_GRID_HEIGHT / 2;

  view->direction = SNAKE_DIR_RIGHT;
  view->score = 0;
  view->game_over = false;

  generate_food(view);
  update_grid(view);
}

snake_view_t *snake_view_create(lv_obj_t *root) {
  style_utils_set_root_style(root);
  snake_view_t *snake_view = (snake_view_t *)calloc(1, sizeof(snake_view_t));

  lv_obj_t *cont = lv_obj_create(root);
  style_utils_set_main_cont_style(cont);
  lv_obj_set_size(cont, LV_HOR_RES, LV_VER_RES);
  lv_obj_set_style_pad_all(cont, 0, 0);
  lv_obj_set_style_radius(cont, 0, 0);
  lv_obj_set_style_border_width(cont, 0, 0);
  snake_view->ui.cont = cont;

  lv_obj_t *game_area = lv_obj_create(cont);
  lv_obj_set_size(game_area, LV_HOR_RES, LV_VER_RES);
  lv_obj_set_pos(game_area, 0, 0);
  lv_obj_set_style_pad_all(game_area, 0, 0);
  lv_obj_set_style_radius(game_area, 0, 0);
  lv_obj_set_style_border_width(game_area, 0, 0);
  lv_obj_set_style_bg_color(game_area, lv_color_hex(0xf8f9fa), 0);
  snake_view->ui.game_area = game_area;

  // 分数面板
  lv_obj_t *score_panel = lv_obj_create(root);
  lv_obj_set_size(score_panel, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_align(score_panel, LV_ALIGN_TOP_RIGHT, -15, 15);
  lv_obj_set_style_bg_color(score_panel, lv_color_hex(0x27ae60), 0);
  lv_obj_set_style_bg_opa(score_panel, LV_OPA_90, 0);
  lv_obj_set_style_radius(score_panel, 6, 0);
  lv_obj_set_style_border_width(score_panel, 0, 0);
  lv_obj_set_style_pad_hor(score_panel, 12, 0);
  lv_obj_set_style_pad_ver(score_panel, 6, 0);

  lv_obj_t *score_label = lv_label_create(score_panel);
  lv_obj_set_style_text_font(score_label, system_get_text_font(), 0);
  lv_obj_set_style_text_color(score_label, lv_color_hex(0xffffff), 0);
  lv_label_set_text(score_label, "分数: 0");
  lv_obj_center(score_label);
  snake_view->ui.score_label = score_label;

  // 状态指示器
  lv_obj_t *status_label = lv_label_create(root);
  lv_label_set_text(status_label, "");
  lv_obj_set_style_text_font(status_label, system_get_text_font(), 0);
  lv_obj_set_style_text_color(status_label, lv_color_hex(0x6c757d), 0);
  lv_obj_set_style_bg_color(status_label, lv_color_hex(0xffffff), 0);
  lv_obj_set_style_bg_opa(status_label, LV_OPA_90, 0);
  lv_obj_set_style_radius(status_label, 4, 0);
  lv_obj_set_style_border_width(status_label, 1, 0);
  lv_obj_set_style_border_color(status_label, lv_color_hex(0xdee2e6), 0);
  lv_obj_set_style_pad_hor(status_label, 12, 0);
  lv_obj_set_style_pad_ver(status_label, 6, 0);
  lv_obj_align(status_label, LV_ALIGN_BOTTOM_MID, 0, -20);
  lv_obj_add_flag(status_label, LV_OBJ_FLAG_HIDDEN);
  snake_view->ui.status_label = status_label;

  create_grid(snake_view);

  snake_view->game_timer = lv_timer_create(game_timer_cb, 300, snake_view);
  lv_timer_pause(snake_view->game_timer);

  srand(time(NULL));
  reset_game(snake_view);
  snake_view->game_state = SNAKE_GAME_RUNNING;

  return snake_view;
}

void snake_view_delete(snake_view_t *self) {
  if (self) {
    if (self->game_timer) {
      lv_timer_delete(self->game_timer);
    }
    free(self);
  }
}

void snake_view_start_game(snake_view_t *self) {
  reset_game(self);
  lv_timer_resume(self->game_timer);
}

void snake_view_change_direction(snake_view_t *self,
                                 snake_direction_t new_dir) {
  // Prevent 180-degree turns
  if ((self->direction == SNAKE_DIR_UP && new_dir != SNAKE_DIR_DOWN) ||
      (self->direction == SNAKE_DIR_DOWN && new_dir != SNAKE_DIR_UP) ||
      (self->direction == SNAKE_DIR_LEFT && new_dir != SNAKE_DIR_RIGHT) ||
      (self->direction == SNAKE_DIR_RIGHT && new_dir != SNAKE_DIR_LEFT)) {
    self->direction = new_dir;
  }
}

// 修改游戏结束对话框回调以清除状态显示
static void game_over_dialog_cb(dialog_yes_no_result_t result,
                                void *user_data) {
  snake_view_t *view = (snake_view_t *)user_data;
  lv_obj_add_flag(view->ui.status_label, LV_OBJ_FLAG_HIDDEN);
  lv_label_set_text(view->ui.status_label, "");

  switch (result) {
  case DIALOG_YES_NO_RESULT_YES:
    snake_view_start_game(view);
    break;
  case DIALOG_YES_NO_RESULT_NO:
    page_back();
    break;
  default:
    break;
  }
}

static void show_game_over(snake_view_t *view) {
  char message[128];
  snprintf(message, sizeof(message),
           "当前分数: %d\n最高分数: %d\n是否重新开始？", view->score,
           view->high_score);
  dialog_yes_no_open("游戏结束", message, game_over_dialog_cb, (void *)view);
}

// 修改游戏暂停和恢复函数以更新状态显示
void snake_view_pause_game(snake_view_t *self) {
  if (self->game_state == SNAKE_GAME_RUNNING) {
    self->game_state = SNAKE_GAME_PAUSED;
    lv_timer_pause(self->game_timer);
    lv_obj_clear_flag(self->ui.status_label, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(self->ui.status_label, "游戏已暂停");
  }
}

void snake_view_resume_game(snake_view_t *self) {
  if (self->game_state == SNAKE_GAME_PAUSED) {
    self->game_state = SNAKE_GAME_RUNNING;
    lv_timer_resume(self->game_timer);
    lv_obj_add_flag(self->ui.status_label, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(self->ui.status_label, "");
  }
}

// 动画重置函数
static void snake_head_animation_reset_cb(lv_timer_t *timer) {
  snake_view_t *view = (snake_view_t *)lv_timer_get_user_data(timer);
  if (view && view->snake_length > 0) {
    lv_obj_t *head_cell =
        view->ui.grid_cells[view->snake_body[0].y][view->snake_body[0].x];
    if (head_cell) {
      lv_obj_set_style_transform_width(head_cell, 2, 0);
      lv_obj_set_style_transform_height(head_cell, 2, 0);
    }
  }
  lv_timer_delete(timer);
}

// 现代简洁游戏计时器回调
static void game_timer_cb(lv_timer_t *timer) {
  snake_view_t *view = (snake_view_t *)lv_timer_get_user_data(timer);

  if (view->game_state != SNAKE_GAME_RUNNING) {
    return;
  }

  if (view->game_over) {
    lv_timer_pause(timer);
    return;
  }

  // 计算新头部位置
  snake_point_t new_head = view->snake_body[0];

  switch (view->direction) {
  case SNAKE_DIR_UP:
    new_head.y--;
    break;
  case SNAKE_DIR_DOWN:
    new_head.y++;
    break;
  case SNAKE_DIR_LEFT:
    new_head.x--;
    break;
  case SNAKE_DIR_RIGHT:
    new_head.x++;
    break;
  }

  // 检查墙壁碰撞
  if (new_head.x < 0 || new_head.x >= SNAKE_GRID_WIDTH || new_head.y < 0 ||
      new_head.y >= SNAKE_GRID_HEIGHT) {
    view->game_over = true;
    show_game_over(view);
    return;
  }

  // 检查自身碰撞
  for (int i = 0; i < view->snake_length; i++) {
    if (view->snake_body[i].x == new_head.x &&
        view->snake_body[i].y == new_head.y) {
      view->game_over = true;
      show_game_over(view);
      return;
    }
  }

  // 移动蛇身
  for (int i = view->snake_length - 1; i > 0; i--) {
    view->snake_body[i] = view->snake_body[i - 1];
  }

  // 设置新头部位置
  view->snake_body[0] = new_head;

  // 检查是否吃到食物
  if (new_head.x == view->food.x && new_head.y == view->food.y) {
    // 增加分数
    view->score += 10;

    // 增长蛇身
    if (view->snake_length < 100) {
      view->snake_length++;
      // 在末尾添加新段落
      if (view->snake_length > 1) {
        view->snake_body[view->snake_length - 1] =
            view->snake_body[view->snake_length - 2];
      }
    }

    // 生成新食物
    generate_food(view);
  }

  update_grid(view);

  // 吃食物时的缩放动画
  if (view->snake_length > 0) {
    lv_obj_t *head_cell =
        view->ui.grid_cells[view->snake_body[0].y][view->snake_body[0].x];
    if (head_cell) {
      lv_obj_set_style_transform_width(head_cell, 4, 0);
      lv_obj_set_style_transform_height(head_cell, 4, 0);
      lv_timer_t *reset_timer =
          lv_timer_create(snake_head_animation_reset_cb, 150, view);
    }
  }
}