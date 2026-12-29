#ifndef __ANTI_ADDICTION_H__
#define __ANTI_ADDICTION_H__

#include <stdbool.h>

typedef enum {
  AA_LIMIT_BANNED = 0,
  AA_LIMIT_10MIN,
  AA_LIMIT_20MIN,
  AA_LIMIT_30MIN,
  AA_LIMIT_1HR,
  AA_LIMIT_1_5HR,
  AA_LIMIT_2HR,
  AA_LIMIT_4HR,
  AA_LIMIT_UNLIMITED,
  AA_LIMIT_COUNT
} anti_addiction_limit_t;

void anti_addiction_init(void);
anti_addiction_limit_t anti_addiction_get_limit(void);
void anti_addiction_set_limit(anti_addiction_limit_t limit);
int anti_addiction_get_remaining_seconds(void);
int anti_addiction_get_played_seconds(void);
bool anti_addiction_is_game_blocked(void);
const char *anti_addiction_get_limit_display_text(void);
const char *anti_addiction_limit_to_text(anti_addiction_limit_t limit);

#define AA_LIMIT_OPTION_COUNT AA_LIMIT_COUNT

#endif
