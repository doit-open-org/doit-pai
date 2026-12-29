#ifndef __MP3_FILE_H__
#define __MP3_FILE_H__

#include <stdint.h>

#define MP3_SYNC_MASK 0xFFE00000
#define MP3_SYNC_VALUE 0xFFE00000
#define ID3V2_HEADER_SIZE 10
#define ID3V2_MAX_FRAMES_TO_ANALYZE 1000
#define MP3_FRAME_HEADER_SIZE 4
#define MPEG_VERSION_1 3
#define MPEG_VERSION_2 2
#define MPEG_VERSION_2_5 0
#define LAYER_3 1

typedef struct {
  uint32_t sync;
  uint8_t version;
  uint8_t layer;
  uint8_t bitrate;
  uint8_t sample_rate;
  uint8_t padding;
  uint8_t channel;
} mp3_frame_header_t;

double mp3_file_calculate_duration(const char *filename);

#endif
