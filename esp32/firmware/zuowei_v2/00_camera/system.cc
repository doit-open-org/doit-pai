
#include <font_emoji.h>
#include <stdbool.h>
#include <stdio.h>
#include <string>
#include <time.h>

#include <cstddef>

#include "application.h"
#include "assets/lang_config.h"
#include "board.h"
#include "cJSON.h"
#include "codecs/vb6824_audio_codec.h"
#include "device_state.h"
#include "draw/lv_image_dsc.h"
#include "dual_network_board.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_lv_adapter.h"
#include "font_awesome.h"
#include "freertos/idf_additions.h"
#include "freertos/projdefs.h"
#include "iccid_utils.h"
#include "lvgl_theme.h"
#include "mp3_player.h"
#include "nvs_flash.h"
#include "widgets/image/lv_image.h"
#include "zuowei_s3_board.h"
#include "zw_music_player.h"
#include "zw_sdcard.h"
#include "zw_usb_msc_controller.hpp"
#include <esp_app_desc.h>

extern "C" {
#include "app/page/ai_chat_floating/ai_chat_floating.h"
#include "app/page/page.h"
#include "app/page/toast/toast.h"
#include "app/system.h"
}

static bool is_initialized = false;
extern "C" bool is_board_initialized;
// extern "C" bool is_board_lcd_initialized;
static bool is_system_take_photo_running = false;
static Settings *settings = nullptr;
static char str_buffer[256] = {};

#define TAG "system"

// 获取设备类型
system_device_type_t system_get_device_type() {
#ifdef CONFIG_ENABLE_KEY_LEFT_RIGHT
  return SYSTEM_DEVICE_TYPE_CAM_1;
#else
  return SYSTEM_DEVICE_TYPE_GEN_5;
#endif
}

// 数据持久化, 获取preference的int值
int system_get_preference_int(const char *key, int default_value) {
  if (settings == nullptr) {
    settings = new Settings("page_settings", true);
  }
  return settings->GetInt(key, default_value);
}
// 数据持久化, 设置preference的int值
int system_set_preference_int(const char *key, int value) {
  if (settings == nullptr) {
    settings = new Settings("page_settings", true);
  }
  settings->SetInt(key, value);
  return 0;
}
// 数据持久化, 获取preference的字符串
const char *system_get_preference_str(const char *key,
                                      const char *default_value) {
  if (settings == nullptr) {
    settings = new Settings("page_settings", true);
  }
  strncpy(str_buffer, settings->GetString(key, default_value).c_str(),
          sizeof(str_buffer) - 1);
  str_buffer[sizeof(str_buffer) - 1] = '\0';
  return str_buffer;
}
// 数据持久化, 设置preference的字符串
int system_set_preference_str(const char *key, const char *value) {
  if (settings == nullptr) {
    settings = new Settings("page_settings", true);
  }
  settings->SetString(key, value);
  return 0;
}
// 数据持久化, 获取preference的bool值
bool system_get_preference_bool(const char *key, bool default_value) {
  if (settings == nullptr) {
    settings = new Settings("page_settings", true);
  }
  return settings->GetBool(key, default_value);
}
// 数据持久化, 获取preference的bool值
int system_set_preference_bool(const char *key, bool value) {
  if (settings == nullptr) {
    settings = new Settings("page_settings", true);
  }
  settings->SetBool(key, value);
  return 0;
}

// 重启系统
void system_reboot() {
  xTaskCreate(
      [](void *arg) {
        Application::GetInstance().Reboot();
        vTaskDelete(NULL);
      },
      "reboot", 1024 * 2, NULL, 1, NULL);
}

// 获取wifi开/关状态
bool system_get_wifi_onoff() {
  if (is_board_initialized == false) {
    return false;
  }
  auto network_type =
      ((DualNetworkBoard &)Board::GetInstance()).GetNetworkType();
  if (network_type != NetworkType::WIFI) {
    return false;
  }
  return true;
}

// 获取wifi强度等级,0,1,2,3共4个等级
int system_get_wifi_signal_level() {
  if (is_board_initialized == false) {
    return 0;
  }
  auto network_icon =
      ((DualNetworkBoard &)Board::GetInstance()).GetNetworkStateIcon();
  if (strcmp(network_icon, FONT_AWESOME_WIFI) == 0) {
    return 3;
  } else if (strcmp(network_icon, FONT_AWESOME_WIFI_FAIR) == 0) {
    return 2;
  } else if (strcmp(network_icon, FONT_AWESOME_WIFI_WEAK) == 0) {
    return 1;
  } else if (strcmp(network_icon, FONT_AWESOME_WIFI_SLASH) == 0) {
    return 0;
  }
  return 0;
}

// 是否支持4g，如果为false，则只支持wifi
bool system_is_4g_supported() {
#ifdef CONFIG_DISABEL_4G_MODE
  return false;
#else
  return true;
#endif
}

