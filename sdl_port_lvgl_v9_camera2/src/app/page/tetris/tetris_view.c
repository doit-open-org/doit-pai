#include "tetris_view.h"
#include "../../system.h"
#include "../../utils/page_manager/inc/page_config.h"
#include "../style_utils.h"
#include <src/core/lv_obj.h>
#include <src/core/lv_obj_style_gen.h>
#include <src/display/lv_display.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void tetris_timer_cb(lv_timer_t *timer);
static void help_scroll_timer_cb(lv_timer_t *timer);
static void hide_score_popup(tetris_view_t *view);
static void show_score_popup(tetris_view_t *view, int score_added);
static void hide_record_popup(tetris_view_t *view);
static void show_record_popup(tetris_view_t *view);
static void hide_game_over_popup(tetris_view_t *view);
static void show_game_over_popup(tetris_view_t *view);
static void record_popup_anim_ready_cb(lv_anim_t *a);
static void score_popup_anim_ready_cb(lv_anim_t *a);
static void fade_out_anim_exec_cb(void *obj, int32_t value);
static lv_color_t get_piece_light_color(int idx);
static lv_color_t get_piece_dark_color(int idx);
static bool is_valid_position(tetris_view_t *view, const tetris_piece_t *piece,
                              int8_t new_x, int8_t new_y);
static int get_ghost_piece_y(tetris_view_t *view);
static void apply_3d_block_style(lv_obj_t *obj, int color_idx, bool is_ghost);
static void update_score_display(tetris_view_t *view);

static const char *get_main_key_name(void) {
  system_device_type_t device_type = system_get_device_type();
  if (device_type == SYSTEM_DEVICE_TYPE_GEN_5) {
    return "主按键";
  } else {
    return "拍照键";
  }
}

static const char *get_horizontal_key_hint(void) {
  system_device_type_t device_type = system_get_device_type();
  if (device_type == SYSTEM_DEVICE_TYPE_GEN_5) {
    return "";
  } else {
    return "• 短按左右键:左右移动\n";
  }
}

static const int8_t SHAPES[TETRIS_SHAPE_COUNT][4][4][2] = {
    // I
    {
        {{0, 0}, {1, 0}, {2, 0}, {3, 0}},
        {{1, 0}, {1, 1}, {1, 2}, {1, 3}},
        {{0, 0}, {1, 0}, {2, 0}, {3, 0}},
        {{1, 0}, {1, 1}, {1, 2}, {1, 3}},
    },
    // O
    {
        {{0, 0}, {1, 0}, {0, 1}, {1, 1}},
        {{0, 0}, {1, 0}, {0, 1}, {1, 1}},
        {{0, 0}, {1, 0}, {0, 1}, {1, 1}},
        {{0, 0}, {1, 0}, {0, 1}, {1, 1}},
    },
    // T
    {
        {{0, 0}, {1, 0}, {2, 0}, {1, 1}},
        {{1, 0}, {1, 1}, {0, 1}, {1, 2}},
        {{1, 0}, {0, 1}, {1, 1}, {2, 1}},
        {{1, 0}, {2, 1}, {1, 1}, {1, 2}},
    },
    // S
    {
        {{1, 0}, {2, 0}, {0, 1}, {1, 1}},
        {{1, 0}, {1, 1}, {2, 1}, {2, 2}},
        {{1, 0}, {2, 0}, {0, 1}, {1, 1}},
        {{1, 0}, {1, 1}, {2, 1}, {2, 2}},
    },
    // Z
    {
        {{0, 0}, {1, 0}, {1, 1}, {2, 1}},
        {{2, 0}, {1, 1}, {2, 1}, {1, 2}},
        {{0, 0}, {1, 0}, {1, 1}, {2, 1}},
        {{2, 0}, {1, 1}, {2, 1}, {1, 2}},
    },
    // J
    {
        {{0, 0}, {0, 1}, {1, 1}, {2, 1}},
        {{1, 0}, {2, 0}, {1, 1}, {1, 2}},
        {{0, 1}, {1, 1}, {2, 1}, {2, 2}},
        {{1, 0}, {1, 1}, {0, 2}, {1, 2}},
    },
    // L
    {
        {{2, 0}, {0, 1}, {1, 1}, {2, 1}},
        {{1, 0}, {1, 1}, {1, 2}, {2, 2}},
        {{0, 1}, {1, 1}, {2, 1}, {0, 2}},
        {{0, 0}, {1, 0}, {1, 1}, {1, 2}},
    },
};

static lv_color_t piece_color_from_index(int idx) {
  static const uint32_t color_values[TETRIS_SHAPE_COUNT] = {
      0x00F0FF, // I - Cyan
      0xFFEB3B, // O - Yellow
      0xE040FB, // T - Purple
      0x69F0AE, // S - Green
      0xFF5252, // Z - Red
      0x448AFF, // J - Blue
      0xFF9800, // L - Orange
  };
  if (idx < 0 || idx >= TETRIS_SHAPE_COUNT) {
    idx = 0;
  }
  return lv_color_hex(color_values[idx]);
}

static lv_color_t get_piece_light_color(int idx) {
  static const uint32_t light_colors[TETRIS_SHAPE_COUNT] = {
      0xB0FFFF, // I - Light Cyan
      0xFFFFAA, // O - Light Yellow
      0xE080FF, // T - Light Purple
      0xA0FFD0, // S - Light Green
      0xFF9090, // Z - Light Red
      0x90B0FF, // J - Light Blue
      0xFFB880, // L - Light Orange
  };
  if (idx < 0 || idx >= TETRIS_SHAPE_COUNT) {
    idx = 0;
  }
  return lv_color_hex(light_colors[idx]);
}

static lv_color_t get_piece_dark_color(int idx) {
  static const uint32_t dark_colors[TETRIS_SHAPE_COUNT] = {
      0x0090A0, // I - Dark Cyan
      0xB8A600, // O - Dark Yellow
      0x9000A0, // T - Dark Purple
      0x00A050, // S - Dark Green
      0xC00000, // Z - Dark Red
      0x0050C0, // J - Dark Blue
      0xC06000, // L - Dark Orange
  };
  if (idx < 0 || idx >= TETRIS_SHAPE_COUNT) {
    idx = 0;
  }
  return lv_color_hex(dark_colors[idx]);
}

static int get_ghost_piece_y(tetris_view_t *view) {
  if (!view) {
    return 0;
  }

  // Check if any block is already at the bottom or out of bounds
  bool at_bottom = false;
  for (int i = 0; i < 4; i++) {
    int8_t y = view->current_piece.blocks[i].y;
    if (y >= TETRIS_BOARD_HEIGHT - 1) {
      at_bottom = true;
      break;
    }
  }

  // If any block is at the bottom, no ghost offset
  if (at_bottom) {
    return 0;
  }

  int ghost_y_offset = 0;
  while (is_valid_position(view, &view->current_piece, 0, ghost_y_offset + 1)) {
    ghost_y_offset++;
  }

  return ghost_y_offset;
}

