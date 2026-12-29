/**
 * @file mp3_duration_cache.c
 * @brief MP3 时长缓存和优化获取模块（轻量版）
 *
 * 优化策略：
 * 1. ID3v2 标签解析（最快，精准）
 * 2. 完整解码获取时长（精准）
 * 3. 内存缓存（轻量，避免重复计算）
 *
 * 特点：
 * - 不使用长期运行的异步任务
 * - 不使用队列
 * - 最小化内存占用
 */

#include "mp3_duration_cache.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "mp3_file.h"
#include <stdio.h>
#include <string.h>

#define TAG "mp3_duration"

// 轻量级配置
#define CACHE_SIZE 50
#define MAX_FILE_PATH_LEN 192

// 轻量级缓存结构
typedef struct {
  char file_path[MAX_FILE_PATH_LEN];
  double duration_ms;
  mp3_duration_method_t method;
  bool is_valid;
} cache_entry_t;

// 全局变量（极简）
static cache_entry_t *cache = NULL;
static SemaphoreHandle_t cache_mutex = NULL;
static bool is_initialized = false;

// ID3v2 标签定义
#define ID3V2_HEADER_SIZE 10

// ============================================================================
// ID3v2 标签解析（精准时长）
// ============================================================================

/**
 * @brief 从 ID3v2 标签解析时长（轻量版）
 */
static double parse_id3v2_duration(const char *filename) {
  FILE *file = fopen(filename, "rb");
  if (!file) {
    return -1.0;
  }

  uint8_t header[ID3V2_HEADER_SIZE];
  if (fread(header, 1, ID3V2_HEADER_SIZE, file) != ID3V2_HEADER_SIZE) {
    fclose(file);
    return -1.0;
  }

  if (header[0] != 'I' || header[1] != 'D' || header[2] != '3') {
    fclose(file);
    return -1.0;
  }

  uint32_t tag_size = ((header[6] & 0x7F) << 21) | ((header[7] & 0x7F) << 14) |
                      ((header[8] & 0x7F) << 7) | (header[9] & 0x7F);
  tag_size += ID3V2_HEADER_SIZE;

  fseek(file, ID3V2_HEADER_SIZE, SEEK_SET);

  uint32_t bytes_read = 0;
  uint8_t frame_header[10];

  while (bytes_read < tag_size - ID3V2_HEADER_SIZE) {
    if (fread(frame_header, 1, 10, file) != 10) {
      break;
    }

    bytes_read += 10;

    if (frame_header[0] == 'T' && frame_header[1] == 'L' &&
        frame_header[2] == 'E' && frame_header[3] == 'N') {

      uint32_t frame_size =
          ((frame_header[4] & 0x7F) << 24) | ((frame_header[5] & 0x7F) << 16) |
          ((frame_header[6] & 0x7F) << 8) | (frame_header[7] & 0x7F);

      if (frame_size > 0 && frame_size < 32) {
        fseek(file, 1, SEEK_CUR);
        bytes_read++;

        char duration_str[32];
        size_t read_size = frame_size - 1;
        if (read_size < sizeof(duration_str) &&
            fread(duration_str, 1, read_size, file) == read_size) {
          duration_str[read_size] = '\0';
          fclose(file);

          double duration = atof(duration_str);
          if (duration > 0) {
            ESP_LOGD(TAG, "ID3v2 TLEN: %.0f ms from %s", duration, filename);
            return duration;
          }
        }
      }
      break;
    }

    uint32_t frame_size =
        ((frame_header[4] & 0x7F) << 24) | ((frame_header[5] & 0x7F) << 16) |
        ((frame_header[6] & 0x7F) << 8) | (frame_header[7] & 0x7F);

    if (frame_size > 0) {
      fseek(file, frame_size, SEEK_CUR);
      bytes_read += frame_size;
    }
  }

  fclose(file);
  return -1.0;
}

// ============================================================================
// 完整解码获取时长（精准）
// ============================================================================

/**
 * @brief 通过完整解码获取精准时长（调用现有函数）
 */
static double parse_full_duration(const char *filename) {
  double duration = mp3_file_calculate_duration(filename);
  if (duration > 0) {
    ESP_LOGD(TAG, "Full parse: %.2f s from %s", duration, filename);
    return duration * 1000.0;
  }
  return -1.0;
}

// ============================================================================
// 轻量级缓存管理
// ============================================================================

static int cache_find_index(const char *file_path) {
  for (int i = 0; i < CACHE_SIZE; i++) {
    if (cache[i].is_valid && strcmp(cache[i].file_path, file_path) == 0) {
      return i;
    }
  }
  return -1;
}

static int cache_find_empty_slot(void) {
  for (int i = 0; i < CACHE_SIZE; i++) {
    if (!cache[i].is_valid) {
      return i;
    }
  }
  return 0;
}