// 获取4g开/关状态
bool system_get_4g_onoff() {
  const char *current_page = page_get_current_name();
  if (is_board_initialized == false &&
      (current_page == NULL || strcmp(current_page, "test_mode") != 0)) {
    return false;
  }
  auto network_type =
      ((DualNetworkBoard &)Board::GetInstance()).GetNetworkType();
  if (network_type != NetworkType::ML307) {
    return false;
  }
  return true;
}

// 获取4g强度等级,0,1,2,3共4个等级
int system_get_4g_signal_level() {
  static int signal_level = 0;
  const char *current_page = page_get_current_name();
  if (is_board_initialized == false &&
      (current_page == NULL || strcmp(current_page, "test_mode") != 0)) {
    return -1;
  }
  // 升级和在线音乐播放都需要持续http
  // read，读取4g信号可能会打断，所以直接返回一个之前的信号等级
  if (Application::GetInstance().GetIsUpgrading()) {
    return signal_level;
  }
  auto network_icon =
      ((DualNetworkBoard &)Board::GetInstance()).GetNetworkStateIcon();
  if (strcmp(network_icon, FONT_AWESOME_SIGNAL_WEAK) == 0) {
    signal_level = 1;
  } else if (strcmp(network_icon, FONT_AWESOME_SIGNAL_FAIR) == 0) {
    signal_level = 2;
  } else if (strcmp(network_icon, FONT_AWESOME_SIGNAL_GOOD) == 0) {
    signal_level = 3;
  } else if (strcmp(network_icon, FONT_AWESOME_SIGNAL_STRONG) == 0) {
    signal_level = 4;
  } else if (strcmp(network_icon, FONT_AWESOME_SIGNAL) == 0) {
    signal_level = 4;
  } else if (strcmp(network_icon, FONT_AWESOME_SIGNAL_OFF) == 0) {
    signal_level = -1;
  }
  return signal_level;
}

// 获取bluetooth开关状态
bool system_get_bluetooth_onoff() { return true; }

// 获取bluetooth连接状态，1代表已连接，0代表未连接，-1代表连接中
int system_get_bluetooth_status() { return 0; }

static struct tm _get_current_time() {
  time_t rawtime;
  struct tm timeinfo;
  time(&rawtime);
#ifndef _WIN32
  localtime_r(&rawtime, &timeinfo);
#else
  localtime_s(&timeinfo, &rawtime);
#endif
  return timeinfo;
}

// 获取当前24小时系统时间（小时）
int system_get_time_hour() {
  struct tm time_info = _get_current_time();
  return time_info.tm_hour;
}

// 获取当前24小时系统时间（分钟）
int system_get_time_minute() {
  struct tm time_info = _get_current_time();
  return time_info.tm_min;
}

// 获取是否以连接/配对
bool system_get_is_connected() { return true; }

// 恢复出厂设置
bool system_factory_reset() {
  xTaskCreate(
      [](void *arg) {
        if (system_is_camera_open()) {
          system_close_camera();
        }
        if (Display::LockLvgl()) {
          Display::OpenToast(INT32_MAX, Lang::Strings::FACTORY_RESETTING);
          Display::UnlockLvgl();
        }
        vTaskDelay(pdMS_TO_TICKS(500));
        if (Display::LockLvgl()) {
          Display::OpenToast(INT32_MAX, Lang::Strings::CLEARING_SYSTEM_DATA);
          Display::UnlockLvgl();
        }
        vTaskDelay(pdMS_TO_TICKS(500));
        nvs_flash_deinit();
        esp_err_t err = nvs_flash_erase();
        if (err != ESP_OK) {
          ESP_LOGE(TAG, "NVS擦除失败: %s", esp_err_to_name(err));
          if (Display::LockLvgl()) {
            Display::OpenToast(INT32_MAX,
                               Lang::Strings::CLEAR_SYSTEM_DATA_FAILED_REBOOTING);
            Display::UnlockLvgl();
          }
          system_reboot();
          vTaskDelete(NULL);
        }
        err = nvs_flash_init();
        if (err == ESP_ERR_NVS_NO_FREE_PAGES ||
            err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
          nvs_flash_erase();
          nvs_flash_init();
        }
        if (zw_sdcard_is_inserted()) {
          if (Display::LockLvgl()) {
            Display::OpenToast(INT32_MAX, Lang::Strings::FORMATTING_SD_CARD);
            Display::UnlockLvgl();
          }
          vTaskDelay(pdMS_TO_TICKS(500));
          bool success = zw_sdcard_format(); // 格式化SD卡
          if (Display::LockLvgl()) {
            if (success) {
              Display::OpenToast(INT32_MAX,
                                 Lang::Strings::SD_CARD_FORMAT_SUCCESS);
            } else {
              Display::OpenToast(INT32_MAX, Lang::Strings::SD_CARD_FORMAT_FAILED);
            }
            Display::UnlockLvgl();
          }
        }
        if (Display::LockLvgl()) {
          Display::OpenToast(INT32_MAX,
                             Lang::Strings::SYSTEM_RESET_DONE_REBOOTING);
          Display::UnlockLvgl();
        }
        vTaskDelay(pdMS_TO_TICKS(500));
        system_reboot();
        vTaskDelete(NULL);
      },
      "factory_reset", 1024 * 4, NULL, 20, NULL);
  return true;
}

