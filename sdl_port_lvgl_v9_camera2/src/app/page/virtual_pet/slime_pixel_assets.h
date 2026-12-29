#ifndef __SLIME_PIXEL_ASSETS_H__
#define __SLIME_PIXEL_ASSETS_H__

#include <stdint.h>

#define SLIME_PIXEL_W 24
#define SLIME_PIXEL_H 24
#define SLIME_FRAME_COUNT 25

#define SLIME_ICON_W 8
#define SLIME_ICON_H 8

#define SLIME_CANVAS_W 96
#define SLIME_CANVAS_H 96

#define SLIME_BG_TILE_W 24
#define SLIME_BG_TILE_H 8

typedef struct {
  const uint8_t *frames;
  uint8_t length;
  uint8_t frame_period;
  uint8_t walk_mode;
  uint8_t bob_mode;
} slime_anim_sequence_t;

char slime_frame_sample(uint8_t frame_idx, uint8_t x, uint8_t y);

extern const char g_slime_icon_sleep[SLIME_ICON_H][SLIME_ICON_W + 1];
extern const char g_slime_icon_sick[SLIME_ICON_H][SLIME_ICON_W + 1];
extern const char g_slime_icon_critical[SLIME_ICON_H][SLIME_ICON_W + 1];

extern const char g_slime_bg_clouds[SLIME_BG_TILE_H][SLIME_BG_TILE_W + 1];
extern const char g_slime_bg_clouds_sunset[SLIME_BG_TILE_H][SLIME_BG_TILE_W + 1];
extern const char g_slime_bg_clouds_night[SLIME_BG_TILE_H][SLIME_BG_TILE_W + 1];
extern const char g_slime_bg_hills[SLIME_BG_TILE_H][SLIME_BG_TILE_W + 1];
extern const char g_slime_bg_hills_sunset[SLIME_BG_TILE_H][SLIME_BG_TILE_W + 1];
extern const char g_slime_bg_hills_night[SLIME_BG_TILE_H][SLIME_BG_TILE_W + 1];
extern const char g_slime_bg_hills_rain[SLIME_BG_TILE_H][SLIME_BG_TILE_W + 1];
extern const char g_slime_bg_grass[SLIME_BG_TILE_H][SLIME_BG_TILE_W + 1];
extern const char g_slime_bg_grass_flower[SLIME_BG_TILE_H][SLIME_BG_TILE_W + 1];
extern const char g_slime_bg_grass_night[SLIME_BG_TILE_H][SLIME_BG_TILE_W + 1];
extern const char g_slime_bg_grass_rain[SLIME_BG_TILE_H][SLIME_BG_TILE_W + 1];

extern const slime_anim_sequence_t g_slime_seq_idle;
extern const slime_anim_sequence_t g_slime_seq_walk;
extern const slime_anim_sequence_t g_slime_seq_play;
extern const slime_anim_sequence_t g_slime_seq_feed;
extern const slime_anim_sequence_t g_slime_seq_clean;
extern const slime_anim_sequence_t g_slime_seq_cure;
extern const slime_anim_sequence_t g_slime_seq_sleep;
extern const slime_anim_sequence_t g_slime_seq_sick;

#endif
