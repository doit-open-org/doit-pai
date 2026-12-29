#include "anti_addiction.h"
#include "app_i18n.h"
#include "system.h"
#include "page/page.h"
#include "page/toast/toast.h"

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl/lvgl.h"
#endif

#include <string.h>
#include <time.h>

#define PREF_AA_LIMIT      "aa_limit"
#define PREF_AA_LAST_RESET "aa_last_rst"
#define PREF_AA_PLAY_TIME  "aa_play_t"
#define DEFAULT_LIMIT      AA_LIMIT_1HR
#define AA_CHECK_INTERVAL_MS (10 * 1000)

static const char *s_game_page_names[] = {
    "flappy_bird", "jumping", "plane_shooter", "mastermind",
    "brick_breaker", "virtual_pet", "tetris",
};
#define GAME_PAGE_NAME_COUNT (sizeof(s_game_page_names) / sizeof(s_game_page_names[0]))

static const int s_limit_seconds[] = {
    0,      /* AA_LIMIT_BANNED */
    600,    /* AA_LIMIT_10MIN */
    1200,   /* AA_LIMIT_20MIN */
    1800,   /* AA_LIMIT_30MIN */
    3600,   /* AA_LIMIT_1HR */
    5400,   /* AA_LIMIT_1_5HR */
    7200,   /* AA_LIMIT_2HR */
    14400,  /* AA_LIMIT_4HR */
    0,      /* AA_LIMIT_UNLIMITED */
};

static const app_i18n_key_t s_limit_text_keys[] = {
    APP_I18N_SETTINGS_GAME_BANNED, APP_I18N_SETTINGS_10_MINUTES,
    APP_I18N_SETTINGS_20_MINUTES,  APP_I18N_SETTINGS_30_MINUTES,
    APP_I18N_SETTINGS_1_HOUR,      APP_I18N_SETTINGS_1_5_HOURS,
    APP_I18N_SETTINGS_2_HOURS,     APP_I18N_SETTINGS_4_HOURS,
    APP_I18N_SETTINGS_GAME_UNLIMITED,
};

static lv_timer_t *s_timer = NULL;
static bool s_is_game_blocked = false;

static bool is_game_page(const char *page_name) {
  if (!page_name)
    return false;
  for (size_t i = 0; i < GAME_PAGE_NAME_COUNT; i++) {
    if (strcmp(page_name, s_game_page_names[i]) == 0)
      return true;
  }
  return false;
}

static void check_daily_reset(void) {
  time_t now = time(NULL);
  struct tm tm_now;
  localtime_r(&now, &tm_now);

  struct tm tm_7am = tm_now;
  tm_7am.tm_hour = 7;
  tm_7am.tm_min = 0;
  tm_7am.tm_sec = 0;
  time_t today_7am = mktime(&tm_7am);

  time_t last_reset =
      (time_t)system_get_preference_int(PREF_AA_LAST_RESET, 0);

  if (last_reset < today_7am) {
    system_set_preference_int(PREF_AA_PLAY_TIME, 0);
    system_set_preference_int(PREF_AA_LAST_RESET, (int)now);
    anti_addiction_limit_t limit = anti_addiction_get_limit();
    s_is_game_blocked = (limit == AA_LIMIT_BANNED);
  }
}

static void aa_timer_cb(lv_timer_t *timer) {
  (void)timer;
  check_daily_reset();

  const char *current_page = page_get_current_name();
  if (!is_game_page(current_page))
    return;

  int play_time = system_get_preference_int(PREF_AA_PLAY_TIME, 0);
  play_time += 10;
  system_set_preference_int(PREF_AA_PLAY_TIME, play_time);

  anti_addiction_limit_t limit = anti_addiction_get_limit();
  if (limit == AA_LIMIT_BANNED || limit == AA_LIMIT_UNLIMITED)
    return;

  int max_seconds = s_limit_seconds[limit];
  if (play_time >= max_seconds) {
    s_is_game_blocked = true;
    toast_open(3000, app_i18n_text(APP_I18N_ANTI_ADDICTION_TIME_UP));
    if (page_last_has_name("ai_chat")) {
      page_pop_until("ai_chat");
    } else {
      page_back();
    }
  }
}