// 蜂鸣器开始响
void system_beep_start() { printf("system beep started\n"); }

// 蜂鸣器关闭
void system_beep_stop() { printf("system beep stopped\n"); }

// 获取当前温度（摄氏度）
float system_get_current_temp_celsius() {
  // 模拟获取当前温度
  // 实际应用中可以通过传感器获取温度
  return 25.0; // 假设当前温度为25摄氏度
}

// 是否有电池
bool system_has_battery() {
  int level;
  bool charging;
  bool discharging;
  if (is_board_initialized == false) {
    return false;
  }
  return Board::GetInstance().GetBatteryLevel(level, charging, discharging);
}

// 是否正在充电
bool system_is_charging() {
  int level;
  bool charging;
  bool discharging;
  if (is_board_initialized == false) {
    return false;
  }
  Board::GetInstance().GetBatteryLevel(level, charging, discharging);
  return charging;
}

// 获取电量，0到100
int system_get_battery_level() {
  int level;
  bool charging;
  bool discharging;
  if (is_board_initialized == false) {
    return 0;
  }
  Board::GetInstance().GetBatteryLevel(level, charging, discharging);
  // ESP_LOGI(TAG, "battery level:%d", level);
  return level;
}

// 保存时间到nvs
void system_save_time_to_nvs() {}

// // 获取32大小的emoji字体
// const lv_font_t* system_get_emoji_font_32(){}

// 获取64大小的emoji字体
const lv_font_t *system_get_emoji_font_64() { return font_emoji_64_init(); }

LV_FONT_DECLARE(BUILTIN_TEXT_FONT);
LV_FONT_DECLARE(font_awesome_20_2);
LV_FONT_DECLARE(font_awesome_30_2);
LV_FONT_DECLARE(font_din2014_100_2_english);
// 获取系统字体
const lv_font_t *system_get_text_font() {
  if (is_board_initialized == false ||
      Application::GetInstance().GetIsAssetsUpgrading() == true) {
    ESP_LOGI(TAG, "system font normal");
    return &BUILTIN_TEXT_FONT;
  }
  // ESP_LOGI(TAG, "system font get");
  auto theme = Board::GetInstance().GetDisplay()->GetTheme();
  LvglTheme *lvgl_theme =
      LvglThemeManager::GetInstance().GetTheme(theme->name());
  // ESP_LOGI(TAG, "system font %p", lvgl_theme->text_font()->font());
  auto text_font = lvgl_theme->text_font();
  if (lvgl_theme == nullptr || text_font == nullptr) {
    return &BUILTIN_TEXT_FONT;
  }
  return text_font->font();
}
// 获取系统icon字体
const lv_font_t *system_get_icon_font() {
  if (is_board_initialized == false ||
      Application::GetInstance().GetIsAssetsUpgrading() == true) {
    return &font_awesome_20_2;
  }
  auto theme = Board::GetInstance().GetDisplay()->GetTheme();
  LvglTheme *lvgl_theme =
      LvglThemeManager::GetInstance().GetTheme(theme->name());
  auto icon_font = lvgl_theme->icon_font();
  if (lvgl_theme == nullptr || icon_font == nullptr) {
    return &font_awesome_20_2;
  }
  return icon_font->font();
}
// 获取大图标字体
const lv_font_t *system_get_icon_font_30() { return &font_awesome_30_2; }
// 获取大数字字体
const lv_font_t *system_get_large_number_font() {
  return &font_din2014_100_2_english;
}

// static SemaphoreHandle_t set_idle_semaphore = NULL;
void system_set_ai_chat_mode_idle() {
  // if (set_idle_semaphore == NULL) {
  //   set_idle_semaphore = xSemaphoreCreateBinary();
  // }
  // ESP_LOGE(TAG, "force set idle");
  // if (xSemaphoreTake(set_idle_semaphore, pdMS_TO_TICKS(2500)) != pdTRUE) {
  //   ESP_LOGW(TAG, "can't take set idle semaphore");
  //   return;
  // }
  // xTaskCreate(
  //     [](void *arg) {
  //       auto state = Application::GetInstance().GetDeviceState();
  //       if (state == kDeviceStateListening) {
  //         Application::GetInstance().ToggleChatState();
  //       } else if (state == kDeviceStateSpeaking) {
  //         Application::GetInstance().ToggleChatState();
  //         for (int i = 0; i < 80; i++) {
  //           if (Application::GetInstance().GetDeviceState() ==
  //                   kDeviceStateListening ||
  //               Application::GetInstance().GetDeviceState() ==
  //                   kDeviceStateIdle) {
  //             break;
  //           }
  //           vTaskDelay(pdMS_TO_TICKS(10));
  //           if (i == 79) {
  //             ESP_LOGW(TAG, "set listening timeout");
  //           }
  //         }
  //         Application::GetInstance().ToggleChatState();
  //       } else if (state != kDeviceStateIdle) {
  //         Application::GetInstance().ToggleChatState();
  //       }
  //       xSemaphoreGive(set_idle_semaphore);
  //       vTaskDelete(NULL);
  //     },
  //     "set_idle", 1024 * 3, NULL, 8, NULL);

  // for (int i = 0; i < 120; i++) {
  //   vTaskDelay(pdMS_TO_TICKS(10));
  //   if (Application::GetInstance().GetDeviceState() == kDeviceStateIdle) {
  //     return;
  //   }
  // }
  // ESP_LOGW(TAG, "set_idle timeout");

  // auto state = Application::GetInstance().GetDeviceState();
  // if (state == kDeviceStateListening) {
  //   Application::GetInstance().ToggleChatState();
  // } else if (state == kDeviceStateSpeaking) {
  //   Application::GetInstance().AbortSpeaking(kAbortReasonNone);
  //   Application::GetInstance().Close();
  //   Application::GetInstance().SetDeviceState(kDeviceStateIdle);
  // }

  auto state = Application::GetInstance().GetDeviceState();
  if (state == kDeviceStateListening) {
    Application::GetInstance().ToggleChatState();
  } else if (state == kDeviceStateSpeaking) {
    Application::GetInstance().SetDeviceState(kDeviceStateIdle);
    Application::GetInstance().Schedule(
        []() { Application::GetInstance().AbortSpeaking(kAbortReasonNone); });
    Application::GetInstance().Close();
  }
}

