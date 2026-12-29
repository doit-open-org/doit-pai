#include "mastermind_view.h"
#include "../../system.h"
#include "../style_utils.h"
#include <src/core/lv_obj.h>
#include <src/core/lv_obj_style_gen.h>
#include <src/display/lv_display.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void mastermind_timer_cb(lv_timer_t *timer);
static void help_scroll_timer_cb(lv_timer_t *timer);

static void get_high_score_key(mastermind_mode_t mode, mastermind_level_t level,
                               char *buf, size_t buf_size) {
  const char *mode_str = (mode == MASTERMIND_MODE_BEGINNER) ? "bgn" : "adv";
  const char *level_str;
  switch (level) {
  case MASTERMIND_LEVEL_EASY:
    level_str = "esy";
    break;
  case MASTERMIND_LEVEL_NORMAL:
    level_str = "nrm";
    break;
  case MASTERMIND_LEVEL_HARD:
  default:
    level_str = "hrd";
    break;
  }
  snprintf(buf, buf_size, "%s_%s_%s", MASTERMIND_HIGH_SCORE_KEY_BASE, mode_str,
           level_str);
}

static int load_high_score(mastermind_mode_t mode, mastermind_level_t level) {
  char key[32];
  get_high_score_key(mode, level, key, sizeof(key));
  return system_get_preference_int(key, 0);
}

static void save_high_score(mastermind_mode_t mode, mastermind_level_t level,
                           int score) {
  char key[32];
  get_high_score_key(mode, level, key, sizeof(key));
  system_set_preference_int(key, score);
}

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
    return ""; // GEN_5没有左右键
  } else {
    return "• 短按左右键:移动位置\n";
  }
}

static void update_attempts_label(mastermind_view_t *view);
static void update_guess_rows(mastermind_view_t *view);
static void reveal_secret(mastermind_view_t *view, bool show_colors);
static void apply_mode_level(mastermind_view_t *view, mastermind_mode_t mode,
                             mastermind_level_t level);
static void reset_current_guess(mastermind_view_t *view);
static void generate_secret(mastermind_view_t *view);
static void update_pause_menu_focus(mastermind_view_t *view);
static void set_status_text(mastermind_view_t *view, const char *text,
                            bool hidden);
static void update_status_timer(mastermind_view_t *view, float elapsed);
static void apply_slot_hints(mastermind_view_t *view,
                             const mastermind_guess_t *guess, bool submitted,
                             int row);

static void evaluate_guess(const mastermind_code_t *secret,
                           const mastermind_guess_t *guess, int *exact_out,
                           int *color_only_out) {
  int exact = 0;
  int color_only = 0;
  int secret_left[MASTERMIND_COLOR_COUNT] = {0};
  int guess_left[MASTERMIND_COLOR_COUNT] = {0};

  // 先找出位置+颜色都正确的数量
  for (int i = 0; i < MASTERMIND_CODE_LENGTH; i++) {
    int s = (int)secret->colors[i];
    int g = (int)guess->colors[i];
    if (s == g) {
      exact++;
    } else {
      if (s >= 0 && s < MASTERMIND_COLOR_COUNT) {
        secret_left[s]++;
      }
      if (g >= 0 && g < MASTERMIND_COLOR_COUNT) {
        guess_left[g]++;
      }
    }
  }

  // 对剩余颜色做频次匹配，得到“颜色对但位置错”的数量
  for (int i = 0; i < MASTERMIND_COLOR_COUNT; i++) {
    int match = secret_left[i] < guess_left[i] ? secret_left[i] : guess_left[i];
    color_only += match;
  }

  if (color_only > (MASTERMIND_CODE_LENGTH - exact)) {
    color_only = MASTERMIND_CODE_LENGTH - exact;
  }
  if (exact_out) {
    *exact_out = exact;
  }
  if (color_only_out) {
    *color_only_out = color_only;
  }
}

static void apply_feedback_pegs(mastermind_guess_ui_t *ui, bool submitted,
                                int exact, int color_only) {
  lv_color_t neutral = lv_color_hex(0x1F2937);
  for (int k = 0; k < MASTERMIND_CODE_LENGTH; k++) {
    lv_obj_t *fb = ui->feedback_pegs[k];
    lv_color_t c = neutral;
    if (submitted) {
      if (k < exact) {
        c = lv_color_hex(0x16A34A); // 位置+颜色正确
      } else if (k < exact + color_only) {
        c = lv_color_hex(0xF8FAFC); // 颜色正确但位置错误
      }
    }
    lv_obj_set_style_bg_color(fb, c, 0);
    lv_obj_set_style_bg_opa(fb, submitted ? LV_OPA_COVER : LV_OPA_20, 0);
  }
}

static void apply_slot_hints(mastermind_view_t *view,
                             const mastermind_guess_t *guess, bool submitted,
                             int row) {
  for (int j = 0; j < MASTERMIND_CODE_LENGTH; j++) {
    lv_obj_t *slot = view->ui.guess_uis[row].peg_slots[j];
    lv_obj_t *bar = view->ui.guess_uis[row].slot_hint_bars[j];
    uint8_t hint = (submitted && guess) ? guess->slot_hints[j] : 0;
    lv_color_t color = lv_color_hex(0x6B7280); // 默认灰色
    switch (hint) {
    case 1:
      color = lv_color_hex(0x4ADE80); // 位置+颜色正确（亮绿色）
      break;
    case 2:
      color = lv_color_hex(0xFFFFFF); // 颜色正确但需换位置（白色）
      break;
    case 3:
    default:
      color = lv_color_hex(0x6B7280); // 不存在（灰色）
      break;
    }
    if (bar && view->mode == MASTERMIND_MODE_BEGINNER) {
      lv_obj_set_style_bg_color(bar, color, 0);
      lv_obj_set_style_bg_opa(bar, submitted ? LV_OPA_100 : LV_OPA_10, 0);
      lv_obj_clear_flag(bar, LV_OBJ_FLAG_HIDDEN);
    } else if (bar) {
      lv_obj_set_style_bg_opa(bar, LV_OPA_0, 0);
      lv_obj_add_flag(bar, LV_OBJ_FLAG_HIDDEN);
    }
  }
}

