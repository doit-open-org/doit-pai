#include "mp3_player.h"
#include "mp3_file.h"
#include "mp3_duration_cache.h"
#include "FreeRTOSConfig.h"
#include "esp_audio_simple_dec.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/projdefs.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "esp_gmf_alc.h"
#include "esp_gmf_element.h"
#include "esp_gmf_pipeline.h"
#include "esp_gmf_pool.h"
#include "../components/vb6824/vb6824.h"
#include "esp_audio_simple_player.h"
#include "esp_audio_simple_player_advance.h"
#include "esp_codec_dev.h"
#include "esp_gmf_io.h"
#include "esp_gmf_io_embed_flash.h"
#include <stdlib.h>
#include <string.h>

// 前向声明（轻量版时长缓存函数）
extern int mp3_duration_cache_init(void);
extern void mp3_duration_cache_deinit(void);
extern int mp3_duration_get(const char* file_path, mp3_duration_info_t* info);
extern void mp3_duration_cache_clear(void);
extern int mp3_duration_get_stats(int* cache_count);

#define TAG "mp3_player"

#define PLAYER_TASK_PRIORITY 5
#define PLAYER_TASK_CORE 1
#define PLAYER_TASK_STACK 4096
#define PLAYER_TASK_STACK_IN_EXT 1
#define FILE_PROTOCOL_PREFIX "file:/"
#define FILE_PROTOCOL_PREFIX_LEN 6
#define PLAYER_MUTEX_TIMEOUT_MS 6000

typedef enum {
  PLAYER_EVENT_STATE,
  PLAYER_EVENT_MUSIC_INFO
} player_event_type_t;

static esp_asp_handle_t player_handle = NULL;
static esp_asp_state_t player_state;
static esp_asp_music_info_t music_info;
static mp3_player_output_cb_t g_output_cb = NULL;
static SemaphoreHandle_t player_mutex = NULL;
static int g_play_size = 0;
static double g_duration = 0;
static portMUX_TYPE state_spinlock = portMUX_INITIALIZER_UNLOCKED;

static int player_event_callback(esp_asp_event_pkt_t *event, void *ctx) {
  if (event->type == ESP_ASP_EVENT_TYPE_MUSIC_INFO) {
    esp_asp_music_info_t info = {0};
    memcpy(&info, event->payload, event->payload_size);
    ESP_LOGI(TAG, "Music info - rate:%d, channels:%d, bits:%d",
             info.sample_rate, info.channels, info.bits);
  } else if (event->type == ESP_ASP_EVENT_TYPE_STATE) {
    esp_asp_state_t st = 0;
    memcpy(&st, event->payload, event->payload_size);

    portENTER_CRITICAL(&state_spinlock);
    player_state = st;
    portEXIT_CRITICAL(&state_spinlock);

    ESP_LOGD(TAG, "State: %d (%s)", st,
             esp_audio_simple_player_state_to_str(st));
    if (ctx &&
        (st == ESP_ASP_STATE_STOPPED ||
         st == ESP_ASP_STATE_FINISHED ||
         st == ESP_ASP_STATE_ERROR)) {
      xSemaphoreGive((SemaphoreHandle_t)ctx);
    }
  }
  return 0;
}

static int output_callback(uint8_t *data, int data_size, void *ctx) {
  if (g_output_cb) {
    g_output_cb(data, data_size, ctx);
  }
  g_play_size += data_size;
  return 0;
}

static bool take_player_mutex(void) {
  if (player_mutex == NULL) {
    return false;
  }
  return xSemaphoreTake(player_mutex, pdMS_TO_TICKS(PLAYER_MUTEX_TIMEOUT_MS)) == pdTRUE;
}

static void give_player_mutex(void) {
  if (player_mutex != NULL) {
    xSemaphoreGive(player_mutex);
  }
}

static void update_player_state(void) {
  if (player_handle != NULL) {
    esp_audio_simple_player_get_state(player_handle, &player_state);
  }
}

static esp_asp_state_t get_player_state_locked(void) {
  esp_asp_state_t state;
  portENTER_CRITICAL(&state_spinlock);
  state = player_state;
  portEXIT_CRITICAL(&state_spinlock);
  return state;
}

void mp3_player_init(mp3_player_output_cb_t output_cb_, void *output_cb_arg) {
  if (player_handle != NULL) {
    return;
  }

  g_output_cb = output_cb_;

  esp_asp_cfg_t cfg = {
    .in.cb = NULL,
    .in.user_ctx = NULL,
    .out.cb = (esp_asp_data_func)output_callback,
    .out.user_ctx = output_cb_arg,
    .task_prio = PLAYER_TASK_PRIORITY,
    .task_core = PLAYER_TASK_CORE,
    .task_stack = PLAYER_TASK_STACK,
    .task_stack_in_ext = PLAYER_TASK_STACK_IN_EXT
  };

  ESP_GMF_MEM_SHOW(TAG);
  esp_audio_simple_player_new(&cfg, &player_handle);
  esp_audio_simple_player_set_event(player_handle, player_event_callback, NULL);
  update_player_state();

  player_mutex = xSemaphoreCreateBinary();
  if (player_mutex != NULL) {
    xSemaphoreGive(player_mutex);
  }

  // 初始化时长缓存模块
  mp3_duration_cache_init();

  ESP_LOGI(TAG, "Initialized");
}