// 切换对话模式
void system_toggle_ai_chat_mode() {
  auto &app = Application::GetInstance();


  auto state = app.GetDeviceState();
  if (state == kDeviceStateConnecting) {
    // 连接中属于过渡态，忽略重复切换，避免误报“网络未连接”。
    ESP_LOGI(TAG, "Ignore toggle while connecting");
    return;
  }

  if (state != kDeviceStateIdle && state != kDeviceStateListening &&
      state != kDeviceStateSpeaking) {
    if (Display::LockLvgl()) {
      toast_open(1500, Lang::Strings::NETWORK_OR_DEVICE_NOT_READY);
      Display::UnlockLvgl();
    }
    return;
  }

  app.ToggleChatState();
}

// 设置对话模式
void system_set_ai_chat_state(ai_chat_state_t state) {
  switch (state) {
  case AI_CHAT_STATE_IDLE:
    Application::GetInstance().SetDeviceState(kDeviceStateIdle);
    break;
  case AI_CHAT_STATE_LISTENING:
    Application::GetInstance().SetDeviceState(kDeviceStateListening);
    break;
  case AI_CHAT_STATE_SPEAKING:
    Application::GetInstance().SetDeviceState(kDeviceStateSpeaking);
    break;
  case AI_CHAT_STATE_GAME_MODE:
    Application::GetInstance().SetDeviceState(kDeviceStateGameMode);
    break;
  case AI_CHAT_STATE_UNKONWN:
    Application::GetInstance().SetDeviceState(kDeviceStateIdle);
    break;
  }
}

// 获取当前对话模式
ai_chat_state_t system_get_ai_chat_state() {
  auto state = Application::GetInstance().GetDeviceState();
  switch (state) {
  case kDeviceStateIdle:
    return AI_CHAT_STATE_IDLE;
  case kDeviceStateListening:
    return AI_CHAT_STATE_LISTENING;
  case kDeviceStateSpeaking:
    return AI_CHAT_STATE_SPEAKING;
  case kDeviceStateGameMode:
    return AI_CHAT_STATE_GAME_MODE;
  default:
    return AI_CHAT_STATE_UNKONWN;
  }
}

// 获取音量
int system_get_volume() {
  return Board::GetInstance().GetAudioCodec()->output_volume();
}

// 设置音量
void system_set_volume(int vol) {
  Board::GetInstance().GetAudioCodec()->SetOutputVolume(vol);
}

// 检测sd卡是否存在
bool system_is_sd_inserted() { return zw_sdcard_is_inserted(); }

// 获取音乐当前播放的进度（播放的时长0到总时长）
int32_t system_music_get_progress() {
  return (int32_t)mp3_player_get_position();
}

// 获取音乐的总时长
int32_t system_music_get_time_length() {
  return (int32_t)mp3_player_get_duration();
}

// 播放下一首，返回下一首名字
const char *system_music_play_next() {
  ZwMusicPlayer::GetInstance().PlayNext();
  std::string name = ZwMusicPlayer::GetInstance().GetCurrentMusic();
  strncpy(str_buffer, name.c_str(), sizeof(str_buffer) - 1);
  str_buffer[sizeof(str_buffer) - 1] = '\0';
  return str_buffer;
}

// 播放上一首，返回上一首名字
const char *system_music_play_prev() {
  ZwMusicPlayer::GetInstance().PlayPrev();
  std::string name = ZwMusicPlayer::GetInstance().GetCurrentMusic();
  strncpy(str_buffer, name.c_str(), sizeof(str_buffer) - 1);
  str_buffer[sizeof(str_buffer) - 1] = '\0';
  return str_buffer;
}