static void apply_3d_block_style(lv_obj_t *obj, int color_idx, bool is_ghost) {
  lv_color_t base_color = piece_color_from_index(color_idx);
  lv_color_t light_color = get_piece_light_color(color_idx);
  lv_color_t dark_color = get_piece_dark_color(color_idx);

  if (is_ghost) {
    lv_obj_set_style_bg_color(obj, base_color, 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_20, 0);
    lv_obj_set_style_border_width(obj, 1, 0);
    lv_obj_set_style_border_color(obj, light_color, 0);
    lv_obj_set_style_border_opa(obj, LV_OPA_50, 0);
    lv_obj_set_style_shadow_width(obj, 0, 0);
  } else {
    lv_obj_set_style_bg_color(obj, base_color, 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);

    lv_obj_set_style_border_width(obj, 2, 0);
    lv_obj_set_style_border_color(obj, light_color, 0);

    lv_obj_set_style_shadow_width(obj, 4, 0);
    lv_obj_set_style_shadow_color(obj, dark_color, 0);
    lv_obj_set_style_shadow_ofs_x(obj, 2, 0);
    lv_obj_set_style_shadow_ofs_y(obj, 2, 0);
    lv_obj_set_style_shadow_opa(obj, LV_OPA_60, 0);

    lv_obj_set_style_bg_grad_dir(obj, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_grad_color(obj, light_color, 0);
    lv_obj_set_style_bg_main_stop(obj, 0, 0);
    lv_obj_set_style_bg_grad_stop(obj, 255, 0);
  }
}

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

static void ensure_rand_seeded(void) {
  static bool seeded = false;
  if (!seeded) {
    srand(system_get_rand_seed());
    seeded = true;
  }
}

static int rand_int(int max_exclusive) {
  ensure_rand_seeded();
  if (max_exclusive <= 1) {
    return 0;
  }
  return rand() % max_exclusive;
}

static void create_piece(tetris_piece_t *piece, tetris_shape_t shape) {
  if (!piece) {
    return;
  }
  piece->shape = shape;
  piece->rotation = 0;
  piece->color = (uint8_t)shape;
  for (int i = 0; i < 4; i++) {
    piece->blocks[i].x = SHAPES[shape][0][i][0];
    piece->blocks[i].y = SHAPES[shape][0][i][1];
  }
}

static bool is_valid_position(tetris_view_t *view, const tetris_piece_t *piece,
                              int8_t new_x, int8_t new_y) {
  if (!view || !piece) {
    return false;
  }
  for (int i = 0; i < 4; i++) {
    int8_t x = new_x + piece->blocks[i].x;
    int8_t y = new_y + piece->blocks[i].y;

    if (x < 0 || x >= TETRIS_BOARD_WIDTH || y >= TETRIS_BOARD_HEIGHT) {
      return false;
    }

    if (y >= 0 && view->board[y][x] != 0) {
      return false;
    }
  }
  return true;
}

static void lock_piece(tetris_view_t *view) {
  if (!view) {
    return;
  }
  for (int i = 0; i < 4; i++) {
    int8_t x = view->current_piece.blocks[i].x;
    int8_t y = view->current_piece.blocks[i].y;

    if (y >= 0 && y < TETRIS_BOARD_HEIGHT && x >= 0 && x < TETRIS_BOARD_WIDTH) {
      view->board[y][x] = view->current_piece.color + 1;
    }
  }
}

static void clear_lines(tetris_view_t *view) {
  if (!view) {
    return;
  }
  int lines_cleared = 0;
  int lines_to_clear[TETRIS_BOARD_HEIGHT] = {0};

  for (int y = TETRIS_BOARD_HEIGHT - 1; y >= 0; y--) {
    bool line_full = true;
    for (int x = 0; x < TETRIS_BOARD_WIDTH; x++) {
      if (view->board[y][x] == 0) {
        line_full = false;
        break;
      }
    }

    if (line_full) {
      lines_to_clear[y] = 1;
      lines_cleared++;
    }
  }

  if (lines_cleared > 0) {
    view->clear_animation_active = true;
    view->clear_animation_frame = 0;
    view->clear_animation_total_frames = 10;

    for (int y = 0; y < TETRIS_BOARD_HEIGHT; y++) {
      view->clearing_lines[y] = lines_to_clear[y];
    }

    int dest_y = TETRIS_BOARD_HEIGHT - 1;
    for (int y = TETRIS_BOARD_HEIGHT - 1; y >= 0; y--) {
      if (!lines_to_clear[y]) {
        if (dest_y != y) {
          for (int x = 0; x < TETRIS_BOARD_WIDTH; x++) {
            view->board[dest_y][x] = view->board[y][x];
          }
        }
        dest_y--;
      }
    }

    while (dest_y >= 0) {
      for (int x = 0; x < TETRIS_BOARD_WIDTH; x++) {
        view->board[dest_y][x] = 0;
      }
      dest_y--;
    }

    view->lines_cleared += lines_cleared;

    const int score_table[] = {0, 100, 300, 500, 800};
    int score_added = score_table[lines_cleared] * (view->level + 1);
    view->score += score_added;
    show_score_popup(view, score_added);
    update_score_display(view);

    int new_level = view->lines_cleared / 10;
    if (new_level > view->level) {
      view->level = new_level;
      view->drop_interval = 1000.0f - (view->level * 50.0f);
      if (view->drop_interval < 100.0f) {
        view->drop_interval = 100.0f;
      }
      update_score_display(view);
    }
  }
}

static void spawn_piece(tetris_view_t *view) {
  if (!view) {
    return;
  }
  view->current_piece = view->next_piece;

  int8_t start_x = TETRIS_BOARD_WIDTH / 2 - 1;
  int8_t start_y = 0;

  view->current_piece.rotation = 0;
  for (int i = 0; i < 4; i++) {
    view->current_piece.blocks[i].x =
        start_x + SHAPES[view->current_piece.shape][0][i][0];
    view->current_piece.blocks[i].y =
        start_y + SHAPES[view->current_piece.shape][0][i][1];
  }

  tetris_shape_t new_shape = (tetris_shape_t)rand_int(TETRIS_SHAPE_COUNT);
  create_piece(&view->next_piece, new_shape);

  if (!is_valid_position(view, &view->current_piece, 0, 0)) {
    view->state = TETRIS_GAME_OVER;
    view->game_over = true;
    show_game_over_popup(view);
  }
}

static void update_board_display(tetris_view_t *view) {
  if (!view) {
    return;
  }
  lv_color_t bg_color = lv_color_hex(0x0B1221);

  int ghost_y_offset = 0;
  bool ghost_blocks[4] = {false};
  int8_t ghost_x[4] = {0};
  int8_t ghost_y[4] = {0};

  if (!view->game_over) {
    ghost_y_offset = get_ghost_piece_y(view);

    for (int i = 0; i < 4; i++) {
      ghost_x[i] = view->current_piece.blocks[i].x;
      ghost_y[i] = view->current_piece.blocks[i].y + ghost_y_offset;
      if (ghost_y[i] >= 0 && ghost_y[i] < TETRIS_BOARD_HEIGHT &&
          ghost_x[i] >= 0 && ghost_x[i] < TETRIS_BOARD_WIDTH) {
        ghost_blocks[i] = true;
      }
    }
  }

  for (int y = 0; y < TETRIS_BOARD_HEIGHT; y++) {
    for (int x = 0; x < TETRIS_BOARD_WIDTH; x++) {
      lv_obj_t *cell = view->ui.board_cells[y][x];
      if (!cell) {
        continue;
      }

      uint8_t cell_value = view->board[y][x];
      bool is_occupied = false;
      bool is_ghost = false;
      int color_idx = 0;

      if (!view->game_over) {
        for (int i = 0; i < 4; i++) {
          int8_t px = view->current_piece.blocks[i].x;
          int8_t py = view->current_piece.blocks[i].y;
          if (px == x && py == y) {
            is_occupied = true;
            color_idx = view->current_piece.color;
            break;
          }
        }

        if (!is_occupied) {
          for (int i = 0; i < 4; i++) {
            if (ghost_blocks[i]) {
              int8_t px = ghost_x[i];
              int8_t py = ghost_y[i];
              if (px == x && py == y) {
                is_ghost = true;
                color_idx = view->current_piece.color;
                break;
              }
            }
          }
        }
      }

      if (cell_value > 0 || is_occupied || is_ghost) {
        if (is_occupied) {
          apply_3d_block_style(cell, color_idx, false);
        } else if (is_ghost) {
          apply_3d_block_style(cell, color_idx, true);
        } else {
          if (view->clear_animation_active && view->clearing_lines[y] > 0) {
            float progress = (float)view->clear_animation_frame /
                             view->clear_animation_total_frames;
            int flash_val = (int)(255 * (1 - progress * 0.7));
            lv_obj_set_style_bg_color(
                cell, lv_color_make(flash_val, flash_val, flash_val), 0);
            lv_obj_set_style_bg_opa(cell, LV_OPA_COVER, 0);
            lv_obj_set_style_border_width(cell, 2, 0);
            lv_obj_set_style_border_color(cell, lv_color_hex(0xFFFFFF), 0);
            lv_obj_set_style_shadow_width(cell, 3, 0);
            lv_obj_set_style_shadow_color(cell, lv_color_hex(0xFFFFFF), 0);
            lv_obj_set_style_shadow_opa(cell, LV_OPA_80, 0);
          } else {
            apply_3d_block_style(cell, cell_value - 1, false);
          }
        }
      } else {
        lv_obj_set_style_bg_color(cell, bg_color, 0);
        lv_obj_set_style_bg_opa(cell, LV_OPA_COVER, 0);
        lv_obj_set_style_border_color(cell, lv_color_hex(0x1F2937), 0);
        lv_obj_set_style_border_width(cell, 1, 0);
        lv_obj_set_style_border_opa(cell, LV_OPA_50, 0);
        lv_obj_set_style_shadow_width(cell, 0, 0);
        lv_obj_set_style_bg_grad_dir(cell, LV_GRAD_DIR_NONE, 0);
      }
    }
  }
}

static void update_next_piece_display(tetris_view_t *view) {
  if (!view) {
    return;
  }

  int8_t min_x = 4, max_x = -1;
  int8_t min_y = 4, max_y = -1;

  for (int i = 0; i < 4; i++) {
    int8_t px = view->next_piece.blocks[i].x;
    int8_t py = view->next_piece.blocks[i].y;

    if (px < min_x)
      min_x = px;
    if (px > max_x)
      max_x = px;
    if (py < min_y)
      min_y = py;
    if (py > max_y)
      max_y = py;
  }

  int8_t width = max_x - min_x + 1;
  int8_t height = max_y - min_y + 1;

  int center_offset_x = (64 - width * 10) / 2;
  int center_offset_y = (48 - height * 10) / 2;

  for (int i = 0; i < 4; i++) {
    lv_obj_t *block = view->ui.next_piece_blocks[i];
    if (!block) {
      continue;
    }

    int8_t px = view->next_piece.blocks[i].x - min_x;
    int8_t py = view->next_piece.blocks[i].y - min_y;

    lv_obj_set_pos(block, center_offset_x + px * 10, center_offset_y + py * 10);

    lv_color_t piece_color = piece_color_from_index(view->next_piece.color);
    lv_color_t light_color = get_piece_light_color(view->next_piece.color);
    lv_color_t dark_color = get_piece_dark_color(view->next_piece.color);

    lv_obj_set_style_bg_color(block, piece_color, 0);
    lv_obj_set_style_bg_opa(block, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(block, 1, 0);
    lv_obj_set_style_border_color(block, light_color, 0);
    lv_obj_set_style_shadow_width(block, 2, 0);
    lv_obj_set_style_shadow_color(block, dark_color, 0);
    lv_obj_set_style_shadow_ofs_x(block, 1, 0);
    lv_obj_set_style_shadow_ofs_y(block, 1, 0);
    lv_obj_set_style_shadow_opa(block, LV_OPA_50, 0);
    lv_obj_set_style_bg_grad_dir(block, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_grad_color(block, light_color, 0);
  }
}

static void update_score_display(tetris_view_t *view) {
  if (!view || !view->ui.score_label || !view->ui.level_label) {
    return;
  }
  char buf[64];
  snprintf(buf, sizeof(buf), "当前分数:%d", view->score);
  lv_label_set_text(view->ui.score_label, buf);

  snprintf(buf, sizeof(buf), "等级:%d", view->level);
  lv_label_set_text(view->ui.level_label, buf);

  if (view->ui.high_score_label) {
    snprintf(buf, sizeof(buf), "最高分数:%d", view->high_score);
    lv_label_set_text(view->ui.high_score_label, buf);
  }
}

static void update_pause_menu_focus(tetris_view_t *view) {
  if (!view) {
    return;
  }
  lv_obj_t *btns[3] = {view->ui.pause_continue_btn, view->ui.pause_help_btn,
                       view->ui.pause_exit_btn};
  for (int i = 0; i < 3; i++) {
    if (!btns[i]) {
      continue;
    }
    bool focus = (i == view->pause_menu_index);
    lv_color_t base = focus ? lv_color_hex(0x3B82F6) : lv_color_hex(0x1E3A5F);
    lv_obj_set_style_bg_color(btns[i], base, 0);
    lv_obj_set_style_bg_grad_dir(btns[i], LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_grad_color(
        btns[i], focus ? lv_color_hex(0x60A5FA) : lv_color_hex(0x2E4A6D), 0);
    lv_obj_set_style_border_width(btns[i], 2, 0);
    lv_obj_set_style_border_color(
        btns[i], focus ? lv_color_hex(0x93C5FD) : lv_color_hex(0x3B5998), 0);
    lv_obj_set_style_border_opa(btns[i], focus ? LV_OPA_80 : LV_OPA_40, 0);
    lv_obj_set_style_radius(btns[i], 8, 0);
    lv_obj_set_style_shadow_width(btns[i], focus ? 6 : 3, 0);
    lv_obj_set_style_shadow_color(btns[i], lv_color_hex(0x000000), 0);
    lv_obj_set_style_shadow_opa(btns[i], focus ? LV_OPA_50 : LV_OPA_20, 0);
    lv_obj_set_style_text_color(btns[i], lv_color_hex(0xFFFFFF), 0);
  }
}

static void hide_score_popup(tetris_view_t *view) {
  if (!view) {
    return;
  }

  view->score_popup_animating = false;

  if (view->ui.score_popup) {
    lv_anim_del(view->ui.score_popup, NULL);
    lv_obj_del(view->ui.score_popup);
    view->ui.score_popup = NULL;
  }
}

static void show_score_popup(tetris_view_t *view, int score_added) {
  if (!view || view->score_popup_animating) {
    return;
  }
  hide_score_popup(view);

  view->ui.score_popup = lv_label_create(view->ui.game_area);
  char buf[64];
  snprintf(buf, sizeof(buf), "+%d", score_added);
  lv_label_set_text(view->ui.score_popup, buf);
  lv_obj_set_style_text_color(view->ui.score_popup, lv_color_hex(0x34D399), 0);
  lv_obj_set_style_text_font(view->ui.score_popup, system_get_text_font(), 0);
  lv_obj_set_style_text_opa(view->ui.score_popup, LV_OPA_100, 0);

  lv_coord_t board_w = LV_HOR_RES / 2 + 30;
  lv_obj_align(view->ui.score_popup, LV_ALIGN_CENTER, 0, -20);

  view->score_popup_animating = true;

  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, view->ui.score_popup);
  lv_anim_set_user_data(&a, view);
  lv_anim_set_values(&a, 0, -30);
  lv_anim_set_time(&a, 1000);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
  lv_anim_set_exec_cb(&a, (lv_anim_exec_xcb_t)lv_obj_set_y);
  lv_anim_set_ready_cb(&a, score_popup_anim_ready_cb);
  lv_anim_start(&a);
}

static void record_popup_anim_ready_cb(lv_anim_t *a) {
  tetris_view_t *view = (tetris_view_t *)lv_anim_get_user_data(a);
  if (view) {
    hide_record_popup(view);
  }
}

static void score_popup_anim_ready_cb(lv_anim_t *a) {
  tetris_view_t *view = (tetris_view_t *)lv_anim_get_user_data(a);
  if (view) {
    hide_score_popup(view);
  }
}

static void hide_record_popup(tetris_view_t *view) {
  if (!view) {
    return;
  }

  view->record_popup_animating = false;

  if (view->ui.record_popup) {
    lv_anim_del(view->ui.record_popup, NULL);
    lv_obj_del(view->ui.record_popup);
    view->ui.record_popup = NULL;
  }
}

static void fade_out_anim_exec_cb(void *obj, int32_t value) {
  lv_obj_set_style_opa((lv_obj_t *)obj, (lv_opa_t)value, 0);
}

static void show_record_popup(tetris_view_t *view) {
  if (!view) {
    return;
  }

  if (view->record_shown || view->record_popup_animating) {
    return;
  }

  if (view->high_score == 0) {
    return;
  }

  view->record_shown = true;
  hide_record_popup(view);

  view->ui.record_popup = lv_obj_create(view->ui.cont);
  lv_obj_set_size(view->ui.record_popup, 200, 60);
  lv_obj_center(view->ui.record_popup);
  lv_obj_set_style_bg_color(view->ui.record_popup, lv_color_hex(0xFFD700), 0);
  lv_obj_set_style_bg_grad_color(view->ui.record_popup, lv_color_hex(0xFFA500),
                                 0);
  lv_obj_set_style_bg_grad_dir(view->ui.record_popup, LV_GRAD_DIR_VER, 0);
  lv_obj_set_style_bg_opa(view->ui.record_popup, LV_OPA_90, 0);
  lv_obj_set_style_border_width(view->ui.record_popup, 2, 0);
  lv_obj_set_style_border_color(view->ui.record_popup, lv_color_hex(0xFFB300),
                                0);
  lv_obj_set_style_border_opa(view->ui.record_popup, LV_OPA_80, 0);
  lv_obj_set_style_radius(view->ui.record_popup, 10, 0);
  lv_obj_set_style_shadow_width(view->ui.record_popup, 10, 0);
  lv_obj_set_style_shadow_color(view->ui.record_popup, lv_color_hex(0xFF8C00),
                                0);
  lv_obj_set_style_shadow_opa(view->ui.record_popup, LV_OPA_50, 0);

  lv_obj_t *label = lv_label_create(view->ui.record_popup);
  lv_label_set_text(label, "破纪录!");
  lv_obj_center(label);
  lv_obj_set_style_text_color(label, lv_color_hex(0x000000), 0);
  lv_obj_set_style_text_font(label, system_get_text_font(), 0);
  lv_obj_set_style_text_opa(label, LV_OPA_100, 0);

  view->record_popup_animating = true;

  lv_anim_t fade_out;
  lv_anim_init(&fade_out);
  lv_anim_set_var(&fade_out, view->ui.record_popup);
  lv_anim_set_user_data(&fade_out, view);
  lv_anim_set_values(&fade_out, 255, 0);
  lv_anim_set_time(&fade_out, 300);
  lv_anim_set_delay(&fade_out, 300);
  lv_anim_set_path_cb(&fade_out, lv_anim_path_ease_out);
  lv_anim_set_exec_cb(&fade_out, fade_out_anim_exec_cb);
  lv_anim_set_deleted_cb(&fade_out, record_popup_anim_ready_cb);
  lv_anim_start(&fade_out);
}

static void hide_game_over_popup(tetris_view_t *view) {
  if (view && view->ui.record_popup) {
    lv_anim_del(view->ui.record_popup, NULL);
    lv_obj_del(view->ui.record_popup);
    view->ui.record_popup = NULL;
    view->record_popup_animating = false;
  }
}

static void show_game_over_popup(tetris_view_t *view) {
  if (!view) {
    return;
  }

  hide_game_over_popup(view);
  hide_record_popup(view);

  view->ui.record_popup = lv_obj_create(view->ui.cont);
  lv_obj_set_size(view->ui.record_popup, 190, 140);
  lv_obj_center(view->ui.record_popup);
  lv_obj_set_style_bg_color(view->ui.record_popup, lv_color_hex(0x1F2937), 0);
  lv_obj_set_style_bg_grad_color(view->ui.record_popup, lv_color_hex(0x111827),
                                 0);
  lv_obj_set_style_bg_grad_dir(view->ui.record_popup, LV_GRAD_DIR_VER, 0);
  lv_obj_set_style_bg_opa(view->ui.record_popup, LV_OPA_90, 0);
  lv_obj_set_style_border_width(view->ui.record_popup, 3, 0);
  lv_obj_set_style_border_color(view->ui.record_popup, lv_color_hex(0xEF4444),
                                0);
  lv_obj_set_style_border_opa(view->ui.record_popup, LV_OPA_100, 0);
  lv_obj_set_style_radius(view->ui.record_popup, 15, 0);
  lv_obj_set_style_shadow_width(view->ui.record_popup, 15, 0);
  lv_obj_set_style_shadow_color(view->ui.record_popup, lv_color_hex(0x000000),
                                0);
  lv_obj_set_style_shadow_opa(view->ui.record_popup, LV_OPA_60, 0);
  lv_obj_set_style_pad_all(view->ui.record_popup, 16, 0);
  lv_obj_set_style_pad_row(view->ui.record_popup, 12, 0);
  lv_obj_set_flex_flow(view->ui.record_popup, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(view->ui.record_popup, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_clear_flag(view->ui.record_popup, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t *title_label = lv_label_create(view->ui.record_popup);
  lv_label_set_text(title_label, "游戏结束");
  lv_obj_set_style_text_align(title_label, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_color(title_label, lv_color_hex(0xFCA5A5), 0);
  lv_obj_set_style_text_font(title_label, system_get_text_font(), 0);
  lv_obj_set_style_text_opa(title_label, LV_OPA_100, 0);

  char score_buf[128];
  snprintf(score_buf, sizeof(score_buf), "得分: %d\n最高分: %d", view->score,
           view->high_score);
  lv_obj_t *score_label = lv_label_create(view->ui.record_popup);
  lv_label_set_text(score_label, score_buf);
  lv_obj_set_style_text_align(score_label, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_color(score_label, lv_color_hex(0xE5E7EB), 0);
  lv_obj_set_style_text_font(score_label, system_get_text_font(), 0);
  lv_obj_set_style_text_opa(score_label, LV_OPA_100, 0);

  lv_obj_t *hint_label = lv_label_create(view->ui.record_popup);
  lv_label_set_text_fmt(hint_label, "按%s重新开始", get_main_key_name());
  lv_obj_set_style_text_align(hint_label, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_color(hint_label, lv_color_hex(0x9CA3AF), 0);
  lv_obj_set_style_text_font(hint_label, system_get_text_font(), 0);
  lv_obj_set_style_text_opa(hint_label, LV_OPA_100, 0);
}

tetris_view_t *tetris_view_create(lv_obj_t *root) {
  style_utils_set_root_style(root);
  tetris_view_t *view = (tetris_view_t *)calloc(1, sizeof(tetris_view_t));

  lv_obj_t *cont = lv_obj_create(root);
  style_utils_set_main_cont_style(cont);
  lv_obj_set_style_bg_color(cont, lv_color_hex(0x02040A), 0);
  // lv_obj_set_style_bg_grad_color(cont, lv_color_hex(0x0F1B2D), 0);
  // lv_obj_set_style_bg_grad_dir(cont, LV_GRAD_DIR_VER, 0);
  lv_obj_clear_flag(cont, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_pad_all(cont, 0, 0);
  view->ui.cont = cont;

  lv_obj_t *game_area = lv_obj_create(cont);
  lv_obj_set_size(game_area, LV_HOR_RES, LV_VER_RES);
  lv_obj_set_style_bg_opa(game_area, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(game_area, 0, 0);
  lv_obj_set_style_radius(game_area, 0, 0);
  lv_obj_set_style_pad_all(game_area, 0, 0);
  lv_obj_set_style_pad_column(game_area, 0, 0);
  lv_obj_clear_flag(game_area, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_flex_flow(game_area, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(game_area, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START,
                        LV_FLEX_ALIGN_START);
  view->ui.game_area = game_area;

  lv_coord_t board_w = LV_HOR_RES / 2 + 30;
  lv_obj_t *board_panel = lv_obj_create(game_area);
  lv_obj_set_size(board_panel, board_w, LV_VER_RES);
  lv_obj_set_style_bg_color(board_panel, lv_color_hex(0x0A0F1E), 0);
  // lv_obj_set_style_bg_grad_color(board_panel, lv_color_hex(0x0D1525), 0);
  // lv_obj_set_style_bg_grad_dir(board_panel, LV_GRAD_DIR_VER, 0);
  lv_obj_set_style_bg_opa(board_panel, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(board_panel, 0, 0);
  lv_obj_set_style_border_width(board_panel, 0, 0);
  lv_obj_set_style_pad_all(board_panel, 0, 0);
  lv_obj_set_style_pad_row(board_panel, 1, 0);
  lv_obj_set_flex_flow(board_panel, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(board_panel, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_shadow_width(board_panel, 0, 0);
  view->ui.board_panel = board_panel;

  lv_coord_t cell_size = (board_w - 10) / TETRIS_BOARD_WIDTH;
  if (cell_size > 12) {
    cell_size = 12;
  }

  for (int y = 0; y < TETRIS_BOARD_HEIGHT; y++) {
    lv_obj_t *row = lv_obj_create(board_panel);
    lv_obj_set_size(row, LV_SIZE_CONTENT, cell_size);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_style_pad_column(row, 1, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);

    for (int x = 0; x < TETRIS_BOARD_WIDTH; x++) {
      lv_obj_t *cell = lv_obj_create(row);
      lv_obj_set_size(cell, cell_size, cell_size);
      lv_obj_set_style_radius(cell, 3, 0);
      lv_obj_set_style_bg_color(cell, lv_color_hex(0x0A0F1E), 0);
      lv_obj_set_style_bg_opa(cell, LV_OPA_COVER, 0);
      lv_obj_set_style_border_color(cell, lv_color_hex(0x1A2538), 0);
      lv_obj_set_style_border_width(cell, 1, 0);
      lv_obj_set_style_border_opa(cell, LV_OPA_40, 0);
      lv_obj_set_style_pad_all(cell, 0, 0);
      lv_obj_clear_flag(cell, LV_OBJ_FLAG_SCROLLABLE);
      view->ui.board_cells[y][x] = cell;
    }
  }

  lv_coord_t side_panel_w = LV_HOR_RES - board_w;
  lv_obj_t *side_panel = lv_obj_create(game_area);
  lv_obj_set_size(side_panel, side_panel_w, LV_VER_RES);
  lv_obj_set_style_bg_color(side_panel, lv_color_hex(0x070D1A), 0);
  // lv_obj_set_style_bg_grad_color(side_panel, lv_color_hex(0x0C1628), 0);
  // lv_obj_set_style_bg_grad_dir(side_panel, LV_GRAD_DIR_VER, 0);
  lv_obj_set_style_bg_opa(side_panel, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(side_panel, 0, 0);
  lv_obj_set_style_border_width(side_panel, 0, 0);
  lv_obj_set_style_pad_all(side_panel, 0, 0);
  lv_obj_set_style_pad_top(side_panel, 8, 0);
  lv_obj_set_style_pad_bottom(side_panel, 8, 0);
  lv_obj_set_style_pad_row(side_panel, 4, 0);
  lv_obj_set_flex_flow(side_panel, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(side_panel, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_START);
  lv_obj_clear_flag(side_panel, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t *next_title = lv_label_create(side_panel);
  lv_label_set_text(next_title, "下一个");
  lv_obj_set_style_text_color(next_title, lv_color_hex(0xE0E7FF), 0);
  lv_obj_set_style_text_font(next_title, system_get_text_font(), 0);
  lv_obj_set_width(next_title, side_panel_w - 10);
  lv_obj_set_style_text_align(next_title, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_opa(next_title, LV_OPA_100, 0);

  lv_obj_t *next_piece_panel = lv_obj_create(side_panel);
  lv_obj_set_size(next_piece_panel, 64, 48);
  lv_obj_set_style_bg_color(next_piece_panel, lv_color_hex(0x030814), 0);
  // lv_obj_set_style_bg_grad_color(next_piece_panel, lv_color_hex(0x081025),
  // 0); lv_obj_set_style_bg_grad_dir(next_piece_panel, LV_GRAD_DIR_VER, 0);
  lv_obj_set_style_bg_opa(next_piece_panel, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(next_piece_panel, 8, 0);
  lv_obj_set_style_border_width(next_piece_panel, 2, 0);
  lv_obj_set_style_border_color(next_piece_panel, lv_color_hex(0x1E3A5F), 0);
  lv_obj_set_style_border_opa(next_piece_panel, LV_OPA_60, 0);
  lv_obj_set_style_shadow_width(next_piece_panel, 4, 0);
  lv_obj_set_style_shadow_color(next_piece_panel, lv_color_hex(0x000000), 0);
  lv_obj_set_style_shadow_ofs_x(next_piece_panel, 0, 0);
  lv_obj_set_style_shadow_ofs_y(next_piece_panel, 2, 0);
  lv_obj_set_style_shadow_opa(next_piece_panel, LV_OPA_30, 0);
  lv_obj_set_style_pad_all(next_piece_panel, 0, 0);
  lv_obj_clear_flag(next_piece_panel, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.next_piece_panel = next_piece_panel;

  for (int i = 0; i < 4; i++) {
    lv_obj_t *block = lv_obj_create(next_piece_panel);
    lv_obj_set_size(block, 10, 10);
    lv_obj_set_style_radius(block, 2, 0);
    lv_obj_set_style_bg_color(block, lv_color_hex(0x0A0F1E), 0);
    lv_obj_set_style_bg_opa(block, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(block, 0, 0);
    lv_obj_set_style_pad_all(block, 0, 0);
    lv_obj_clear_flag(block, LV_OBJ_FLAG_SCROLLABLE);
    view->ui.next_piece_blocks[i] = block;
  }

  lv_obj_t *score_label = lv_label_create(side_panel);
  lv_label_set_text(score_label, "当前分数:0");
  lv_obj_set_style_text_color(score_label, lv_color_hex(0xE8F4F8), 0);
  lv_obj_set_style_text_font(score_label, system_get_text_font(), 0);
  lv_obj_set_width(score_label, side_panel_w - 10);
  lv_obj_set_style_text_align(score_label, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_opa(score_label, LV_OPA_100, 0);
  view->ui.score_label = score_label;

  lv_obj_t *high_score_label = lv_label_create(side_panel);
  char high_score_buf[64];
  snprintf(high_score_buf, sizeof(high_score_buf), "最高分数:%d",
           view->high_score);
  lv_label_set_text(high_score_label, high_score_buf);
  lv_obj_set_style_text_color(high_score_label, lv_color_hex(0xE8F4F8), 0);
  lv_obj_set_style_text_font(high_score_label, system_get_text_font(), 0);
  lv_obj_set_width(high_score_label, side_panel_w - 10);
  lv_obj_set_style_text_align(high_score_label, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_opa(high_score_label, LV_OPA_100, 0);
  view->ui.high_score_label = high_score_label;

  lv_obj_t *level_label = lv_label_create(side_panel);
  lv_label_set_text(level_label, "等级:0");
  lv_obj_set_style_text_color(level_label, lv_color_hex(0xE8F4F8), 0);
  lv_obj_set_style_text_font(level_label, system_get_text_font(), 0);
  lv_obj_set_width(level_label, side_panel_w - 10);
  lv_obj_set_style_text_align(level_label, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_opa(level_label, LV_OPA_100, 0);
  view->ui.level_label = level_label;

  view->ui.score_popup = NULL;
  view->ui.record_popup = NULL;
  view->record_popup_animating = false;
  view->score_popup_animating = false;
  view->take_key_long_pressed = false;

  lv_obj_t *pause_layer = lv_obj_create(cont);
  lv_obj_set_size(pause_layer, LV_HOR_RES, LV_VER_RES);
  lv_obj_set_style_bg_color(pause_layer, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(pause_layer, LV_OPA_60, 0);
  lv_obj_set_style_pad_all(pause_layer, 0, 0);
  lv_obj_set_style_border_width(pause_layer, 0, 0);
  lv_obj_center(pause_layer);
  view->ui.pause_layer = pause_layer;

  lv_obj_t *pause_panel = lv_obj_create(pause_layer);
  lv_obj_set_size(pause_panel, 180, 180);
  lv_obj_center(pause_panel);
  lv_obj_set_style_bg_color(pause_panel, lv_color_hex(0x0F1B2D), 0);
  // lv_obj_set_style_bg_grad_color(pause_panel, lv_color_hex(0x162035), 0);
  // lv_obj_set_style_bg_grad_dir(pause_panel, LV_GRAD_DIR_VER, 0);
  lv_obj_set_style_bg_opa(pause_panel, LV_OPA_90, 0);
  lv_obj_set_style_radius(pause_panel, 12, 0);
  lv_obj_set_style_border_width(pause_panel, 2, 0);
  lv_obj_set_style_border_color(pause_panel, lv_color_hex(0x2E4A6D), 0);
  lv_obj_set_style_border_opa(pause_panel, LV_OPA_80, 0);
  lv_obj_set_style_shadow_width(pause_panel, 8, 0);
  lv_obj_set_style_shadow_color(pause_panel, lv_color_hex(0x000000), 0);
  lv_obj_set_style_shadow_ofs_x(pause_panel, 0, 0);
  lv_obj_set_style_shadow_ofs_y(pause_panel, 4, 0);
  lv_obj_set_style_shadow_opa(pause_panel, LV_OPA_40, 0);
  lv_obj_set_style_pad_all(pause_panel, 12, 0);
  lv_obj_set_style_pad_column(pause_panel, 8, 0);
  lv_obj_set_flex_flow(pause_panel, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(pause_panel, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER);
  lv_obj_clear_flag(pause_panel, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.pause_panel = pause_panel;

  lv_obj_t *pause_title = lv_label_create(pause_panel);
  lv_label_set_text(pause_title, "暂停");
  lv_obj_set_style_text_color(pause_title, lv_color_hex(0xE8F4F8), 0);
  lv_obj_set_style_text_font(pause_title, system_get_text_font(), 0);
  lv_obj_set_style_text_opa(pause_title, LV_OPA_100, 0);

  lv_obj_t *continue_btn = lv_btn_create(pause_panel);
  lv_obj_set_size(continue_btn, 150, 30);
  lv_obj_t *continue_label = lv_label_create(continue_btn);
  lv_label_set_text(continue_label, "继续");
  lv_obj_center(continue_label);
  view->ui.pause_continue_btn = continue_btn;

  lv_obj_t *help_btn = lv_btn_create(pause_panel);
  lv_obj_set_size(help_btn, 150, 30);
  lv_obj_t *help_label = lv_label_create(help_btn);
  lv_label_set_text(help_label, "帮助");
  lv_obj_center(help_label);
  view->ui.pause_help_btn = help_btn;

  lv_obj_t *exit_btn = lv_btn_create(pause_panel);
  lv_obj_set_size(exit_btn, 150, 30);
  lv_obj_t *exit_label = lv_label_create(exit_btn);
  lv_label_set_text(exit_label, "退出");
  lv_obj_center(exit_label);
  view->ui.pause_exit_btn = exit_btn;

  lv_obj_t *help_layer = lv_obj_create(cont);
  lv_obj_set_size(help_layer, LV_HOR_RES, LV_VER_RES);
  lv_obj_set_style_bg_color(help_layer, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(help_layer, LV_OPA_60, 0);
  lv_obj_set_style_pad_all(help_layer, 0, 0);
  lv_obj_set_style_border_width(help_layer, 0, 0);
  lv_obj_center(help_layer);
  view->ui.help_layer = help_layer;

  lv_obj_t *help_panel = lv_obj_create(help_layer);
  lv_obj_set_size(help_panel, 220, 190);
  lv_obj_center(help_panel);
  lv_obj_set_style_bg_color(help_panel, lv_color_hex(0x0F1B2D), 0);
  // lv_obj_set_style_bg_grad_color(help_panel, lv_color_hex(0x162035), 0);
  // lv_obj_set_style_bg_grad_dir(help_panel, LV_GRAD_DIR_VER, 0);
  lv_obj_set_style_bg_opa(help_panel, LV_OPA_90, 0);
  lv_obj_set_style_radius(help_panel, 12, 0);
  lv_obj_set_style_border_width(help_panel, 2, 0);
  lv_obj_set_style_border_color(help_panel, lv_color_hex(0x2E4A6D), 0);
  lv_obj_set_style_border_opa(help_panel, LV_OPA_80, 0);
  lv_obj_set_style_shadow_width(help_panel, 8, 0);
  lv_obj_set_style_shadow_color(help_panel, lv_color_hex(0x000000), 0);
  lv_obj_set_style_shadow_ofs_x(help_panel, 0, 0);
  lv_obj_set_style_shadow_ofs_y(help_panel, 4, 0);
  lv_obj_set_style_shadow_opa(help_panel, LV_OPA_40, 0);
  lv_obj_set_style_pad_all(help_panel, 12, 0);
  lv_obj_set_flex_flow(help_panel, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(help_panel, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START,
                        LV_FLEX_ALIGN_CENTER);
  lv_obj_set_scroll_dir(help_panel, LV_DIR_VER);
  view->ui.help_panel = help_panel;

  lv_obj_t *help_title = lv_label_create(help_panel);
  lv_label_set_text(help_title, "游戏帮助");
  lv_obj_set_style_text_color(help_title, lv_color_hex(0xE8F4F8), 0);
  lv_obj_set_style_text_font(help_title, system_get_text_font(), 0);
  lv_obj_set_style_text_opa(help_title, LV_OPA_100, 0);

  lv_obj_t *help_text = lv_label_create(help_panel);
  char help_buf[512];
  const char *main_key = get_main_key_name();
  system_device_type_t device_type = system_get_device_type();
  char control_hint_buf[256];

  if (device_type == SYSTEM_DEVICE_TYPE_GEN_5) {
    snprintf(control_hint_buf, sizeof(control_hint_buf),
             "• 短按上/下键:左/右移动\n"
             "• 短按%s:旋转方块\n"
             "• 长按%s:快速落下\n",
             main_key, main_key);
  } else {
    snprintf(control_hint_buf, sizeof(control_hint_buf),
             "• 短按左/右键:左/右移动\n"
             "• 短按上键:旋转方块\n"
             "• 短按下键:加速下落\n"
             "• 短按%s:旋转方块\n"
             "• 长按%s:快速落下\n",
             main_key, main_key);
  }

  snprintf(
      help_buf, sizeof(help_buf),
      "【游戏介绍】\n"
      "俄罗斯方块是一款经典的益智游戏。移动和旋转方块，填满一行即可消除。\n\n"
      "【操作说明】\n"
      "%s"
      "• 短按开关键:打开菜单\n\n"
      "【游戏规则】\n"
      "• 消除行数越多分数越高\n"
      "• 每消除10行升一级\n"
      "• 等级越高方块下落越快\n"
      "• 方块堆满到顶部游戏结束",
      control_hint_buf);
  lv_label_set_text(help_text, help_buf);
  lv_obj_set_style_text_color(help_text, lv_color_hex(0xB8C5D6), 0);
  lv_obj_set_style_text_font(help_text, system_get_text_font(), 0);
  lv_obj_set_style_text_opa(help_text, LV_OPA_100, 0);
  lv_label_set_long_mode(help_text, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(help_text, 190);
  lv_obj_set_height(help_text, LV_SIZE_CONTENT);

  view->game_timer =
      lv_timer_create(tetris_timer_cb, TETRIS_TIMER_PERIOD, view);

  view->help_scroll_timer =
      lv_timer_create(help_scroll_timer_cb, TETRIS_TIMER_PERIOD, view);
  lv_timer_pause(view->help_scroll_timer);
  view->help_scrolling = false;
  view->help_scroll_dir = 0;

  view->high_score = system_get_preference_int(TETRIS_HIGH_SCORE_KEY, 0);

  tetris_view_start_game(view);
  hide_object(pause_layer, true);
  hide_object(help_layer, true);
  view->help_visible = false;
  view->first_open = true;
  view->pause_menu_was_visible = false;
  update_pause_menu_focus(view);

  return view;
}

void tetris_view_delete(tetris_view_t *self) {
  if (!self) {
    return;
  }
  if (self->game_timer) {
    lv_timer_delete(self->game_timer);
  }
  if (self->help_scroll_timer) {
    lv_timer_delete(self->help_scroll_timer);
  }
  free(self);
}

void tetris_view_start_game(tetris_view_t *self) {
  if (!self) {
    return;
  }
  memset(self->board, 0, sizeof(self->board));
  self->score = 0;
  self->level = 0;
  self->lines_cleared = 0;
  self->drop_interval = 1000.0f;
  self->time_since_last_drop = 0.0f;
  self->pause_menu_visible = false;
  self->pause_menu_index = 0;
  self->pause_menu_was_visible = false;
  self->help_visible = false;
  self->help_scrolling = false;
  self->game_over = false;
  self->state = TETRIS_GAME_PLAYING;
  memset(self->clearing_lines, 0, sizeof(self->clearing_lines));
  self->clear_animation_frame = 0;
  self->clear_animation_total_frames = 0;
  self->clear_animation_active = false;
  self->record_shown = false;
  self->record_popup_animating = false;
  self->score_popup_animating = false;
  self->take_key_long_pressed = false;

  tetris_shape_t next_shape = (tetris_shape_t)rand_int(TETRIS_SHAPE_COUNT);
  create_piece(&self->next_piece, next_shape);
  spawn_piece(self);

  update_board_display(self);
  update_next_piece_display(self);
  update_score_display(self);
  update_pause_menu_focus(self);

  hide_object(self->ui.pause_layer, true);
  hide_game_over_popup(self);

  if (!self->first_open) {
    hide_object(self->ui.help_layer, true);
  }
  self->first_open = false;
}

void tetris_view_move_piece(tetris_view_t *self, int dx) {
  if (!self || self->pause_menu_visible || self->state != TETRIS_GAME_PLAYING ||
      self->game_over || self->clear_animation_active) {
    return;
  }

  if (dx == 0) {
    return;
  }

  if (is_valid_position(self, &self->current_piece, dx, 0)) {
    for (int i = 0; i < 4; i++) {
      self->current_piece.blocks[i].x += dx;
    }
    update_board_display(self);
  }
}

void tetris_view_rotate_piece(tetris_view_t *self) {
  if (!self || self->pause_menu_visible || self->state != TETRIS_GAME_PLAYING ||
      self->game_over || self->clear_animation_active) {
    return;
  }

  tetris_piece_t temp_piece = self->current_piece;
  int8_t old_rotation = temp_piece.rotation;
  int8_t new_rotation = (old_rotation + 1) % 4;

  for (int i = 0; i < 4; i++) {
    int8_t old_x = SHAPES[temp_piece.shape][old_rotation][i][0];
    int8_t old_y = SHAPES[temp_piece.shape][old_rotation][i][1];
    int8_t new_x = SHAPES[temp_piece.shape][new_rotation][i][0];
    int8_t new_y = SHAPES[temp_piece.shape][new_rotation][i][1];

    temp_piece.blocks[i].x = temp_piece.blocks[i].x - old_x + new_x;
    temp_piece.blocks[i].y = temp_piece.blocks[i].y - old_y + new_y;
  }

  if (is_valid_position(self, &temp_piece, 0, 0)) {
    self->current_piece = temp_piece;
    self->current_piece.rotation = new_rotation;
    update_board_display(self);
  }
}

void tetris_view_soft_drop(tetris_view_t *self) {
  if (!self || self->pause_menu_visible || self->state != TETRIS_GAME_PLAYING ||
      self->game_over || self->clear_animation_active) {
    return;
  }

  if (is_valid_position(self, &self->current_piece, 0, 1)) {
    for (int i = 0; i < 4; i++) {
      self->current_piece.blocks[i].y++;
    }
    update_board_display(self);
  }
}

void tetris_view_hard_drop(tetris_view_t *self) {
  if (!self || self->pause_menu_visible || self->state != TETRIS_GAME_PLAYING ||
      self->game_over || self->clear_animation_active) {
    return;
  }

  int drop_distance = 0;
  while (is_valid_position(self, &self->current_piece, 0, drop_distance + 1)) {
    drop_distance++;
  }

  for (int i = 0; i < 4; i++) {
    self->current_piece.blocks[i].y += drop_distance;
  }
  update_board_display(self);

  lock_piece(self);
  clear_lines(self);
  spawn_piece(self);
  update_board_display(self);
  update_next_piece_display(self);
  if (self->score > self->high_score) {
    if (self->score != 0) {
      show_record_popup(self);
    }
    self->high_score = self->score;
    system_set_preference_int(TETRIS_HIGH_SCORE_KEY, self->high_score);
  }
  update_score_display(self);
}

void tetris_view_show_pause_menu(tetris_view_t *self) {
  if (!self) {
    return;
  }
  if (self->help_visible) {
    return;
  }
  self->pause_menu_visible = true;
  if (self->state != TETRIS_GAME_OVER) {
    self->state = TETRIS_GAME_PAUSED;
  }

  lv_obj_move_foreground(self->ui.pause_layer);
  hide_object(self->ui.pause_layer, false);
  update_pause_menu_focus(self);
}

void tetris_view_hide_pause_menu(tetris_view_t *self) {
  if (!self || !self->pause_menu_visible) {
    return;
  }
  self->pause_menu_visible = false;
  hide_object(self->ui.pause_layer, true);
  if (self->state == TETRIS_GAME_PAUSED && !self->help_visible) {
    self->state = TETRIS_GAME_PLAYING;
  }
}

void tetris_view_show_help(tetris_view_t *self) {
  if (!self) {
    return;
  }
  self->pause_menu_was_visible = self->pause_menu_visible;
  self->help_visible = true;

  lv_obj_move_foreground(self->ui.help_layer);
  hide_object(self->ui.help_layer, false);
}

void tetris_view_hide_help(tetris_view_t *self) {
  if (!self) {
    return;
  }
  self->help_visible = false;
  hide_object(self->ui.help_layer, true);
  if (self->pause_menu_was_visible) {
    self->pause_menu_visible = true;
    hide_object(self->ui.pause_layer, false);
    update_pause_menu_focus(self);
  }
}

void tetris_view_pause_menu_next(tetris_view_t *self, int dir) {
  if (!self || !self->pause_menu_visible) {
    return;
  }
  int count = 3;
  self->pause_menu_index = (self->pause_menu_index + dir + count) % count;
  update_pause_menu_focus(self);
}

bool tetris_view_pause_menu_confirm(tetris_view_t *self) {
  if (!self || !self->pause_menu_visible) {
    return false;
  }
  bool exit_game = false;
  switch (self->pause_menu_index) {
  case 0:
    tetris_view_hide_pause_menu(self);
    break;
  case 1:
    tetris_view_show_help(self);
    break;
  case 2:
    exit_game = true;
    break;
  default:
    break;
  }
  if (self->pause_menu_index == 1) {
    tetris_view_hide_pause_menu(self);
  }
  return exit_game;
}

static void help_scroll_timer_cb(lv_timer_t *timer) {
  tetris_view_t *view = (tetris_view_t *)lv_timer_get_user_data(timer);
  if (!view || !view->help_visible || !view->ui.help_panel) {
    return;
  }
  if (!view->help_scrolling) {
    return;
  }
  int32_t scroll_y = lv_obj_get_scroll_y(view->ui.help_panel);
  int scroll_dir = view->help_scroll_dir;
  if (scroll_y <= 0 && scroll_dir < 0) {
    view->help_scrolling = false;
    return;
  }
  if (lv_obj_get_scroll_bottom(view->ui.help_panel) <= 0 && scroll_dir > 0) {
    view->help_scrolling = false;
    return;
  }
  lv_obj_scroll_by(view->ui.help_panel, 0, -scroll_dir * 20, LV_ANIM_OFF);
}

static void tetris_timer_cb(lv_timer_t *timer) {
  tetris_view_t *view = (tetris_view_t *)lv_timer_get_user_data(timer);
  if (!view) {
    return;
  }

  if (view->state == TETRIS_GAME_PAUSED || view->pause_menu_visible) {
    return;
  }

  if (view->clear_animation_active) {
    view->clear_animation_frame++;
    if (view->clear_animation_frame >= view->clear_animation_total_frames) {
      view->clear_animation_active = false;
    }
    update_board_display(view);
    return;
  }

  if (view->state == TETRIS_GAME_PLAYING && !view->game_over) {
    view->time_since_last_drop += (float)TETRIS_TIMER_PERIOD;

    if (view->time_since_last_drop >= view->drop_interval) {
      view->time_since_last_drop = 0.0f;

      if (is_valid_position(view, &view->current_piece, 0, 1)) {
        for (int i = 0; i < 4; i++) {
          view->current_piece.blocks[i].y++;
        }
        update_board_display(view);
      } else {
        lock_piece(view);
        clear_lines(view);
        spawn_piece(view);
        update_board_display(view);
        update_next_piece_display(view);
        if (view->score > view->high_score) {
          if (view->score != 0) {
            show_record_popup(view);
          }
          system_set_preference_int(TETRIS_HIGH_SCORE_KEY, view->high_score);
          view->high_score = view->score;
        }
        update_score_display(view);
      }
    }
  }
}