static void cache_store(const char *file_path, double duration_ms,
                        mp3_duration_method_t method) {
  xSemaphoreTake(cache_mutex, portMAX_DELAY);

  int index = cache_find_index(file_path);
  if (index < 0) {
    index = cache_find_empty_slot();
  }

  if (index >= 0) {
    strncpy(cache[index].file_path, file_path, MAX_FILE_PATH_LEN - 1);
    cache[index].file_path[MAX_FILE_PATH_LEN - 1] = '\0';
    cache[index].duration_ms = duration_ms;
    cache[index].method = method;
    cache[index].is_valid = true;
  }

  xSemaphoreGive(cache_mutex);
}

static int cache_read(const char *file_path, double *duration_ms,
                      mp3_duration_method_t *method) {
  xSemaphoreTake(cache_mutex, portMAX_DELAY);

  int index = cache_find_index(file_path);
  if (index >= 0) {
    *duration_ms = cache[index].duration_ms;
    if (method) {
      *method = cache[index].method;
    }
    xSemaphoreGive(cache_mutex);
    ESP_LOGD(TAG, "Cache hit: %s (%.0f ms)", file_path, *duration_ms);
    return 0;
  }

  xSemaphoreGive(cache_mutex);
  return -1;
}

// ============================================================================
// 公共接口实现（极简）
// ============================================================================

int mp3_duration_cache_init(void) {
  if (is_initialized) {
    return 0;
  }

  cache = (cache_entry_t *)malloc(CACHE_SIZE * sizeof(cache_entry_t));
  memset(cache, 0, sizeof(cache));

  cache_mutex = xSemaphoreCreateMutex();
  if (!cache_mutex) {
    ESP_LOGE(TAG, "Failed to create mutex");
    return -1;
  }

  is_initialized = true;
  ESP_LOGI(TAG, "Initialized (cache: %d slots, ~%d bytes)", CACHE_SIZE,
           sizeof(cache) + sizeof(cache_mutex));
  return 0;
}

void mp3_duration_cache_deinit(void) {
  if (!is_initialized) {
    return;
  }

  if (cache_mutex) {
    vSemaphoreDelete(cache_mutex);
    cache_mutex = NULL;
  }

  free(cache);
  cache = NULL;
  is_initialized = false;
  ESP_LOGI(TAG, "Deinitialized");
}

int mp3_duration_get(const char *file_path, mp3_duration_info_t *info) {
  if (!is_initialized || !file_path || !info) {
    return -1;
  }

  info->file_path = file_path;
  info->is_valid = false;
  info->duration_ms = 0;
  info->method = MP3_DURATION_METHOD_UNKNOWN;

  double duration_ms;
  mp3_duration_method_t method = MP3_DURATION_METHOD_UNKNOWN;

  // 1. 检查缓存
  if (cache_read(file_path, &duration_ms, &method) == 0) {
    info->duration_ms = duration_ms;
    info->method = MP3_DURATION_METHOD_CACHE;
    info->is_valid = true;
    return 0;
  }

  // 2. ID3v2 标签解析
  duration_ms = parse_id3v2_duration(file_path);
  if (duration_ms > 0) {
    method = MP3_DURATION_METHOD_ID3_TAG;
    cache_store(file_path, duration_ms, method);
    info->duration_ms = duration_ms;
    info->method = method;
    info->is_valid = true;
    ESP_LOGI(TAG, "Duration (ID3v2): %s -> %.0f ms", file_path, duration_ms);
    return 0;
  }

  // 3. 完整解码
  duration_ms = parse_full_duration(file_path);
  if (duration_ms > 0) {
    method = MP3_DURATION_METHOD_FULL_PARSE;
    cache_store(file_path, duration_ms, method);
    info->duration_ms = duration_ms;
    info->method = method;
    info->is_valid = true;
    ESP_LOGI(TAG, "Duration (Full parse): %s -> %.0f ms", file_path,
             duration_ms);
    return 0;
  }

  ESP_LOGE(TAG, "Failed to get duration: %s", file_path);
  return -1;
}

void mp3_duration_cache_clear(void) {
  if (!is_initialized || !cache_mutex) {
    return;
  }

  xSemaphoreTake(cache_mutex, portMAX_DELAY);
  memset(cache, 0, sizeof(cache));
  xSemaphoreGive(cache_mutex);

  ESP_LOGI(TAG, "Cache cleared");
}

int mp3_duration_get_stats(int *cache_count) {
  if (!is_initialized || !cache_mutex || !cache_count) {
    return -1;
  }

  xSemaphoreTake(cache_mutex, portMAX_DELAY);

  int count = 0;
  for (int i = 0; i < CACHE_SIZE; i++) {
    if (cache[i].is_valid) {
      count++;
    }
  }

  *cache_count = count;
  xSemaphoreGive(cache_mutex);

  return 0;
}