// 播放，返回当前播放的名字
const char *system_music_play() {
  if (ZwMusicPlayer::GetInstance().GetCurrentMusic().empty()) {
    return Lang::Strings::NO_MUSIC;
  }
  ZwMusicPlayer::GetInstance().PlayByName(
      ZwMusicPlayer::GetInstance().GetCurrentMusic());
  std::string name = ZwMusicPlayer::GetInstance().GetCurrentMusic();
  strncpy(str_buffer, name.c_str(), sizeof(str_buffer) - 1);
  str_buffer[sizeof(str_buffer) - 1] = '\0';
  return str_buffer;
}

// 播放指定索引的音乐，返回音乐名字
const char *system_music_play_at_index(int index) {
  auto result = ZwMusicPlayer::GetInstance().PlayByIndex(index);
  std::string name = ZwMusicPlayer::GetInstance().GetCurrentMusic();
  strncpy(str_buffer, name.c_str(), sizeof(str_buffer) - 1);
  str_buffer[sizeof(str_buffer) - 1] = '\0';
  return str_buffer;
}

// 暂停播放，返回当前播放的名字
const char *system_music_pause() {
  ZwMusicPlayer::GetInstance().Pause();
  std::string name = ZwMusicPlayer::GetInstance().GetCurrentMusic();
  strncpy(str_buffer, name.c_str(), sizeof(str_buffer) - 1);
  str_buffer[sizeof(str_buffer) - 1] = '\0';
  return str_buffer;
}

// 继续播放，返回当前播放的名字
const char *system_music_resume() {
  ZwMusicPlayer::GetInstance().Resume();
  std::string name = ZwMusicPlayer::GetInstance().GetCurrentMusic();
  strncpy(str_buffer, name.c_str(), sizeof(str_buffer) - 1);
  str_buffer[sizeof(str_buffer) - 1] = '\0';
  return str_buffer;
}

// 获取当前音乐名字
const char *system_music_get_current_name() {
  std::string name = ZwMusicPlayer::GetInstance().GetCurrentMusic();
  strncpy(str_buffer, name.c_str(), sizeof(str_buffer) - 1);
  str_buffer[sizeof(str_buffer) - 1] = '\0';
  return str_buffer;
}

// 是否正在播放
bool system_music_is_playing() { return mp3_player_is_playing(); }

// 是否已暂停
bool system_music_is_paused() { return mp3_player_is_paused(); }

// 是否已停止
bool system_music_is_stopped() { return mp3_player_is_stopped(); }

const char *system_music_play_by_index(int index) {
  auto result = ZwMusicPlayer::GetInstance().PlayByIndex(index);
  std::string name = ZwMusicPlayer::GetInstance().GetCurrentMusic();
  strncpy(str_buffer, name.c_str(), sizeof(str_buffer) - 1);
  str_buffer[sizeof(str_buffer) - 1] = '\0';
  return str_buffer;
}
// if (strcmp(page_get_current_name(), "camera_chat") == 0 &&
//     Application::GetInstance().GetDeviceState() == kDeviceStateIdle) {
//   Application::GetInstance().ToggleChatState();
// }
// }

// 开启摄像头
void system_open_camera() {
  auto &board = ((CustomBoard &)(Board::GetInstance()));
  auto camera = board.GetZwCamera();
  camera->Open();
  // 如果不是预览画质的话，打开预览画质
  if (camera->GetCaptureSize() != camera->GetPreviewFramesize()) {
    camera->SwitchCaptureSize(ZwCameraCaptureSizePreview);
  }
}

// 关闭摄像头
void system_close_camera() {
  Application::GetInstance().GetAudioService().ResetDecoder();
  ((CustomBoard &)(Board::GetInstance())).GetZwCamera()->Stop();
}