void anti_addiction_init(void) {
  int val = system_get_preference_int(PREF_AA_LIMIT, DEFAULT_LIMIT);
  if (val < 0 || val >= AA_LIMIT_COUNT) {
    val = DEFAULT_LIMIT;
    system_set_preference_int(PREF_AA_LIMIT, DEFAULT_LIMIT);
  }

  check_daily_reset();

  if ((anti_addiction_limit_t)val == AA_LIMIT_BANNED) {
    s_is_game_blocked = true;
  } else {
    int play_time = system_get_preference_int(PREF_AA_PLAY_TIME, 0);
    if (val != AA_LIMIT_UNLIMITED && play_time >= s_limit_seconds[val]) {
      s_is_game_blocked = true;
    }
  }

  s_timer = lv_timer_create(aa_timer_cb, AA_CHECK_INTERVAL_MS, NULL);
}

anti_addiction_limit_t anti_addiction_get_limit(void) {
  int val = system_get_preference_int(PREF_AA_LIMIT, DEFAULT_LIMIT);
  if (val < 0 || val >= AA_LIMIT_COUNT)
    return DEFAULT_LIMIT;
  return (anti_addiction_limit_t)val;
}

void anti_addiction_set_limit(anti_addiction_limit_t limit) {
  if (limit < 0 || limit >= AA_LIMIT_COUNT)
    return;
  system_set_preference_int(PREF_AA_LIMIT, (int)limit);

  if (limit == AA_LIMIT_BANNED) {
    s_is_game_blocked = true;
    const char *current_page = page_get_current_name();
    if (is_game_page(current_page)) {
      toast_open(3000, app_i18n_text(APP_I18N_ANTI_ADDICTION_GAME_BANNED));
      if (page_last_has_name("ai_chat")) {
        page_pop_until("ai_chat");
      } else {
        page_back();
      }
    }
  } else if (limit == AA_LIMIT_UNLIMITED) {
    s_is_game_blocked = false;
  } else {
    int play_time = system_get_preference_int(PREF_AA_PLAY_TIME, 0);
    if (play_time >= s_limit_seconds[limit]) {
      s_is_game_blocked = true;
      const char *current_page = page_get_current_name();
      if (is_game_page(current_page)) {
        toast_open(3000, app_i18n_text(APP_I18N_ANTI_ADDICTION_TIME_UP));
        if (page_last_has_name("ai_chat")) {
          page_pop_until("ai_chat");
        } else {
          page_back();
        }
      }
    } else {
      s_is_game_blocked = false;
    }
  }
}

int anti_addiction_get_remaining_seconds(void) {
  anti_addiction_limit_t limit = anti_addiction_get_limit();
  if (limit == AA_LIMIT_BANNED)
    return 0;
  if (limit == AA_LIMIT_UNLIMITED)
    return -1;
  int play_time = system_get_preference_int(PREF_AA_PLAY_TIME, 0);
  int remaining = s_limit_seconds[limit] - play_time;
  return remaining > 0 ? remaining : 0;
}

int anti_addiction_get_played_seconds(void) {
  return system_get_preference_int(PREF_AA_PLAY_TIME, 0);
}

bool anti_addiction_is_game_blocked(void) { return s_is_game_blocked; }

const char *anti_addiction_get_limit_display_text(void) {
  return anti_addiction_limit_to_text(anti_addiction_get_limit());
}

const char *anti_addiction_limit_to_text(anti_addiction_limit_t limit) {
  if (limit < 0 || limit >= AA_LIMIT_COUNT)
    return app_i18n_text(s_limit_text_keys[DEFAULT_LIMIT]);
  return app_i18n_text(s_limit_text_keys[limit]);
}