void mp3_player_play(const char *mp3_path, bool loop) {
  if (player_mutex == NULL) {
    ESP_LOGE(TAG, "Player not initialized");
    return;
  }

  g_play_size = 0;

  if (mp3_player_is_playing() || mp3_player_is_paused()) {
    mp3_player_stop();
  }

  // 同步获取时长（优化版）
  if (strncmp(mp3_path, FILE_PROTOCOL_PREFIX, FILE_PROTOCOL_PREFIX_LEN) == 0) {
    const char* file_path = mp3_path + FILE_PROTOCOL_PREFIX_LEN;
    mp3_duration_info_t info;
    if (mp3_duration_get(file_path, &info) == 0) {
      g_duration = info.duration_ms / 1000.0;  // 转换为秒
      ESP_LOGI(TAG, "Duration: %.2f seconds (method: %d)", g_duration, info.method);
    } else {
      ESP_LOGW(TAG, "Duration calculation failed");
      g_duration = 0;
    }
  }

  if (take_player_mutex()) {
    esp_audio_simple_player_run(player_handle, mp3_path, &music_info);
    give_player_mutex();
  }

  ESP_LOGI(TAG, "Playing: %s (loop: %d)", mp3_path, loop);
}

void mp3_player_pause(void) {
  if (player_mutex == NULL) {
    return;
  }

  if (!mp3_player_is_paused()) {
    if (take_player_mutex()) {
      esp_audio_simple_player_pause(player_handle);
      give_player_mutex();
      ESP_LOGD(TAG, "Paused");
    }
  }
}

void mp3_player_stop(void) {
  if (player_mutex == NULL) {
    return;
  }

  g_play_size = 0;

  esp_asp_state_t state = get_player_state_locked();
  bool is_active = (state == ESP_ASP_STATE_RUNNING || state == ESP_ASP_STATE_PAUSED);

  if (is_active && take_player_mutex()) {
    esp_audio_simple_player_stop(player_handle);
    give_player_mutex();
    ESP_LOGD(TAG, "Stopped");
  }
}

void mp3_player_resume(void) {
  if (player_mutex == NULL) {
    return;
  }

  if (mp3_player_is_paused()) {
    if (take_player_mutex()) {
      esp_audio_simple_player_resume(player_handle);
      give_player_mutex();
      ESP_LOGD(TAG, "Resumed");
    }
  }
}

bool mp3_player_is_playing(void) {
  if (player_mutex == NULL) {
    return false;
  }

  esp_asp_state_t state = get_player_state_locked();
  return state == ESP_ASP_STATE_RUNNING;
}

bool mp3_player_is_paused(void) {
  if (player_mutex == NULL) {
    return false;
  }

  esp_asp_state_t state = get_player_state_locked();
  return state == ESP_ASP_STATE_PAUSED;
}

bool mp3_player_is_stopped(void) {
  if (player_mutex == NULL) {
    return false;
  }

  esp_asp_state_t state = get_player_state_locked();
  return state == ESP_ASP_STATE_STOPPED;
}

bool mp3_player_is_finished(void) {
  if (player_mutex == NULL) {
    return false;
  }

  esp_asp_state_t state = get_player_state_locked();
  return state == ESP_ASP_STATE_FINISHED;
}

unsigned int mp3_player_get_duration(void) {
  return (unsigned int)g_duration;
}

unsigned int mp3_player_get_position(void) {
  int sample_rate = CONFIG_AUDIO_SIMPLE_PLAYER_RESAMPLE_DEST_RATE;
  int bytes_per_sample = 0;

#ifdef CONFIG_AUDIO_SIMPLE_PLAYER_BIT_CVT_DEST_16BIT
  bytes_per_sample = 2;
#endif
#ifdef CONFIG_AUDIO_SIMPLE_PLAYER_BIT_CVT_DEST_24BIT
  bytes_per_sample = 3;
#endif
#ifdef CONFIG_AUDIO_SIMPLE_PLAYER_BIT_CVT_DEST_32BIT
  bytes_per_sample = 4;
#endif

  if (bytes_per_sample == 0 || sample_rate == 0) {
    return 0;
  }

  int bytes_rate = sample_rate * bytes_per_sample;
  float play_time = (float)g_play_size / bytes_rate;

  return (unsigned int)play_time;
}

void mp3_player_set_position(unsigned int position) {
  ESP_LOGW(TAG, "Set position not implemented: %u", position);
}

void mp3_player_deinit(void) {
  if (player_mutex == NULL) {
    return;
  }

  esp_audio_simple_player_stop(player_handle);

  if (take_player_mutex()) {
    esp_audio_simple_player_destroy(player_handle);
    player_handle = NULL;
    give_player_mutex();
  }

  vSemaphoreDelete(player_mutex);
  player_mutex = NULL;

  // 反初始化时长缓存模块
  mp3_duration_cache_deinit();

  ESP_LOGI(TAG, "Deinitialized");
}