void system_take_photo() {
  if (is_system_take_photo_running) {
    return;
  }
  is_system_take_photo_running = true;
  auto &board = static_cast<CustomBoard &>(Board::GetInstance());
  xTaskCreate(
      [](void *arg) {
        if (Display::LockLvgl()) {
          toast_open(2000, Lang::Strings::TAKING_PHOTO);
          Display::UnlockLvgl();
        }
        auto &board = static_cast<CustomBoard &>(Board::GetInstance());
        auto camera = board.GetZwCamera();
        while (xSemaphoreTake(board.GetTakePhotoMutex(), pdMS_TO_TICKS(20)) !=
               pdTRUE) {
          ESP_LOGI(TAG, "take_photo: waiting for take photo mutex");
          vTaskDelay(pdMS_TO_TICKS(10));
        }
        ESP_LOGI(TAG, "take_photo: got take photo mutex");
        camera->Update();
        bool save_success = false;

        // 启动保存到SD卡任务
        bool sdcard_inserted = zw_sdcard_is_inserted();
        if (sdcard_inserted) {
          auto board = static_cast<CustomBoard *>(&Board::GetInstance());
          auto camera = board->GetZwCamera();
          ESP_LOGI(TAG, "high quality framesize:%d, preview framesize:%d",
                   (int)camera->GetHighQualityFramesize(),
                   (int)camera->GetPreviewFramesize());

          // 只有高画质和预览画质不一样时才切换
          if (camera->GetHighQualityFramesize() !=
              camera->GetPreviewFramesize()) {
            int try_cout = 0;
            while (camera->SwitchCaptureSize(ZwCameraCaptureSizeHighQuality) ==
                   false) {
              try_cout++;
              vTaskDelay(pdMS_TO_TICKS(50));
              if (camera->GetIsStart() == false) {
                ESP_LOGI(TAG, "camera is stopped, restarting...0");
                camera->Open();
              }
              if (try_cout > 20) {
                ESP_LOGE(TAG, "camera switch to high quality failed "
                              "after 20 tries");
                break;
              }
            }
            try_cout = 0;
            while (camera->Update() == false) {
              try_cout++;
              vTaskDelay(pdMS_TO_TICKS(50));
              if (camera->GetIsStart() == false) {
                ESP_LOGI(TAG, "camera is stopped, restarting...1");
                camera->Open();
              }
              if (try_cout > 20) {
                ESP_LOGE(TAG, "camera update failed after 20 tries");
                break;
              }
            }
          }
          // 高清照保存到sd卡
          if (camera->SaveToSdCard()) {
            if (Display::LockLvgl(8000)) {
              toast_open(4000, Lang::Strings::IMAGE_SAVE_DONE);
              Display::UnlockLvgl();
            }
          } else {
            ESP_LOGE(TAG, "save to sdcard err");
          }
          // 只有高画质和预览画质不一样时才切换
          if (camera->GetHighQualityFramesize() !=
              camera->GetPreviewFramesize()) {
            int try_cout = 0;
            while (camera->SwitchCaptureSize(ZwCameraCaptureSizePreview) ==
                   false) {
              try_cout++;
              vTaskDelay(pdMS_TO_TICKS(50));
              if (camera->GetIsStart() == false) {
                camera->Open();
              }
              if (try_cout > 20) {
                ESP_LOGE(TAG, "camera switch to preview failed after 20 tries");
                break;
              }
            }
            auto current_page = page_get_current_name();
            if ((strcmp(current_page, "camera") == 0 &&
                 ai_chat_floating_is_open()) ||
                (strcmp(current_page, "camera") != 0) ||
                (strcmp(current_page, "camera_chat") != 0)) {
              if (camera->GetIsStart() == true) {
                camera->Stop();
              }
            }
          }
        }
        //  else {
        //   if (lvgl_port_lock(4000)) {
        //     toast_open(2000, "sd卡未插入");
        //     Display::UnlockLvgl();
        //   }
        // }
        if (Application::GetInstance().GetDeviceState() == kDeviceStateIdle) {
          system_toggle_ai_chat_mode();
        }

        xSemaphoreGive(board.GetTakePhotoMutex());
        ESP_LOGI(TAG, "take_photo: released take photo mutex");
        is_system_take_photo_running = false;
        vTaskDelete(NULL);
      },
      "take_photo", 1024 * 6, NULL, 5, NULL);
}

// void system_update_camera_frame() {
//   auto board = (CustomBoard *)&Board::GetInstance();
//   board->GetZwCamera()->Update();
//   lv_obj_t *image = NULL;
//   auto page_name = page_get_current_name();
//   if (strcmp(page_name, "camera") == 0) {
//     image = camera_get_image_obj();
//   }
//   if (image != NULL) {
//     auto img_dsc = board->GetZwCamera()->GetPreviewImage();
//     lv_image_dsc_t *current_img_src = (lv_image_dsc_t
//     *)lv_image_get_src(image); if (img_dsc != current_img_src) {
//       lv_image_set_src(image, img_dsc);
//     } else {
//       lv_obj_invalidate(image);
//     }
//   }
// }

lv_image_dsc_t *system_get_camera_frame() {
  auto board = (CustomBoard *)&Board::GetInstance();
  board->GetZwCamera()->Update();
  // lv_obj_t *image = NULL;
  auto page_name = page_get_current_name();
  // if (strcmp(page_name, "camera") == 0) {
  //   image = camera_get_image_obj();
  // }
  // if (image != NULL) {
  auto img_dsc = board->GetZwCamera()->GetPreviewImage();
  return img_dsc;
  // lv_image_dsc_t *current_img_src = (lv_image_dsc_t
  // *)lv_image_get_src(image); if (img_dsc != current_img_src) {
  //   lv_image_set_src(image, img_dsc);
  // } else {
  //   lv_obj_invalidate(image);
  // }
  // }
}

// 获取是否已打开摄像头
bool system_is_camera_open() {
  auto &board = (CustomBoard &)Board::GetInstance();
  return board.GetZwCamera()->GetIsStart();
}

