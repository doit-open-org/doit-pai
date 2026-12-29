#include "mp3_file.h"
#include "esp_log.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TAG "mp3_file"

static const int bitrate_table_mpeg1_layer3[] = {
    0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0};

static const int bitrate_table_mpeg2_layer3[] = {
    0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0};

static const int sample_rate_table[3][4] = {
    {44100, 48000, 32000, 0},
    {22050, 24000, 16000, 0},
    {11025, 12000, 8000, 0}
};

static int calculate_frame_length(int bitrate, int sample_rate, int padding) {
  if (sample_rate == 0) {
    return 0;
  }
  return (144 * bitrate * 1000 / sample_rate) + padding;
}

static int read_mp3_frame_header(FILE *file, mp3_frame_header_t *header) {
  uint8_t buffer[MP3_FRAME_HEADER_SIZE];
  size_t bytes_read = fread(buffer, 1, MP3_FRAME_HEADER_SIZE, file);

  if (bytes_read != MP3_FRAME_HEADER_SIZE) {
    return -1;
  }

  uint32_t sync =
      (buffer[0] << 24) | (buffer[1] << 16) | (buffer[2] << 8) | buffer[3];
  if ((sync & MP3_SYNC_MASK) != MP3_SYNC_VALUE) {
    return -1;
  }

  header->sync = sync;
  header->version = (buffer[1] >> 3) & 0x03;
  header->layer = (buffer[1] >> 1) & 0x03;
  header->bitrate = (buffer[2] >> 4) & 0x0F;
  header->sample_rate = (buffer[2] >> 2) & 0x03;
  header->padding = (buffer[2] >> 1) & 0x01;
  header->channel = (buffer[3] >> 6) & 0x03;

  return 0;
}

static long find_next_frame(FILE *file, long start_pos) {
  uint8_t buffer[3];
  long pos = start_pos;

  fseek(file, pos, SEEK_SET);

  while (1) {
    if (fread(buffer, 1, 3, file) != 3) {
      return -1;
    }

    if (buffer[0] == 0xFF && (buffer[1] & 0xE0) == 0xE0) {
      uint8_t fourth_byte;
      if (fread(&fourth_byte, 1, 1, file) == 1) {
        uint32_t sync = (buffer[0] << 24) | (buffer[1] << 16) |
                        (buffer[2] << 8) | fourth_byte;
        if ((sync & MP3_SYNC_MASK) == MP3_SYNC_VALUE) {
          return ftell(file) - MP3_FRAME_HEADER_SIZE;
        }
      }
    }

    pos++;
    fseek(file, pos, SEEK_SET);
  }

  return -1;
}

static long parse_id3v2_length(uint8_t *header) {
  long length = ((header[6] & 0x7F) << 21) |
                ((header[7] & 0x7F) << 14) |
                ((header[8] & 0x7F) << 7) |
                (header[9] & 0x7F);
  return length + ID3V2_HEADER_SIZE;
}

static int get_bitrate(int version, int layer, int bitrate_index) {
  if (layer != LAYER_3) {
    return 0;
  }

  if (version == MPEG_VERSION_1) {
    return bitrate_table_mpeg1_layer3[bitrate_index];
  } else {
    return bitrate_table_mpeg2_layer3[bitrate_index];
  }
}

static int get_sample_rate(int version, int sample_rate_index) {
  if (version == MPEG_VERSION_1) {
    return sample_rate_table[0][sample_rate_index];
  } else if (version == MPEG_VERSION_2) {
    return sample_rate_table[1][sample_rate_index];
  } else if (version == MPEG_VERSION_2_5) {
    return sample_rate_table[2][sample_rate_index];
  }
  return 0;
}

static bool is_id3v2_header(uint8_t *header) {
  return (header[0] == 'I' && header[1] == 'D' && header[2] == '3');
}

double mp3_file_calculate_duration(const char *filename) {
  FILE *file = fopen(filename, "rb");
  if (!file) {
    ESP_LOGE(TAG, "Failed to open file: %s", filename);
    return -1;
  }

  uint8_t id3_header[ID3V2_HEADER_SIZE];
  long data_start = 0;

  if (fread(id3_header, 1, ID3V2_HEADER_SIZE, file) == ID3V2_HEADER_SIZE) {
    if (is_id3v2_header(id3_header)) {
      data_start = parse_id3v2_length(id3_header);
    }
  }

  fseek(file, data_start, SEEK_SET);

  long first_frame_pos = find_next_frame(file, data_start);
  if (first_frame_pos < 0) {
    fclose(file);
    ESP_LOGE(TAG, "No valid MP3 frame found");
    return -1;
  }

  fseek(file, 0, SEEK_END);
  long file_size = ftell(file);
  fseek(file, first_frame_pos, SEEK_SET);

  double total_duration = 0.0;
  long current_pos = first_frame_pos;
  int frame_count = 0;
  int avg_bitrate = 0;
  long total_bitrate = 0;

  while (current_pos < file_size - MP3_FRAME_HEADER_SIZE) {
    mp3_frame_header_t header;

    fseek(file, current_pos, SEEK_SET);

    if (read_mp3_frame_header(file, &header) < 0) {
      current_pos = find_next_frame(file, current_pos + 1);
      if (current_pos < 0) {
        break;
      }
      continue;
    }

    if (header.layer == LAYER_3) {
      int bitrate = get_bitrate(header.version, header.layer, header.bitrate);
      int sample_rate = get_sample_rate(header.version, header.sample_rate);

      if (bitrate > 0 && sample_rate > 0) {
        int frame_length =
            calculate_frame_length(bitrate, sample_rate, header.padding);

        double frame_duration = (double)frame_length * 8.0 / (bitrate * 1000.0);

        total_duration += frame_duration;
        total_bitrate += bitrate;
        frame_count++;

        current_pos += frame_length;
      } else {
        current_pos += MP3_FRAME_HEADER_SIZE;
      }
    } else {
      current_pos += MP3_FRAME_HEADER_SIZE;
    }

    if (frame_count >= ID3V2_MAX_FRAMES_TO_ANALYZE) {
      break;
    }
  }

  fclose(file);

  if (frame_count == 0) {
    ESP_LOGE(TAG, "No valid MP3 data found");
    return -1;
  }

  avg_bitrate = total_bitrate / frame_count;

  if (avg_bitrate > 0) {
    long audio_data_size = file_size - data_start;
    total_duration = (double)audio_data_size * 8.0 / (avg_bitrate * 1000.0);
  }

  return total_duration;
}