static float clampf(float value, float min, float max) {
  if (value < min) {
    return min;
  }
  if (value > max) {
    return max;
  }
  return value;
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

static const char *mode_label(mastermind_mode_t mode) {
  return (mode == MASTERMIND_MODE_BEGINNER) ? "初级闯关" : "高级闯关";
}

static const char *level_label(mastermind_level_t level) {
  switch (level) {
  case MASTERMIND_LEVEL_EASY:
    return "简单";
  case MASTERMIND_LEVEL_NORMAL:
    return "正常";
  case MASTERMIND_LEVEL_HARD:
  default:
    return "困难";
  }
}

static void cycle_mode_level(mastermind_view_t *view) {
  int combo = (int)view->mode * (int)MASTERMIND_LEVEL_COUNT + (int)view->level;
  combo = (combo + 1) % (2 * (int)MASTERMIND_LEVEL_COUNT);
  view->mode = (combo / MASTERMIND_LEVEL_COUNT) == 0 ? MASTERMIND_MODE_BEGINNER
                                                     : MASTERMIND_MODE_ADVANCED;
  view->level = (mastermind_level_t)(combo % MASTERMIND_LEVEL_COUNT);
}

static lv_color_t color_from_index(mastermind_view_t *view,
                                   mastermind_color_t color) {
  static lv_color_t palette[MASTERMIND_COLOR_COUNT];
  static bool palette_init = false;
  if (!palette_init) {
    palette[0] = lv_color_hex(0xE74C3C);
    palette[1] = lv_color_hex(0x3498DB);
    palette[2] = lv_color_hex(0x27AE60);
    palette[3] = lv_color_hex(0xF1C40F);
    palette[4] = lv_color_hex(0x8E44AD);
    palette[5] = lv_color_hex(0xE67E22);
    palette_init = true;
  }
  int idx = (int)color;
  if (idx < 0) {
    idx = 0;
  }
  int max_idx =
      (int)clampf(view->color_count - 1, 0, MASTERMIND_COLOR_COUNT - 1);
  if (idx > max_idx) {
    idx = max_idx;
  }
  return palette[idx];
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

static void set_status_text(mastermind_view_t *view, const char *text,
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

static void update_status_timer(mastermind_view_t *view, float elapsed) {
  if (!view || view->status_timer <= 0.0f) {
    return;
  }
  view->status_timer -= elapsed;
  if (view->status_timer <= 0.0f) {
    hide_object(view->ui.status_label, true);
  }
}

static void apply_mode_level(mastermind_view_t *view, mastermind_mode_t mode,
                             mastermind_level_t level) {
  if (!view) {
    return;
  }
  view->mode = mode;
  view->level = level;
  view->color_count = MASTERMIND_COLOR_COUNT; // 默认 6 色，可按需调整

  // 默认尝试/时间表：初级/高级共用，级别越高限制越严
  switch (level) {
  case MASTERMIND_LEVEL_EASY:
    view->attempt_limit = 8;
    view->time_limit_ms = 0.0f;
    break;
  case MASTERMIND_LEVEL_NORMAL:
    view->attempt_limit = 7;
    view->time_limit_ms = 0.0f;
    break;
  case MASTERMIND_LEVEL_HARD:
  default:
    view->attempt_limit = 6;
    view->time_limit_ms = 90000.0f; // 高级/挑战附带时间限制
    break;
  }

  if (view->attempt_limit < 4) {
    view->attempt_limit = 4;
  }
  if (view->attempt_limit > MASTERMIND_MAX_ATTEMPTS) {
    view->attempt_limit = MASTERMIND_MAX_ATTEMPTS;
  }
  view->time_left_ms = view->time_limit_ms;
}

static void generate_secret(mastermind_view_t *view) {
  if (!view) {
    return;
  }
  for (int i = 0; i < MASTERMIND_CODE_LENGTH; i++) {
    view->secret_code.colors[i] =
        (mastermind_color_t)rand_int(view->color_count);
  }
}

static void reset_current_guess(mastermind_view_t *view) {
  if (!view) {
    return;
  }
  for (int i = 0; i < MASTERMIND_CODE_LENGTH; i++) {
    view->current_guess.colors[i] = (mastermind_color_t)(i % view->color_count);
  }
  view->current_position = 0;
}

static void reveal_secret(mastermind_view_t *view, bool show_colors) {
  if (!view) {
    return;
  }
  for (int i = 0; i < MASTERMIND_CODE_LENGTH; i++) {
    lv_color_t c = show_colors
                       ? color_from_index(view, view->secret_code.colors[i])
                       : lv_color_hex(0x111827);
    lv_obj_set_style_bg_color(view->ui.secret_display[i], c, 0);
    lv_obj_set_style_bg_opa(view->ui.secret_display[i],
                            show_colors ? LV_OPA_COVER : LV_OPA_50, 0);
  }
}

static void update_attempts_label(mastermind_view_t *view) {
  if (!view || !view->ui.attempts_label) {
    return;
  }
  int display_try = view->attempts_used + 1;
  if (view->state == MASTERMIND_GAME_WIN ||
      view->state == MASTERMIND_GAME_LOSE) {
    display_try = view->attempts_used;
  }
  if (display_try < 1) {
    display_try = 1;
  }
  if (display_try > view->attempt_limit) {
    display_try = view->attempt_limit;
  }
  char buf[64];
  const char *diff = level_label(view->level);
  const char *mode = mode_label(view->mode);
  char best_buf[8];
  if (view->high_score_best_attempts > 0) {
    snprintf(best_buf, sizeof(best_buf), "%d", view->high_score_best_attempts);
  } else {
    strncpy(best_buf, "--", sizeof(best_buf));
    best_buf[sizeof(best_buf) - 1] = '\0';
  }
  int seconds_left = (int)(view->time_left_ms / 1000.0f);
  if (view->time_limit_ms > 0.0f) {
    snprintf(buf, sizeof(buf), "%s %s\n最优:%s %ds", mode, diff, best_buf,
             seconds_left);
  } else {
    snprintf(buf, sizeof(buf), "%s %s\n最优:%s", mode, diff, best_buf);
  }
  lv_label_set_text(view->ui.attempts_label, buf);
}

static void update_guess_rows(mastermind_view_t *view) {
  if (!view) {
    return;
  }
  lv_color_t neutral = lv_color_hex(0x1F2937);
  for (int i = 0; i < MASTERMIND_MAX_ATTEMPTS; i++) {
    bool available = i < view->attempt_limit;
    hide_object(view->ui.guess_history[i], !available);
    if (!available) {
      continue;
    }
    bool submitted = i < view->attempts_used;
    bool is_current = (i == view->current_attempt);
    const mastermind_guess_t *g = submitted ? &view->guesses[i] : NULL;
    lv_obj_t *row = view->ui.guess_history[i];
    lv_obj_set_style_bg_opa(
        row, submitted ? LV_OPA_40 : (is_current ? LV_OPA_30 : LV_OPA_20), 0);
    lv_obj_set_style_border_width(row, is_current ? 2 : 1, 0);
    lv_obj_set_style_border_color(
        row, is_current ? lv_color_hex(0x2F80ED) : lv_color_hex(0x1F2937), 0);
    for (int j = 0; j < MASTERMIND_CODE_LENGTH; j++) {
      lv_obj_t *slot = view->ui.guess_uis[i].peg_slots[j];
      lv_color_t c = neutral;
      lv_opa_t opa = LV_OPA_20;
      bool is_selected = is_current && (j == view->current_position);
      if (submitted) {
        c = color_from_index(view, g->colors[j]);
        opa = LV_OPA_COVER;
      } else if (is_current) {
        c = color_from_index(view, view->current_guess.colors[j]);
        opa = LV_OPA_COVER;
      }
      lv_obj_set_style_bg_color(slot, c, 0);
      lv_obj_set_style_bg_opa(slot, opa, 0);
      lv_obj_set_style_outline_width(slot, is_selected ? 2 : 0, 0);
      lv_obj_set_style_outline_color(slot, lv_color_hex(0xF9A825), 0);
      lv_obj_set_style_outline_opa(
          slot, is_selected ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
      // lv_obj_set_style_outline_pad(slot, is_selected ? 2 : 0, 0);
    }
    int exact = submitted ? g->exact_matches : 0;
    int color_match = submitted ? g->color_matches : 0;
    if (view->mode == MASTERMIND_MODE_ADVANCED) {
      apply_feedback_pegs(&view->ui.guess_uis[i], submitted, exact,
                          color_match);
      // 高级模式不展示下划线提示
      apply_slot_hints(view, NULL, false, i);
    } else {
      // 初级模式使用下划线提示；圆点保持隐藏/中性
      apply_feedback_pegs(&view->ui.guess_uis[i], false, 0, 0);
      apply_slot_hints(view, g, submitted, i);
    }
  }
  if (view->ui.history_panel && view->attempts_used > 0) {
    lv_obj_scroll_to_view(view->ui.guess_history[view->attempts_used - 1],
                          LV_ANIM_OFF);
  }
}

static void update_pause_menu_focus(mastermind_view_t *view) {
  if (!view) {
    return;
  }
  lv_obj_t *btns[4] = {view->ui.pause_continue_btn,
                       view->ui.pause_difficulty_btn, view->ui.pause_help_btn,
                       view->ui.pause_exit_btn};
  for (int i = 0; i < 4; i++) {
    if (!btns[i]) {
      continue;
    }
    bool focus = (i == view->pause_menu_index);
    lv_color_t base = focus ? lv_color_hex(0x2F80ED) : lv_color_hex(0x263042);
    lv_obj_set_style_bg_color(btns[i], base, 0);
    lv_obj_set_style_border_width(btns[i], 0, 0);
    lv_obj_set_style_radius(btns[i], 8, 0);
    lv_obj_set_style_text_color(btns[i], lv_color_hex(0xFFFFFF), 0);
  }
}

mastermind_view_t *mastermind_view_create(lv_obj_t *root) {
  style_utils_set_root_style(root);
  mastermind_view_t *view =
      (mastermind_view_t *)calloc(1, sizeof(mastermind_view_t));

  /* 根容器：深色背景 */
  lv_obj_t *cont = lv_obj_create(root);
  style_utils_set_main_cont_style(cont);
  lv_obj_set_style_bg_color(cont, lv_color_hex(0x050816), 0);
  lv_obj_set_style_bg_grad_color(cont, lv_color_hex(0x111827), 0);
  lv_obj_set_style_bg_grad_dir(cont, LV_GRAD_DIR_VER, 0);
  lv_obj_clear_flag(cont, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_pad_all(cont, 0, 0);
  view->ui.cont = cont;

  /* 整体区域：左侧为彩色按键矩阵，右侧为提示与文字区 */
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

  /* 左侧：主棋盘区域（和实物一样是紧凑的网格布局） */
  lv_coord_t side_panel_w = LV_HOR_RES / 2 + 5;
  lv_obj_t *history_panel = lv_obj_create(game_area);
  lv_coord_t board_w = LV_HOR_RES - side_panel_w;
  // if (board_w < 120) {
  //   board_w = LV_HOR_RES; /* 小屏幕兜底 */
  // }
  /* 高度填满整个屏幕 */
  lv_obj_set_size(history_panel, board_w, LV_VER_RES);
  lv_obj_set_style_bg_color(history_panel, lv_color_hex(0x0B1221), 0);
  lv_obj_set_style_bg_opa(history_panel, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(history_panel, 0, 0);
  lv_obj_set_style_border_width(history_panel, 0, 0);
  // lv_obj_set_style_border_color(history_panel, lv_color_hex(0x1F2937), 0);
  /* 为了在 240px 高度中完整容纳“密钥行 + 7 行尝试”，减小内边距与行距 */
  lv_obj_set_style_pad_all(history_panel, 0, 0);
  lv_obj_set_style_pad_row(history_panel, 0, 0);
  lv_obj_set_style_pad_left(history_panel, 20, 0);
  lv_obj_set_flex_flow(history_panel, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(history_panel, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START);
  lv_obj_set_scroll_dir(history_panel, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(history_panel, LV_SCROLLBAR_MODE_OFF);
  view->ui.history_panel = history_panel;

  /* 右侧：状态与提示的面板 */
  lv_obj_t *side_panel = lv_obj_create(game_area);
  lv_obj_set_size(side_panel, side_panel_w, LV_VER_RES);
  lv_obj_set_style_bg_color(side_panel, lv_color_hex(0x0B1221), 0);
  lv_obj_set_style_bg_opa(side_panel, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(side_panel, 0, 0);
  lv_obj_set_style_border_width(side_panel, 0, 0);
  // lv_obj_set_style_border_color(side_panel, lv_color_hex(0x111827), 0);
  lv_obj_set_style_pad_all(side_panel, 0, 0);
  lv_obj_set_style_pad_top(side_panel, 10, 0);
  lv_obj_set_flex_flow(side_panel, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(side_panel, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_START);
  lv_obj_clear_flag(side_panel, LV_OBJ_FLAG_SCROLLABLE);

  /* 尝试信息文字放在右侧顶部，避免遮挡棋盘 */
  lv_obj_t *attempts_label = lv_label_create(side_panel);
  lv_obj_set_style_text_color(attempts_label, lv_color_hex(0xE5E7EB), 0);
  lv_obj_set_style_text_font(attempts_label, system_get_text_font(), 0);
  lv_label_set_long_mode(attempts_label, LV_LABEL_LONG_WRAP);
  // lv_arclabel_set_text_horizontal_align(attempts_label, LV_TEXT_ALIGN_CENTER);
  lv_obj_set_style_text_align(attempts_label, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_width(attempts_label, side_panel_w - 8);
  view->ui.attempts_label = attempts_label;

  /* 右侧栏：KEY 密码显示区（放到 attempts_label 下面） */
  lv_obj_t *secret_row = lv_obj_create(side_panel);
  lv_obj_set_size(secret_row, LV_SIZE_CONTENT, 28);
  lv_obj_set_style_bg_color(secret_row, lv_color_hex(0x020617), 0);
  lv_obj_set_style_bg_opa(secret_row, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(secret_row, 6, 0);
  lv_obj_set_style_border_width(secret_row, 1, 0);
  lv_obj_set_style_border_color(secret_row, lv_color_hex(0x111827), 0);
  lv_obj_set_style_pad_all(secret_row, 2, 0);
  lv_obj_set_style_pad_column(secret_row, 3, 0);
  lv_obj_set_flex_flow(secret_row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(secret_row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER);
  lv_obj_clear_flag(secret_row, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t *secret_label = lv_label_create(secret_row);
  lv_label_set_text(secret_label, "KEY");
  lv_obj_set_style_text_color(secret_label, lv_color_hex(0x9CA3AF), 0);
  lv_obj_set_style_text_font(secret_label, system_get_text_font(), 0);

  for (int i = 0; i < MASTERMIND_CODE_LENGTH; i++) {
    lv_obj_t *slot = lv_obj_create(secret_row);
    lv_obj_set_size(slot, 14, 14);
    lv_obj_set_style_radius(slot, 4, 0);
    lv_obj_set_style_bg_color(slot, lv_color_hex(0x020617), 0);
    lv_obj_set_style_bg_opa(slot, LV_OPA_60, 0);
    lv_obj_set_style_border_width(slot, 1, 0);
    lv_obj_set_style_border_color(slot, lv_color_hex(0x1F2937), 0);
    lv_obj_clear_flag(slot, LV_OBJ_FLAG_SCROLLABLE);
    view->ui.secret_display[i] = slot;
  }

  for (int i = 0; i < MASTERMIND_MAX_ATTEMPTS; i++) {
    /* 下面的每一行代表一次历史尝试 */
    lv_obj_t *row = lv_obj_create(history_panel);
    lv_obj_set_size(row, LV_SIZE_CONTENT, 28);
    lv_obj_set_style_bg_color(row, lv_color_hex(0x020617), 0);
    lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(row, 4, 0);
    lv_obj_set_style_border_width(row, 1, 0);
    lv_obj_set_style_border_color(row, lv_color_hex(0x0F172A), 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_style_pad_hor(row, 2, 0);
    lv_obj_set_style_pad_column(row, 4, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    view->ui.guess_history[i] = row;
    view->ui.guess_uis[i].peg = row;

    /* 左侧不显示序号，和玩具一样只显示方块 */

    for (int j = 0; j < MASTERMIND_CODE_LENGTH; j++) {
      lv_obj_t *peg = lv_obj_create(row);
      lv_obj_set_size(peg, 19, 19);
      lv_obj_set_style_border_width(peg, 1, 0);
      lv_obj_set_style_pad_all(peg, 0, 0);
      lv_obj_set_style_radius(peg, 4, 0);
      lv_obj_set_style_bg_color(peg, lv_color_hex(0x111827), 0);
      // lv_obj_set_style_bg_opa(peg, LV_OPA_50, 0);
      lv_obj_clear_flag(peg, LV_OBJ_FLAG_SCROLLABLE);
      view->ui.guess_uis[i].peg_slots[j] = peg;

      // 底部横条提示，位于方块下方，便于低分辨率观察
      lv_obj_t *bar = lv_obj_create(peg);
      lv_obj_set_size(bar, 19, 6);
      lv_obj_set_style_border_width(bar, 0, 0);
      lv_obj_set_style_pad_all(bar, 0, 0);
      lv_obj_set_style_radius(bar, 2, 0);
      lv_obj_set_style_bg_color(bar, lv_color_hex(0x0B0B0F), 0);
      lv_obj_set_style_bg_opa(bar, LV_OPA_0, 0);
      lv_obj_add_flag(bar, LV_OBJ_FLAG_HIDDEN);
      lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
      lv_obj_align(bar, LV_ALIGN_BOTTOM_MID, 0, 0);
      view->ui.guess_uis[i].slot_hint_bars[j] = bar;
    }

    /* 右侧 4 颗小灯 2x2 排列，每个灯对应一个方块 */
    lv_obj_t *feedback = lv_obj_create(row);
    lv_obj_set_size(feedback, 19, 19);
    lv_obj_set_style_bg_opa(feedback, LV_OPA_TRANSP, 0);
    lv_obj_set_style_pad_all(feedback, 0, 0);
    lv_obj_set_flex_flow(feedback, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_row(feedback, 2, 0);
    lv_obj_set_style_pad_column(feedback, 2, 0);
    lv_obj_set_flex_align(feedback, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(feedback, LV_OBJ_FLAG_SCROLLABLE);
    view->ui.guess_uis[i].feedback_bg = feedback;

    for (int k = 0; k < 4; k++) {
      lv_obj_t *fb = lv_obj_create(feedback);
      lv_obj_set_size(fb, 6, 6);
      lv_obj_set_style_border_width(fb, 0, 0);
      lv_obj_set_style_radius(fb, LV_RADIUS_CIRCLE, 0);
      lv_obj_set_style_bg_color(fb, lv_color_hex(0x111827), 0);
      lv_obj_clear_flag(fb, LV_OBJ_FLAG_SCROLLABLE);
      view->ui.guess_uis[i].feedback_pegs[k] = fb;
    }
  }

  /* 右侧底部：提示与状态文本 */
  // lv_obj_t *spacer = lv_obj_create(side_panel);
  // lv_obj_set_size(spacer, 1, 1);
  // lv_obj_set_style_bg_opa(spacer, LV_OPA_TRANSP, 0);
  // lv_obj_set_flex_grow(spacer, 1);

  lv_obj_t *hint = lv_label_create(side_panel);
  lv_label_set_text(hint, "");
  lv_obj_set_style_text_color(hint, lv_color_hex(0x9CA3AF), 0);
  lv_obj_set_style_text_font(hint, system_get_text_font(), 0);
  lv_label_set_long_mode(hint, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(hint, side_panel_w - 8);
  lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_CENTER, 0);
  view->ui.submit_hint = hint;

  lv_obj_t *status_label = lv_label_create(side_panel);
  lv_label_set_text(status_label, "");
  lv_obj_set_style_text_color(status_label, lv_color_hex(0xE5E7EB), 0);
  lv_obj_set_style_text_font(status_label, system_get_text_font(), 0);
  lv_label_set_long_mode(status_label, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(status_label, side_panel_w - 8);
  lv_obj_set_style_text_align(status_label, LV_TEXT_ALIGN_CENTER, 0);
  view->ui.status_label = status_label;

  lv_obj_t *pause_layer = lv_obj_create(cont);
  lv_obj_set_size(pause_layer, LV_HOR_RES, LV_VER_RES);
  lv_obj_set_style_bg_color(pause_layer, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(pause_layer, LV_OPA_60, 0);
  lv_obj_set_style_pad_all(pause_layer, 0, 0);
  lv_obj_set_style_border_width(pause_layer, 0, 0);
  lv_obj_center(pause_layer);
  view->ui.pause_layer = pause_layer;

  lv_obj_t *pause_panel = lv_obj_create(pause_layer);
  lv_obj_set_size(pause_panel, 220, 210);
  lv_obj_center(pause_panel);
  lv_obj_set_style_bg_color(pause_panel, lv_color_hex(0x111827), 0);
  lv_obj_set_style_bg_opa(pause_panel, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(pause_panel, 12, 0);
  lv_obj_set_style_border_width(pause_panel, 1, 0);
  lv_obj_set_style_border_color(pause_panel, lv_color_hex(0x1F2937), 0);
  lv_obj_set_style_pad_all(pause_panel, 12, 0);
  lv_obj_set_style_pad_column(pause_panel, 8, 0);
  lv_obj_set_flex_flow(pause_panel, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(pause_panel, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER);
  lv_obj_clear_flag(pause_panel, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.pause_panel = pause_panel;

  lv_obj_t *pause_title = lv_label_create(pause_panel);
  lv_label_set_text(pause_title, "暂停");
  lv_obj_set_style_text_color(pause_title, lv_color_hex(0xE5E7EB), 0);
  lv_obj_set_style_text_font(pause_title, system_get_text_font(), 0);

  lv_obj_t *continue_btn = lv_btn_create(pause_panel);
  lv_obj_set_size(continue_btn, 180, 30);
  lv_obj_t *continue_label = lv_label_create(continue_btn);
  lv_label_set_text(continue_label, "继续");
  lv_obj_center(continue_label);
  view->ui.pause_continue_btn = continue_btn;

  lv_obj_t *difficulty_btn = lv_btn_create(pause_panel);
  lv_obj_set_size(difficulty_btn, 180, 30);
  lv_obj_t *difficulty_label_obj = lv_label_create(difficulty_btn);
  lv_label_set_text(difficulty_label_obj, "切换模式/难度");
  lv_obj_center(difficulty_label_obj);
  view->ui.pause_difficulty_btn = difficulty_btn;

  lv_obj_t *help_btn = lv_btn_create(pause_panel);
  lv_obj_set_size(help_btn, 180, 30);
  lv_obj_t *help_label = lv_label_create(help_btn);
  lv_label_set_text(help_label, "帮助");
  lv_obj_center(help_label);
  view->ui.pause_help_btn = help_btn;

  lv_obj_t *exit_btn = lv_btn_create(pause_panel);
  lv_obj_set_size(exit_btn, 180, 30);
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
  lv_obj_set_size(help_panel, 240, 200);
  lv_obj_center(help_panel);
  lv_obj_set_style_bg_color(help_panel, lv_color_hex(0x111827), 0);
  lv_obj_set_style_bg_opa(help_panel, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(help_panel, 12, 0);
  lv_obj_set_style_border_width(help_panel, 1, 0);
  lv_obj_set_style_border_color(help_panel, lv_color_hex(0x1F2937), 0);
  lv_obj_set_style_pad_all(help_panel, 12, 0);
  lv_obj_set_flex_flow(help_panel, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(help_panel, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START,
                        LV_FLEX_ALIGN_CENTER);
  lv_obj_set_scroll_dir(help_panel, LV_DIR_VER);
  view->ui.help_panel = help_panel;

  lv_obj_t *help_title = lv_label_create(help_panel);
  lv_label_set_text(help_title, "游戏帮助");
  lv_obj_set_style_text_color(help_title, lv_color_hex(0xE5E7EB), 0);
  lv_obj_set_style_text_font(help_title, system_get_text_font(), 0);

  lv_obj_t *help_text = lv_label_create(help_panel);
  const char *main_key = get_main_key_name();
  const char *horizontal_hint = get_horizontal_key_hint();
  char help_buf[768];
  snprintf(help_buf, sizeof(help_buf),
           "【游戏介绍】\n"
           "Mastermind "
           "是一款经典的逻辑推理游戏。你需要通过猜测和提示"
           "来破解4位颜色的密码组合。\n\n"
           "【操作说明】\n"
           "• 短按上下键:切换颜色\n"
           "%s"
           "• 短按%s:移动位置\n"
           "• 长按%s:提交猜测\n\n"
           "【初级闯关】\n"
           "每个方块下方有横线灯\n"
           "• 绿色:颜色和位置都对\n"
           "• 白色:颜色对但位置错\n"
           "• 黑色:该颜色不存在\n\n"
           "【高级闯关】\n"
           "圆点只提示数量\n"
           "• 绿点:颜色和位置都对\n"
           "• 白点:颜色对但位置错\n"
           "• 不显示具体位置信息\n\n"
           "【难度设置】\n"
           "• 简单:8次尝试\n"
           "• 普通:7次尝试\n"
           "• 困难:6次尝试+90秒限时\n",
           horizontal_hint, main_key, main_key);
  lv_label_set_text(help_text, help_buf);
  lv_obj_set_style_text_color(help_text, lv_color_hex(0x9CA3AF), 0);
  lv_obj_set_style_text_font(help_text, system_get_text_font(), 0);
  lv_label_set_long_mode(help_text, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(help_text, 200);
  lv_obj_set_height(help_text, LV_SIZE_CONTENT);

  /* 模式/难度选择弹窗 */
  lv_obj_t *mode_select_layer = lv_obj_create(cont);
  lv_obj_set_size(mode_select_layer, LV_HOR_RES, LV_VER_RES);
  lv_obj_set_style_bg_color(mode_select_layer, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(mode_select_layer, LV_OPA_60, 0);
  lv_obj_set_style_pad_all(mode_select_layer, 0, 0);
  lv_obj_set_style_border_width(mode_select_layer, 0, 0);
  lv_obj_center(mode_select_layer);
  view->ui.mode_select_layer = mode_select_layer;

  lv_obj_t *mode_select_panel = lv_obj_create(mode_select_layer);
  lv_obj_set_size(mode_select_panel, LV_HOR_RES, LV_VER_RES);
  lv_obj_center(mode_select_panel);
  lv_obj_set_style_bg_color(mode_select_panel, lv_color_hex(0x111827), 0);
  lv_obj_set_style_bg_opa(mode_select_panel, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(mode_select_panel, 12, 0);
  lv_obj_set_style_border_width(mode_select_panel, 1, 0);
  lv_obj_set_style_border_color(mode_select_panel, lv_color_hex(0x1F2937), 0);
  lv_obj_set_style_pad_all(mode_select_panel, 12, 0);
  lv_obj_set_style_pad_row(mode_select_panel, 4, 0);
  lv_obj_set_flex_flow(mode_select_panel, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(mode_select_panel, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER);
  lv_obj_clear_flag(mode_select_panel, LV_OBJ_FLAG_SCROLLABLE);
  view->ui.mode_select_panel = mode_select_panel;

  lv_obj_t *mode_select_title = lv_label_create(mode_select_panel);
  lv_label_set_text(mode_select_title, "选择模式和难度");
  lv_obj_set_style_text_color(mode_select_title, lv_color_hex(0xE5E7EB), 0);
  lv_obj_set_style_text_font(mode_select_title, system_get_text_font(), 0);
  view->ui.mode_select_title = mode_select_title;

  /* 模式选择 */
  lv_obj_t *mode_label = lv_label_create(mode_select_panel);
  lv_label_set_text(mode_label, "模式:");
  lv_obj_set_style_text_color(mode_label, lv_color_hex(0x9CA3AF), 0);
  lv_obj_set_style_text_font(mode_label, system_get_text_font(), 0);
  lv_obj_set_width(mode_label, 210);
  lv_obj_set_style_text_align(mode_label, LV_TEXT_ALIGN_LEFT, 0);

  lv_obj_t *mode_row = lv_obj_create(mode_select_panel);
  lv_obj_set_size(mode_row, 210, 40);
  lv_obj_set_style_bg_opa(mode_row, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(mode_row, 0, 0);
  lv_obj_set_style_pad_all(mode_row, 0, 0);
  lv_obj_set_style_pad_column(mode_row, 8, 0);
  lv_obj_set_flex_flow(mode_row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(mode_row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER);
  lv_obj_clear_flag(mode_row, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t *mode_btn_beginner = lv_btn_create(mode_row);
  lv_obj_set_size(mode_btn_beginner, 100, 36);
  lv_obj_t *mode_label_beginner = lv_label_create(mode_btn_beginner);
  lv_label_set_text(mode_label_beginner, "初级");
  lv_obj_center(mode_label_beginner);
  view->ui.mode_btn_beginner = mode_btn_beginner;
  view->ui.mode_label_beginner = mode_label_beginner;

  lv_obj_t *mode_btn_advanced = lv_btn_create(mode_row);
  lv_obj_set_size(mode_btn_advanced, 100, 36);
  lv_obj_t *mode_label_advanced = lv_label_create(mode_btn_advanced);
  lv_label_set_text(mode_label_advanced, "高级");
  lv_obj_center(mode_label_advanced);
  view->ui.mode_btn_advanced = mode_btn_advanced;
  view->ui.mode_label_advanced = mode_label_advanced;

  /* 难度选择 */
  lv_obj_t *level_label = lv_label_create(mode_select_panel);
  lv_label_set_text(level_label, "难度:");
  lv_obj_set_style_text_color(level_label, lv_color_hex(0x9CA3AF), 0);
  lv_obj_set_style_text_font(level_label, system_get_text_font(), 0);
  lv_obj_set_width(level_label, 210);
  lv_obj_set_style_text_align(level_label, LV_TEXT_ALIGN_LEFT, 0);

  lv_obj_t *level_row = lv_obj_create(mode_select_panel);
  lv_obj_set_size(level_row, 210, 40);
  lv_obj_set_style_bg_opa(level_row, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(level_row, 0, 0);
  lv_obj_set_style_pad_all(level_row, 0, 0);
  lv_obj_set_style_pad_column(level_row, 8, 0);
  lv_obj_set_flex_flow(level_row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(level_row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER);
  lv_obj_clear_flag(level_row, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t *level_btn_easy = lv_btn_create(level_row);
  lv_obj_set_size(level_btn_easy, 65, 36);
  lv_obj_t *level_label_easy = lv_label_create(level_btn_easy);
  lv_label_set_text(level_label_easy, "简单");
  lv_obj_center(level_label_easy);
  view->ui.level_btn_easy = level_btn_easy;
  view->ui.level_label_easy = level_label_easy;

  lv_obj_t *level_btn_normal = lv_btn_create(level_row);
  lv_obj_set_size(level_btn_normal, 65, 36);
  lv_obj_t *level_label_normal = lv_label_create(level_btn_normal);
  lv_label_set_text(level_label_normal, "正常");
  lv_obj_center(level_label_normal);
  view->ui.level_btn_normal = level_btn_normal;
  view->ui.level_label_normal = level_label_normal;

  lv_obj_t *level_btn_hard = lv_btn_create(level_row);
  lv_obj_set_size(level_btn_hard, 65, 36);
  lv_obj_t *level_label_hard = lv_label_create(level_btn_hard);
  lv_label_set_text(level_label_hard, "困难");
  lv_obj_center(level_label_hard);
  view->ui.level_btn_hard = level_btn_hard;
  view->ui.level_label_hard = level_label_hard;

  /* 确认和取消按钮 */
  lv_obj_t *btn_row = lv_obj_create(mode_select_panel);
  lv_obj_set_size(btn_row, 210, 40);
  lv_obj_set_style_bg_opa(btn_row, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(btn_row, 0, 0);
  lv_obj_set_style_pad_all(btn_row, 0, 0);
  lv_obj_set_style_pad_column(btn_row, 8, 0);
  lv_obj_set_flex_flow(btn_row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(btn_row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER);
  lv_obj_clear_flag(btn_row, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t *mode_confirm_btn = lv_btn_create(btn_row);
  lv_obj_set_size(mode_confirm_btn, 100, 36);
  lv_obj_t *mode_confirm_label = lv_label_create(mode_confirm_btn);
  lv_label_set_text(mode_confirm_label, "确认");
  lv_obj_center(mode_confirm_label);
  view->ui.mode_confirm_btn = mode_confirm_btn;

  lv_obj_t *mode_cancel_btn = lv_btn_create(btn_row);
  lv_obj_set_size(mode_cancel_btn, 100, 36);
  lv_obj_t *mode_cancel_label = lv_label_create(mode_cancel_btn);
  lv_label_set_text(mode_cancel_label, "取消");
  lv_obj_center(mode_cancel_label);
  view->ui.mode_cancel_btn = mode_cancel_btn;

  for (int m = 0; m < 2; m++) {
    for (int l = 0; l < 3; l++) {
      view->high_scores[m][l] =
          load_high_score((mastermind_mode_t)m, (mastermind_level_t)l);
    }
  }
  view->high_score_best_attempts = load_high_score(MASTERMIND_MODE_BEGINNER,
                                                   MASTERMIND_LEVEL_EASY);
  view->mode = MASTERMIND_MODE_BEGINNER;
  view->level = MASTERMIND_LEVEL_EASY;
  view->selected_mode = MASTERMIND_MODE_BEGINNER;
  view->selected_level = MASTERMIND_LEVEL_EASY;

  view->game_timer =
      lv_timer_create(mastermind_timer_cb, MASTERMIND_TIMER_PERIOD, view);

  view->help_scroll_timer =
      lv_timer_create(help_scroll_timer_cb, MASTERMIND_TIMER_PERIOD, view);
  lv_timer_pause(view->help_scroll_timer);
  view->help_scrolling = false;
  view->help_scroll_dir = 0;

  mastermind_view_start_game(view);
  hide_object(pause_layer, true);
  hide_object(help_layer, false);
  hide_object(mode_select_layer, true);
  view->help_visible = true;
  view->mode_select_visible = false;
  view->mode_select_index = 0;
  update_pause_menu_focus(view);
  return view;
}

void mastermind_view_delete(mastermind_view_t *self) {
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

void mastermind_view_start_game(mastermind_view_t *self) {
  if (!self) {
    return;
  }
  apply_mode_level(self, self->mode, self->level);
  self->high_score_best_attempts =
      self->high_scores[(int)self->mode][(int)self->level];
  self->state = MASTERMIND_GAME_PLAYING;
  self->pause_menu_visible = false;
  self->pause_menu_index = 0;
  self->attempts_used = 0;
  self->current_attempt = 0;
  self->current_position = 0;
  memset(self->guesses, 0, sizeof(self->guesses));
  generate_secret(self);
  reset_current_guess(self);
  reveal_secret(self, false);
  update_guess_rows(self);
  update_attempts_label(self);
  update_pause_menu_focus(self);
  const char *main_key = get_main_key_name();
  const char *horizontal_hint = get_horizontal_key_hint();
  char buf[128];
  if (strlen(horizontal_hint) > 0) {
    // CAM_1设备:有左右键
    snprintf(buf, sizeof(buf), "上下键换色\n左右键切换\n长按%s提交", main_key);
  } else {
    // GEN_5设备:没有左右键,主按键用于切换位置
    snprintf(buf, sizeof(buf), "上下键换色\n%s切换\n长按%s提交", main_key, main_key);
  }
  lv_label_set_text(self->ui.submit_hint, buf);
  hide_object(self->ui.pause_layer, true);
}

void mastermind_view_change_color(mastermind_view_t *self, int direction) {
  if (!self || self->pause_menu_visible || self->state == MASTERMIND_GAME_WIN ||
      self->state == MASTERMIND_GAME_LOSE) {
    return;
  }
  int idx = self->current_position;
  int color = (int)self->current_guess.colors[idx];
  color += direction;
  if (color < 0) {
    color = self->color_count - 1;
  } else if (color >= self->color_count) {
    color = 0;
  }
  self->current_guess.colors[idx] = (mastermind_color_t)color;
  if (self->state == MASTERMIND_GAME_READY) {
    self->state = MASTERMIND_GAME_PLAYING;
  }
  update_guess_rows(self);
}

void mastermind_view_next_position(mastermind_view_t *self) {
  if (!self || self->pause_menu_visible || self->state == MASTERMIND_GAME_WIN ||
      self->state == MASTERMIND_GAME_LOSE) {
    return;
  }
  self->current_position =
      (self->current_position + 1) % MASTERMIND_CODE_LENGTH;
  update_guess_rows(self);
}

void mastermind_view_previous_position(mastermind_view_t *self) {
  if (!self || self->pause_menu_visible || self->state == MASTERMIND_GAME_WIN ||
      self->state == MASTERMIND_GAME_LOSE) {
    return;
  }
  self->current_position =
      (self->current_position - 1 + MASTERMIND_CODE_LENGTH) %
      MASTERMIND_CODE_LENGTH;
  update_guess_rows(self);
}

void mastermind_view_submit_guess(mastermind_view_t *self) {
  if (!self || self->pause_menu_visible ||
      (self->state != MASTERMIND_GAME_PLAYING &&
       self->state != MASTERMIND_GAME_READY)) {
    return;
  }
  if (self->attempts_used >= self->attempt_limit) {
    return;
  }

  mastermind_guess_t *guess = &self->guesses[self->attempts_used];
  memcpy(guess->colors, self->current_guess.colors,
         sizeof(self->current_guess.colors));

  evaluate_guess(&self->secret_code, guess, &guess->exact_matches,
                 &guess->color_matches);

  // 初级模式：逐格提示（下划线灯）
  if (self->mode == MASTERMIND_MODE_BEGINNER) {
    bool matched_secret[MASTERMIND_CODE_LENGTH] = {false};
    bool matched_guess[MASTERMIND_CODE_LENGTH] = {false};
    int remain[MASTERMIND_COLOR_COUNT] = {0};

    // 先标记位置正确
    for (int i = 0; i < MASTERMIND_CODE_LENGTH; i++) {
      if (self->secret_code.colors[i] == guess->colors[i]) {
        matched_secret[i] = true;
        matched_guess[i] = true;
        guess->slot_hints[i] = 1;
      } else {
        guess->slot_hints[i] = 0;
      }
    }

    // 统计未匹配的秘密颜色频次
    for (int i = 0; i < MASTERMIND_CODE_LENGTH; i++) {
      if (!matched_secret[i]) {
        int c = (int)self->secret_code.colors[i];
        if (c >= 0 && c < MASTERMIND_COLOR_COUNT) {
          remain[c]++;
        }
      }
    }

    // 处理“颜色正确但位置错误”
    for (int i = 0; i < MASTERMIND_CODE_LENGTH; i++) {
      if (matched_guess[i]) {
        continue;
      }
      int gc = (int)guess->colors[i];
      if (gc >= 0 && gc < MASTERMIND_COLOR_COUNT && remain[gc] > 0) {
        guess->slot_hints[i] = 2;
        remain[gc]--;
      } else {
        guess->slot_hints[i] = 3; // 不存在
      }
    }
  } else {
    memset(guess->slot_hints, 0, sizeof(guess->slot_hints));
  }
  guess->is_revealed = true;

  self->attempts_used++;
  self->current_attempt = self->attempts_used - 1;

  int exact = guess->exact_matches;

  if (exact == MASTERMIND_CODE_LENGTH) {
    self->state = MASTERMIND_GAME_WIN;
    reveal_secret(self, true);
    int attempt_cost = self->attempts_used;
    int current_best =
        self->high_scores[(int)self->mode][(int)self->level];
    if (attempt_cost > 0 && (current_best == 0 || attempt_cost < current_best)) {
      self->high_scores[(int)self->mode][(int)self->level] = attempt_cost;
      save_high_score(self->mode, self->level, attempt_cost);
    }
    self->high_score_best_attempts =
        self->high_scores[(int)self->mode][(int)self->level];
    const char *main_key = get_main_key_name();
    char buf[64];
    snprintf(buf, sizeof(buf), "破解成功! 按%s重来", main_key);
    set_status_text(self, buf, false);
    snprintf(buf, sizeof(buf), "按%s重来", main_key);
    lv_label_set_text(self->ui.submit_hint, buf);
  } else if (self->attempts_used >= self->attempt_limit) {
    self->state = MASTERMIND_GAME_LOSE;
    reveal_secret(self, true);
    set_status_text(self, "机会用完! 密码已揭示", false);
    const char *main_key = get_main_key_name();
    char buf[64];
    snprintf(buf, sizeof(buf), "按%s重来", main_key);
    lv_label_set_text(self->ui.submit_hint, buf);
  } else {
    self->state = MASTERMIND_GAME_PLAYING;
    self->current_attempt = self->attempts_used;
    self->current_position = 0;
    memcpy(self->current_guess.colors, guess->colors,
           sizeof(self->current_guess.colors));
    set_status_text(self, "请继续排除", false);
  }

  update_guess_rows(self);
  update_attempts_label(self);
  update_pause_menu_focus(self);
  const char *main_key = get_main_key_name();
  const char *horizontal_hint = get_horizontal_key_hint();
  char buf[128];
  if (strlen(horizontal_hint) > 0) {
    // CAM_1设备:有左右键
    snprintf(buf, sizeof(buf), "上下键换色\n左右键切换\n长按%s提交", main_key);
  } else {
    // GEN_5设备:没有左右键,主按键用于切换位置
    snprintf(buf, sizeof(buf), "上下键换色\n%s切换\n长按%s提交", main_key, main_key);
  }
  lv_label_set_text(self->ui.submit_hint, buf);
  hide_object(self->ui.pause_layer, true);
}

void mastermind_view_show_pause_menu(mastermind_view_t *self) {
  if (!self || self->pause_menu_visible) {
    return;
  }
  mastermind_view_hide_mode_select(self);
  self->pause_menu_visible = true;
  if (self->state != MASTERMIND_GAME_WIN &&
      self->state != MASTERMIND_GAME_LOSE) {
    self->state = MASTERMIND_GAME_PAUSED;
  }
  hide_object(self->ui.pause_layer, false);
  update_pause_menu_focus(self);
}

void mastermind_view_hide_pause_menu(mastermind_view_t *self) {
  if (!self || !self->pause_menu_visible) {
    return;
  }
  self->pause_menu_visible = false;
  hide_object(self->ui.pause_layer, true);
  if (self->state == MASTERMIND_GAME_PAUSED) {
    self->state = MASTERMIND_GAME_PLAYING;
  }
}

void mastermind_view_pause_menu_next(mastermind_view_t *self, int dir) {
  if (!self || !self->pause_menu_visible) {
    return;
  }
  int count = 4;
  self->pause_menu_index = (self->pause_menu_index + dir + count) % count;
  update_pause_menu_focus(self);
}

bool mastermind_view_pause_menu_confirm(mastermind_view_t *self) {
  if (!self || !self->pause_menu_visible) {
    return false;
  }
  bool exit_game = false;
  switch (self->pause_menu_index) {
  case 0:
    mastermind_view_hide_pause_menu(self);
    break;
  case 1:
    mastermind_view_show_mode_select(self);
    break;
  case 2:
    self->help_visible = true;
    hide_object(self->ui.help_layer, false);
    break;
  case 3:
    exit_game = true;
    break;
  default:
    break;
  }
  return exit_game;
}

static void mastermind_timer_cb(lv_timer_t *timer) {
  mastermind_view_t *view = (mastermind_view_t *)lv_timer_get_user_data(timer);
  if (!view) {
    return;
  }
  float elapsed = (float)MASTERMIND_TIMER_PERIOD;
  update_status_timer(view, elapsed);
  if (view->state == MASTERMIND_GAME_PAUSED || view->pause_menu_visible) {
    return;
  }
  if (view->state == MASTERMIND_GAME_PLAYING && view->time_limit_ms > 0.0f) {
    view->time_left_ms -= elapsed;
    if (view->time_left_ms <= 0.0f) {
      view->time_left_ms = 0.0f;
      view->state = MASTERMIND_GAME_LOSE;
      reveal_secret(view, true);
      set_status_text(view, "挑战模式超时!", false);
      lv_label_set_text_fmt(view->ui.submit_hint, "按%s重来", get_main_key_name());
    }
    update_attempts_label(view);
  }
}

static void help_scroll_timer_cb(lv_timer_t *timer) {
  mastermind_view_t *view = (mastermind_view_t *)lv_timer_get_user_data(timer);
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

static void update_mode_select_focus(mastermind_view_t *view) {
  if (!view) {
    return;
  }
  lv_obj_t *mode_btns[2] = {view->ui.mode_btn_beginner,
                             view->ui.mode_btn_advanced};
  lv_obj_t *level_btns[3] = {view->ui.level_btn_easy,
                               view->ui.level_btn_normal,
                               view->ui.level_btn_hard};
  lv_obj_t *action_btns[2] = {view->ui.mode_confirm_btn,
                               view->ui.mode_cancel_btn};

  for (int i = 0; i < 2; i++) {
    if (!mode_btns[i]) {
      continue;
    }
    bool focus = (view->mode_select_index == i);
    bool selected = (view->selected_mode == (mastermind_mode_t)i);
    lv_obj_set_style_bg_color(
        mode_btns[i], selected ? lv_color_hex(0x2F80ED) : lv_color_hex(0x263042),
        0);
    lv_obj_set_style_border_width(mode_btns[i], focus ? 3 : 0, 0);
    lv_obj_set_style_border_color(mode_btns[i],
                                   focus ? lv_color_hex(0xF59E0B)
                                         : lv_color_hex(0x000000), 0);
    lv_obj_set_style_radius(mode_btns[i], 6, 0);
    lv_obj_set_style_text_color(mode_btns[i], lv_color_hex(0xFFFFFF), 0);
  }

  for (int i = 0; i < 3; i++) {
    if (!level_btns[i]) {
      continue;
    }
    bool focus = (view->mode_select_index == i + 2);
    bool selected = (view->selected_level == (mastermind_level_t)i);
    lv_obj_set_style_bg_color(
        level_btns[i], selected ? lv_color_hex(0x2F80ED) : lv_color_hex(0x263042),
        0);
    lv_obj_set_style_border_width(level_btns[i], focus ? 3 : 0, 0);
    lv_obj_set_style_border_color(level_btns[i],
                                   focus ? lv_color_hex(0xF59E0B)
                                         : lv_color_hex(0x000000), 0);
    lv_obj_set_style_radius(level_btns[i], 6, 0);
    lv_obj_set_style_text_color(level_btns[i], lv_color_hex(0xFFFFFF), 0);
  }

  for (int i = 0; i < 2; i++) {
    if (!action_btns[i]) {
      continue;
    }
    bool focus = (view->mode_select_index == i + 5);
    lv_obj_set_style_bg_color(action_btns[i], lv_color_hex(0x263042), 0);
    lv_obj_set_style_border_width(action_btns[i], focus ? 3 : 0, 0);
    lv_obj_set_style_border_color(action_btns[i],
                                   focus ? lv_color_hex(0xF59E0B)
                                         : lv_color_hex(0x000000), 0);
    lv_obj_set_style_radius(action_btns[i], 6, 0);
    lv_obj_set_style_text_color(action_btns[i], lv_color_hex(0xFFFFFF), 0);
  }
}

void mastermind_view_show_mode_select(mastermind_view_t *self) {
  if (!self || self->mode_select_visible) {
    return;
  }
  self->pause_menu_was_visible = self->pause_menu_visible;
  mastermind_view_hide_pause_menu(self);
  self->mode_select_visible = true;
  self->selected_mode = self->mode;
  self->selected_level = self->level;
  self->mode_select_index = 0;
  update_mode_select_focus(self);
  hide_object(self->ui.mode_select_layer, false);
}

void mastermind_view_hide_mode_select(mastermind_view_t *self) {
  if (!self || !self->mode_select_visible) {
    return;
  }
  self->mode_select_visible = false;
  hide_object(self->ui.mode_select_layer, true);
  if (self->pause_menu_was_visible) {
    mastermind_view_show_pause_menu(self);
  }
}

void mastermind_view_mode_select_next(mastermind_view_t *self, int dir) {
  if (!self || !self->mode_select_visible) {
    return;
  }
  int count = 7;
  self->mode_select_index = (self->mode_select_index + dir + count) % count;
  update_mode_select_focus(self);
}

void mastermind_view_mode_select_action(mastermind_view_t *self) {
  if (!self || !self->mode_select_visible) {
    return;
  }

  if (self->mode_select_index < 2) {
    self->selected_mode = (mastermind_mode_t)self->mode_select_index;
    update_mode_select_focus(self);
  } else if (self->mode_select_index < 5) {
    self->selected_level =
        (mastermind_level_t)(self->mode_select_index - 2);
    update_mode_select_focus(self);
  } else if (self->mode_select_index == 5) {
    self->mode = self->selected_mode;
    self->level = self->selected_level;
    mastermind_view_start_game(self);
    char buf[48];
    snprintf(buf, sizeof(buf), "%s %s", mode_label(self->mode),
             level_label(self->level));
    set_status_text(self, buf, false);
    mastermind_view_hide_mode_select(self);
  } else if (self->mode_select_index == 6) {
    mastermind_view_hide_mode_select(self);
  }
}

bool mastermind_view_mode_select_confirm(mastermind_view_t *self) {
  (void)self;
  return false;
}