// 获取当前播放模式
music_play_mode_t system_music_get_play_mode() {
  auto &music_player = ZwMusicPlayer::GetInstance();
  ZwMusicPlayerPlayMode current_music_mode = music_player.GetPlayMode();
  switch (current_music_mode) {
  case ZwMusicPlayerPlayMode::kPlayModeOrderLoop:
    return MUSIC_MODE_REPEAT_ALL;
  case ZwMusicPlayerPlayMode::kPlayModeSingleLoop:
    return MUSIC_MODE_REPEAT_ONE;
  case ZwMusicPlayerPlayMode::kPlayModeRandom:
    return MUSIC_MODE_SHUFFLE;
  default:
    return MUSIC_MODE_NONE;
  }
}

// 设置播放模式
void system_music_set_play_mode(music_play_mode_t mode) {
  auto &music_player = ZwMusicPlayer::GetInstance();
  if (music_player.IsAutoPlayTaskRunning() == false) {
    music_player.StartAutoPlayTask();
  }
  switch (mode) {
  case MUSIC_MODE_REPEAT_ALL:
    music_player.SetPlayMode(ZwMusicPlayerPlayMode::kPlayModeOrderLoop);
    toast_open(1500, Lang::Strings::MUSIC_MODE_REPEAT_ALL);
    break;
  case MUSIC_MODE_REPEAT_ONE:
    music_player.SetPlayMode(ZwMusicPlayerPlayMode::kPlayModeSingleLoop);
    toast_open(1500, Lang::Strings::MUSIC_MODE_REPEAT_ONE);
    break;
  case MUSIC_MODE_SHUFFLE:
    music_player.SetPlayMode(ZwMusicPlayerPlayMode::kPlayModeRandom);
    toast_open(1500, Lang::Strings::MUSIC_MODE_SHUFFLE);
    break;
  default:
    music_player.SetPlayMode(
        ZwMusicPlayerPlayMode::kPlayModeNone); // 关闭自动播放任务
    toast_open(1500, Lang::Strings::MUSIC_MODE_AUTOPLAY_OFF);
    break;
  }
}

// 更新音乐列表
void system_update_music_list() {
  ZwMusicPlayer::GetInstance().UpdateMusicPathList();
}

// 获取音乐列表数量
int system_get_music_list_count() {
  return ZwMusicPlayer::GetInstance().GetMusicListCount();
}

// 获取当前音乐索引
int system_get_current_music_index() {
  return ZwMusicPlayer::GetInstance().GetCurrentMusicIndex();
}

// 是否有音乐
bool system_has_musics() {
  return ZwMusicPlayer::GetInstance().GetMusicListCount() > 0;
}

// 获取音乐名字
const char *system_get_music_by_index(int index) {
  strncpy(str_buffer,
          ZwMusicPlayer::GetInstance().GetMusicNameByIndex(index).c_str(),
          sizeof(str_buffer) - 1);
  str_buffer[sizeof(str_buffer) - 1] = '\0';
  return str_buffer;
}

// 获取vb6824升级信息
const char *system_vb6824_ota_get_message() {
  auto codec =
      (VbAduioCodec *)Application::GetInstance().GetAudioService().GetCodec();
  strncpy(str_buffer, codec->GetVb6824OtaMessage().c_str(),
          sizeof(str_buffer) - 1);
  str_buffer[sizeof(str_buffer) - 1] = '\0';
  return str_buffer;
}

// 设置表情
void system_set_emotion(const char *emotion) {
  Board::GetInstance().GetDisplay()->SetEmotion(emotion);
}

// 获取对话页面背景颜色
const lv_color_t system_get_chat_background_color() {
  auto theme = Board::GetInstance().GetDisplay()->GetTheme();
  auto lvgl_theme = LvglThemeManager::GetInstance().GetTheme(theme->name());
  return lvgl_theme->chat_background_color();
}

// 获取对话页面背景图片，空时返回null
const lv_image_dsc_t *system_get_chat_background_image() {
  auto theme = Board::GetInstance().GetDisplay()->GetTheme();
  auto lvgl_theme = LvglThemeManager::GetInstance().GetTheme(theme->name());
  auto image = lvgl_theme->background_image();
  if (image == NULL) {
    return NULL;
  }
  return image->image_dsc();
}

// 获取对话页面背景图片是否为gif
bool system_get_chat_background_image_is_gif() {
  auto theme = Board::GetInstance().GetDisplay()->GetTheme();
  auto lvgl_theme = LvglThemeManager::GetInstance().GetTheme(theme->name());
  auto image = lvgl_theme->background_image();
  if (image == NULL) {
    return NULL;
  }
  return image->IsGif();
}

// 获取文字颜色
const lv_color_t system_get_text_color() {
  auto theme = Board::GetInstance().GetDisplay()->GetTheme();
  auto lvgl_theme = LvglThemeManager::GetInstance().GetTheme(theme->name());
  return lvgl_theme->text_color();
}

// 获取随机数种子
uint32_t system_get_rand_seed() { return esp_random(); }

// 进入usb msc模式
bool system_enter_usb_msc_mode() {
  bool ok = ZwUsbMscController::GetInstance().InitializeDeviceMode();
  if (!ok) {
    toast_open(2000, Lang::Strings::USB_MSC_ENTER_SD_CARD_UNAVAILABLE);
    return false;
  }
  ok = ZwUsbMscController::GetInstance().ExposeToUsb();
  if (!ok) {
    toast_open(2000, Lang::Strings::USB_MSC_ENTER_USB_UNAVAILABLE);
    return false;
  }
  return true;
}

// 退出usb msc模式
void system_exit_usb_msc_mode() {
  ZwUsbMscController::GetInstance().Deinitialize();
  xTaskCreate(
      [](void *arg) {
        if (Display::LockLvgl()) {
          toast_open(2000, Lang::Strings::USB_MSC_REBOOTING_TO_EXIT);
          Display::UnlockLvgl();
        }
        vTaskDelay(pdMS_TO_TICKS(2000));
        Application::GetInstance().Reboot();
        vTaskDelete(NULL);
      },
      "reboot", 1024 * 2, NULL, 1, NULL);
}

// Network mode settings
network_mode_t system_get_network_mode() {
  // return (network_mode_t)system_get_preference_int("net_mode",
  // NETWORK_MODE_4G);
  Settings settings("network", true);
  int network_type = settings.GetInt("type", (int32_t)NetworkType::WIFI);
  auto type = (network_type == 1) ? NETWORK_MODE_4G : NETWORK_MODE_WIFI;
  return type;
}

void system_set_network_mode(network_mode_t mode) {
  PM_LOG_INFO("set network mode:%d", mode);
  // system_set_preference_int("net_mode", (int)mode);
  // Settings settings("network", true);
  // int network_type = settings.SetInt("type", (mode==NETWORK_MODE_WIFI) ?
  // (int32_t)NetworkType::WIFI ; (int32_t)NetworkType::ML307);
  if (system_get_network_mode() != mode) {
    auto &board = (CustomBoard &)Board::GetInstance();
    board.SwitchNetworkType();
    // auto type board.GetNetWorkType();
    // if(type == NetworkType::WIFI){
    //   ((WifiBoard&)(board.GetCurrentBoard())).ResetWifiConfiguration();
    // }else{
    //   ((GsmBoard&)(board.GetCurrentBoard())).ResetGsmConfiguration();
    // }
  }
}

void system_enter_wifi_config_mode() {
  PM_LOG_INFO("Entering WiFi config mode");
  auto &board = (CustomBoard &)Board::GetInstance();
  auto type = board.GetNetworkType();
  if (type == NetworkType::WIFI) {
    ((WifiBoard &)(board.GetCurrentBoard())).ResetWifiConfiguration();
  }
}

int system_get_screen_off_time() {
  return system_get_preference_int("scr_off", 60);
}

int system_get_screen_off_time_seconds() {
  return system_get_screen_off_time();
}

void system_set_screen_off_time_seconds(int seconds) {
  PM_LOG_INFO("set screen off time:%d seconds", seconds);
  system_set_preference_int("scr_off", seconds);
  if (is_board_initialized) {
    auto &board = (CustomBoard &)(Board::GetInstance());
    board.UpdatePowerSaveSettings();
  }
}

int system_get_screen_dim_time() {
  return system_get_preference_int("scr_dim", 10);
}

int system_get_screen_dim_time_seconds() {
  return system_get_screen_dim_time();
}

void system_set_screen_dim_time_seconds(int seconds) {
  PM_LOG_INFO("set screen dim time:%d seconds", seconds);
  system_set_preference_int("scr_dim", seconds);
  if (is_board_initialized) {
    auto &board = (CustomBoard &)(Board::GetInstance());
    board.UpdatePowerSaveSettings();
  }
}

int system_get_auto_power_off_time() {
  return system_get_preference_int("pwr_time", 600);
}

int system_get_auto_power_off_time_seconds() {
  return system_get_auto_power_off_time();
}

void system_set_auto_power_off_time_seconds(int seconds) {
  PM_LOG_INFO("set auto power off time:%d seconds", seconds);
  system_set_preference_int("pwr_time", seconds);
  if (is_board_initialized) {
    auto &board = (CustomBoard &)(Board::GetInstance());
    board.UpdatePowerSaveSettings();
  }
}

int system_get_brightness() {
  return Board::GetInstance().GetBacklight()->brightness();
}

void system_set_brightness(int brightness) {
  Board::GetInstance().GetBacklight()->SetBrightness(brightness, true);
}

void system_check_for_update() {
#ifdef CONFIG_USE_CUSTOM_OTA
  Application::GetInstance().StartCheckNewVersionForCustom();
#else
  PM_LOG_INFO("Custom OTA disabled");
#endif
}

const char *system_get_firmware_name() { return BOARD_NAME; }

const char *system_get_firmware_version() {
  auto app_desc = esp_app_get_description();
  return app_desc->version;
}

const char *system_get_4g_iccid() {
  Settings settings("board");
  std::string iccid = NormalizeIccid(settings.GetString("iccid"));
  if (iccid.empty()) {
    return "";
  } else {
    strncpy(str_buffer, iccid.c_str(), sizeof(str_buffer) - 1);
    str_buffer[sizeof(str_buffer) - 1] = '\0';
    return str_buffer;
  }
}
