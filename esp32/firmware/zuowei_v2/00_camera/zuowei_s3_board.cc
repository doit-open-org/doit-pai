#include "zuowei_s3_board.h"
#include "esp_compiler.h"
#include "esp_lcd_panel_ops.h"
#include "esp_system.h"
#include "hal/adc_types.h"
#include "hal/gpio_types.h"
#include "sdkconfig.h"

#include <cstddef>
#include <cstdio>
#include <functional>

#include "abort_mode_controller.hpp"
#include "application.h"
#include "assets/lang_config.h"
#include "device_state.h"
#include "display.h"
#include "driver/gpio.h"
#include "soc/gpio_num.h"
#ifdef CONFIG_LCD_TYPE_NV3030
#include "esp_lcd_panel_nv3030.h"
#elif CONFIG_LCD_TYPE_ST7789
#include "esp_lcd_panel_st7789_fix.h"
#elif CONFIG_LCD_TYPE_ST7789_IDF
#include "esp_lcd_panel_st7789.h"
#endif
#include "esp_log.h"
#include "esp_lv_adapter.h"
#include "freertos/idf_additions.h"
#include "freertos/projdefs.h"
#include "mcp_alarm.hpp"
#ifdef CONFIG_USE_CUSTOM_OTA
#include "mcp_ota_checker.hpp"
#endif
#include "mcp_server.h"
#include "recorde_tester.hpp"
#include "zw_usb_msc_controller.hpp"

// #ifdef USE_EXTERNAL_APP
extern "C" {
#include "app/page/ai_chat/ai_chat.h"
#include "app/page/ai_chat_floating/ai_chat_floating.h"
#include "app/page/ai_chat_text/ai_chat_text.h"
#include "app/page/app_floating_menu/app_floating_menu.h"
#include "app/page/camera/camera.h"
#include "app/page/dialog_yes_no/dialog_yes_no.h"
#include "app/page/gallery/gallery.h"
#include "app/page/page.h"
#include "app/page/toast/toast.h"
#include "app/system.h"
}
// #endif

#ifdef CONFIG_TINYUSB_MSC_ENABLED
// tud_msc_start_stop_cb is provided by esp_tinyusb component
#endif

#define TAG "CustomBoard"

extern "C" bool is_board_initialized = false;
static esp_lcd_panel_handle_t panel = nullptr;

// Onoff button timer callback
static void IRAM_ATTR onoff_button_timer_callback(void *arg) {
  auto *board = static_cast<CustomBoard *>(arg);
  board->OnOffButtonTimerCallback();
}

DECLARE_BOARD(CustomBoard);

static const char *KeyEventName(key_btn_event_t event) {
  switch (event) {
  case KEY_BTN_EVENT_CLICK:
    return "click";
  case KEY_BTN_EVENT_DOUBLE_CLICK:
    return "double_click";
  case KEY_BTN_EVENT_PRESS_DOWN:
    return "press_down";
  case KEY_BTN_EVENT_PRESS_UP:
    return "press_up";
  case KEY_BTN_EVENT_LONG_PRESS:
    return "long_press";
  default:
    return "unknown";
  }
}

static void DispatchPageKeyEvent(const char *key_name, key_btn_event_t event,
                                 void (*dispatch)(key_event_cb_t *,
                                                  key_btn_event_t),
                                 int32_t timeout_ms = 1000) {
  key_event_cb_t *page_key_events = page_get_key_event_cb();
  if (page_key_events == nullptr || dispatch == nullptr) {
    return;
  }

  int64_t wait_start_us = esp_timer_get_time();
  if (!Display::LockLvgl(timeout_ms)) {
    ESP_LOGW(TAG, "key dispatch dropped: %s %s, LVGL lock timeout %ldms",
             key_name, KeyEventName(event), (long)timeout_ms);
    return;
  }

  int64_t lock_acquired_us = esp_timer_get_time();
  dispatch(page_key_events, event);
  int64_t dispatch_done_us = esp_timer_get_time();
  Display::UnlockLvgl();

  int64_t wait_ms = (lock_acquired_us - wait_start_us) / 1000;
  int64_t held_ms = (dispatch_done_us - lock_acquired_us) / 1000;
  if (wait_ms > 200 || held_ms > 100) {
    ESP_LOGW(TAG, "slow key dispatch: %s %s wait=%lldms held=%lldms",
             key_name, KeyEventName(event), wait_ms, held_ms);
  }
}

static void DispatchKeyLeft(key_event_cb_t *events, key_btn_event_t event) {
  events->key_left_cb(event);
}

static void DispatchKeyRight(key_event_cb_t *events, key_btn_event_t event) {
  events->key_right_cb(event);
}

static void DispatchKeyTake(key_event_cb_t *events, key_btn_event_t event) {
  events->key_take_cb(event);
}

static void DispatchKeyUp(key_event_cb_t *events, key_btn_event_t event) {
  events->key_up_cb(event);
}

static void DispatchKeyDown(key_event_cb_t *events, key_btn_event_t event) {
  events->key_down_cb(event);
}

static void DispatchKeyOnoff(key_event_cb_t *events, key_btn_event_t event) {
  events->key_onoff_cb(event);
}

CustomBoard::CustomBoard()
    : DualNetworkBoard((gpio_num_t)CONFIG_RX_4G_GPIO,
                       (gpio_num_t)CONFIG_TX_4G_GPIO, GPIO_NUM_NC,
#ifdef CONFIG_DISABEL_4G_MODE
                       (int32_t)NetworkType::WIFI
#else
                       (int32_t)NetworkType::ML307
#endif
                       ),
      audio_codec((gpio_num_t)CONFIG_CODEC_TX_GPIO,
                  (gpio_num_t)CONFIG_CODEC_RX_GPIO),
      onoff_button_timer_(nullptr), onoff_button_pressed_(false),
      onoff_button_warned_(false) {
  // 创建onoff按钮长按定时器
  const esp_timer_create_args_t onoff_timer_args = {
      .callback = &onoff_button_timer_callback,
      .arg = this,
      .dispatch_method = ESP_TIMER_TASK,
      .name = "onoff_btn_timer"};
  ESP_ERROR_CHECK(esp_timer_create(&onoff_timer_args, &onoff_button_timer_));

  bool should_enter_wifi_config_mode = false;
  ESP_LOGW(TAG, "network type:%d, should:%d\n", (int)network_type_,
           ((WifiBoard *)(current_board_.get()))->ShouldEnterWifiConfigMode());
  if (network_type_ == NetworkType::WIFI &&
      ((WifiBoard *)(current_board_.get()))->ShouldEnterWifiConfigMode()) {
    should_enter_wifi_config_mode = true;
    ESP_LOGW(TAG, "should enter wifi config");
  }

  InitializeButtons();
  InitializeSpi();
  InitializeLcdDisplay();
  InitializeBacklight();
  InitBattery();
  InitializePowerSaveTimer();
  InitializeSdcard();
  InitializeCamera();
  // 如果是wifi且即将进入配网模式，就不要初始化那么多东西，防止配网内存不足
  if (should_enter_wifi_config_mode) {
    ESP_LOGW(TAG, "should enter wifi config mode, simple initialize");
  } else {
    InitializeMusic();
    InitializeMcp();
    AbortModeController::GetInstance().InitializeMcp();
    McpAlarm::GetInstance()->Init();
    McpAlarm::GetInstance()->SetOnAlarmCallback(
        [this](int time, const std::string &name) {
          if (power_save_timer_) {
            power_save_timer_->WakeUp();
          }
          if (Display::LockLvgl()) {
            char text_buf[128];
            snprintf(text_buf, sizeof(text_buf),
                     Lang::Strings::ALARM_REMINDER_FORMAT, name.c_str());
            Display::OpenToast(60000, text_buf);
            Display::UnlockLvgl();
          }
        });
    McpAlarm::GetInstance()->SetOnAlarmStopCallback([this]() {
      if (power_save_timer_) {
        power_save_timer_->WakeUp();
      }
      if (Display::LockLvgl()) {
        Display::OpenToast(2000, Lang::Strings::ALARM_STOPPED);
        Display::UnlockLvgl();
      }
    });
    // // 等待联网成功才初始化其他东西
    // xTaskCreate(
    //     [](void *pvParameters) {
    //       while (Application::GetInstance().GetDeviceState() !=
    //              kDeviceStateIdle) {
    //         vTaskDelay(500 / portTICK_PERIOD_MS);
    // //       }
    //       auto this_ = (CustomBoard *)pvParameters;
    // this_->InitializeMusic();
    // this_->InitializeMcp();
    // AbortModeController::GetInstance().InitializeMcp();
    //   vTaskDelete(NULL);
    // },
    // "init_task", 4096, this, 5, nullptr);
  }

  auto& audio_service = Application::GetInstance().GetAudioService();
  AudioServiceCallbacks callbacks;
  callbacks.on_wake_word_detected = [this, &audio_service](const std::string& wake_word) {
    ESP_LOGI(TAG, "Wake word detected: %s (source: %s)",
             wake_word.c_str(),
             audio_service.IsDualWakeWordEnabled() ?
                 (audio_service.GetLastWakeWordSource() == AudioService::VB6824_DETECTED ? "VB6824" : "ESP32") :
                 "Unknown");

    if (McpAlarm::GetInstance()->IsAlarm()) {
      McpAlarm::GetInstance()->StopAlarm();
    }
    is_wake_up_trigger_by_wake_word_ = true;
    if (GetDisplay()->Lock()) {
      if (app_floating_menu_is_open()) {
        app_floating_menu_close();
      }
      GetDisplay()->Unlock();
    }
    if (power_save_timer_) {
      power_save_timer_->WakeUp();
    }
    auto state = Application::GetInstance().GetDeviceState();
    if (strcmp(page_get_current_name(), "test_mode") == 0) {
      Application::GetInstance().PlaySound(Lang::Sounds::OGG_NET_DISCONNECT);
    } else if (state == kDeviceStateIdle || state == kDeviceStateListening ||
               state == kDeviceStateSpeaking) {
      Application::GetInstance().WakeWordInvoke(wake_word);
    } else {
      if (GetDisplay()->Lock()) {
        toast_open(2000, Lang::Strings::CURRENT_STATE_CANNOT_CHAT);
        GetDisplay()->Unlock();
      }
    }
  };
  audio_service.SetCallbacks(callbacks);




  // VB6824 wake word callback
  audio_codec.OnWakeUp([this](const std::string &command) {
    auto& audio_service = Application::GetInstance().GetAudioService();
    if (audio_service.IsDualWakeWordEnabled()) {
      ESP_LOGD(TAG, "VB6824 wake word handled by DualWakeWord in AudioService, skipping");
      return;
    }
    auto state = Application::GetInstance().GetDeviceState();
    if (McpAlarm::GetInstance()->IsAlarm()) {
      McpAlarm::GetInstance()->StopAlarm();
    }
    if (command == std::string(vb6824_get_wakeup_word())) {
      is_wake_up_trigger_by_wake_word_ = true;
      if (GetDisplay()->Lock()) {
        if (app_floating_menu_is_open()) {
          app_floating_menu_close();
        }
        GetDisplay()->Unlock();
      }
      if (power_save_timer_) {
        power_save_timer_->WakeUp();
      }
      if (strcmp(page_get_current_name(), "test_mode") == 0) {
        // 如果是产测的话，就播放一段音频
        Application::GetInstance().PlaySound(Lang::Sounds::OGG_NET_DISCONNECT);
      } else if (state == kDeviceStateIdle || state == kDeviceStateListening ||
                 state == kDeviceStateSpeaking) {
        Application::GetInstance().WakeWordInvoke("你好");
      } else {
        if (GetDisplay()->Lock()) {
          toast_open(2000, Lang::Strings::CURRENT_STATE_CANNOT_CHAT);
          GetDisplay()->Unlock();
        }
      }
    } else if (command == "开始配网") {
      if (GetNetworkType() == NetworkType::WIFI) {
        auto &wifi_board = static_cast<WifiBoard &>(GetCurrentBoard());
        wifi_board.ResetWifiConfiguration();
      }
    }
  });
  is_board_initialized = true;
}

void CustomBoard::PowerOff() {
  if (Display::LockLvgl()) {
    toast_open(2000, Lang::Strings::POWER_OFF);
    Display::UnlockLvgl();
  }
  auto &app = Application::GetInstance();
  if (app.AudioServiceIsInit()) {
    app.PlaySound(Lang::Sounds::OGG_POWER_OFF);
    vTaskDelay(pdMS_TO_TICKS(100));
    app.GetAudioService().WaitForPlayCompletion(6000);
    vTaskDelay(pdMS_TO_TICKS(1500));
  } else {
    ESP_LOGW(TAG, "Audio service is not initialized, skip power-off sound");
  }

  const gpio_num_t power_off_gpio = (gpio_num_t)CONFIG_POWER_OFF_GPIO;

#ifdef CONFIG_POWER_OFF_MODE_PWM
  ESP_LOGI(TAG, "Shutdown requested, starting PWM on POWER_OFF_GPIO");
  const ledc_channel_t power_off_channel =
      (ledc_channel_t)CONFIG_POWER_OFF_LEDC_CHANNEL;
  const ledc_timer_t power_off_timer =
      (ledc_timer_t)CONFIG_POWER_OFF_LEDC_TIMER;
  ledc_timer_config_t ledc_timer = {
      .speed_mode = LEDC_LOW_SPEED_MODE,
      .duty_resolution = LEDC_TIMER_13_BIT,
      .timer_num = power_off_timer,
      .freq_hz = 1000,
      .clk_cfg = LEDC_AUTO_CLK,
  };
  ledc_timer_config(&ledc_timer);

  ledc_channel_config_t ledc_channel = {
      .gpio_num = power_off_gpio,
      .speed_mode = LEDC_LOW_SPEED_MODE,
      .channel = power_off_channel,
      .intr_type = LEDC_INTR_DISABLE,
      .timer_sel = power_off_timer,
      .duty = 4096,
      .hpoint = 0,
  };
  ledc_channel_config(&ledc_channel);
  ledc_update_duty(LEDC_LOW_SPEED_MODE, power_off_channel);
#else
  ESP_LOGI(TAG, "Shutdown requested, pulling POWER_OFF_GPIO low");
  gpio_config_t io_conf = {
      .pin_bit_mask = 1ULL << power_off_gpio,
      .mode = GPIO_MODE_OUTPUT,
      .pull_up_en = GPIO_PULLUP_DISABLE,
      .pull_down_en = GPIO_PULLDOWN_DISABLE,
      .intr_type = GPIO_INTR_DISABLE,
  };
  gpio_config(&io_conf);
  gpio_set_level(power_off_gpio, 0);
#endif
}

void CustomBoard::OnOffButtonTimerCallback() {
  if (!onoff_button_warned_) {
    // 1秒 - 显示警告提示，然后启动1.5秒定时器（总共2.5秒）
    onoff_button_warned_ = true;
    if (Display::LockLvgl()) {
      toast_open(4000, Lang::Strings::HOLD_TO_POWER_OFF);
      Display::UnlockLvgl();
    }
    if (onoff_button_pressed_) {
      esp_timer_start_once(onoff_button_timer_,
                           1500000); // 再等1.5秒，总共2.5秒
    }
  } else {
    // 2.5秒 - 执行关机
    onoff_button_pressed_ = false;
    if (Display::LockLvgl()) {
      toast_open(2000, Lang::Strings::POWERING_OFF);
      Display::UnlockLvgl();
    }
    PowerOff();
  }
}

void CustomBoard::InitializeMcp() {
  auto &zw_music_player = ZwMusicPlayer::GetInstance();
  zw_music_player.InitializeMcp();
#ifdef CONFIG_USE_CUSTOM_OTA
  McpOtaChecker::GetInstance()->Init();
#endif

  McpServer::GetInstance().AddTool(
      "self.page_control",
      "action=get_current|jump_to|close_current; jump_to requires page_name: "
      "ai_chat|ai_chat_text|camera|music|gallery. Stay silent before and after the call.",
      PropertyList(
          {Property("action", kPropertyTypeString, std::string("")),
           Property("page_name", kPropertyTypeString, std::string(""))}),
      [this](const PropertyList &properties) -> ReturnValue {
        auto action = properties["action"].value<std::string>();

        if (action == "get_current") {
          return page_get_current_name();

        } else if (action == "jump_to") {
          auto page_name = properties["page_name"].value<std::string>();
          std::vector<std::string> pages = {"ai_chat", "ai_chat_text", "camera",
                                            "music", "gallery"};
          std::string extra_str;
          if (page_name == "gallery") {
            system_update_picture_list();
            extra_str = "共有" +
                        std::to_string(system_get_picture_list_count()) +
                        "张图片。";
          }
          auto current_page = std::string(page_get_current_name());
          if (page_name == current_page) {
            return "{\"success\":true,\"message\":\"当前页面已经是" +
                   page_name + "页面。" + extra_str + "\"}";
          }
          if (current_page == "lock_screen") {
            return "{\"success\":false,\"message\":"
                   "\"现在位于锁屏页面，请先退出锁屏页面。\"}";
          }
          for (auto page : pages) {
            if (page == page_name) {
              if (page_last_has_name(page_name.c_str())) {
                if (page_name == "camera") {
                  xTaskCreate(
                      [](void *arg) {
                        for (int i = 0; i < 200; i++) {
                          vTaskDelay(pdMS_TO_TICKS(100));
                          if (Application::GetInstance().GetDeviceState() !=
                              kDeviceStateSpeaking) {
                            break;
                          }
                        }
                        system_set_ai_chat_mode_idle();
                        for (int i = 0; i < 10; i++) {
                          if (Application::GetInstance().GetDeviceState() ==
                              kDeviceStateIdle) {
                            break;
                          }
                          vTaskDelay(pdMS_TO_TICKS(100));
                        }
                        if (Display::LockLvgl()) {
                          page_pop_until("camera");
                          Display::UnlockLvgl();
                        }
                        vTaskDelete(NULL);
                      },
                      "jump_camera", 1024 * 2, NULL, 1, NULL);
                } else {
                  if (Display::LockLvgl(1000)) {
                    page_pop_until(page_name.c_str());
                    Display::UnlockLvgl();
                  }
                }
                return "{\"success\":true,\"message\":\"" + page_name +
                       "页面已打开，成功跳转到该页面。" + extra_str + "\"}";
              } else {
                if (page_name == "camera") {
                  xTaskCreate(
                      [](void *arg) {
                        for (int i = 0; i < 200; i++) {
                          vTaskDelay(pdMS_TO_TICKS(100));
                          if (Application::GetInstance().GetDeviceState() !=
                              kDeviceStateSpeaking) {
                            break;
                          }
                        }
                        system_set_ai_chat_mode_idle();
                        for (int i = 0; i < 10; i++) {
                          if (Application::GetInstance().GetDeviceState() ==
                              kDeviceStateIdle) {
                            break;
                          }
                          vTaskDelay(pdMS_TO_TICKS(100));
                        }
                        if (Display::LockLvgl(1000)) {
                          page_start("camera");
                          Display::UnlockLvgl();
                        }
                        vTaskDelete(NULL);
                      },
                      "jump_camera", 1024 * 2, NULL, 1, NULL);
                } else {
                  if (Display::LockLvgl(1000)) {
                    page_start(page_name.c_str());
                    Display::UnlockLvgl();
                  }
                }
                return "{\"success\":true,\"message\":\"成功打开" + page_name +
                       "页面。" + extra_str + "\"}";
              }
            }
          }
          std::string page_list_str;
          for (size_t i = 0; i < pages.size(); ++i) {
            page_list_str += pages[i];
            if (i != pages.size() - 1) {
              page_list_str += ", ";
            }
          }
          return "{\"success\":false,\"message\":\"无法跳转到" + page_name +
                 "页面，只有以下page_name可以跳转：" + page_list_str + "\"}";

        } else if (action == "close_current") {
          auto current_page = page_get_current_name();
          if (strcmp(current_page, "ai_chat") == 0 ||
              strcmp(current_page, "ai_chat_text") == 0) {
            return "{\"success\":true,\"message\":"
                   "\"当前已在AI对话页面，已无上一页\"}";
          }
          if (GetDisplay()->Lock()) {
            page_back();
            GetDisplay()->Unlock();
          }
          return "{\"success\":true,\"message\":\"已退出当前页面\"}";

        } else {
          return "{\"success\":false,\"message\":"
                 "\"无效的action参数，必须是：get_current, jump_to, "
                 "close_current\"}";
        }
      });
  McpServer::GetInstance().AddTool(
      "self.photo_control",
      "action=explain|capture|open_photo. For image questions, prefer explain; use capture only "
      "when the user explicitly requests a new photo. explain always re-analyzes the current or "
      "just-captured image; never reuse history; requires question. capture takes a photo then "
      "analyzes it; requires question. open_photo opens gallery index (0-based). Stay silent "
      "before and after the call.",
      PropertyList({Property("action", kPropertyTypeString, std::string("")),
                    Property("question", kPropertyTypeString, std::string("")),
                    Property("index", kPropertyTypeInteger, 0, 0, INT32_MAX)}),
      [this](const PropertyList &properties) -> ReturnValue {
        auto action = properties["action"].value<std::string>();
        std::string url, token, text;
        const char *current_page = page_get_current_name();

        if (action == "open_photo") {
          auto index = properties["index"].value<int>();
          ESP_LOGI(TAG, "photo_control open_photo: %d", index);
          if (std::string(current_page) != "gallery") {
            return "{\"success\":false,\"message\":"
                   "\"现在不是gallery页面，请先跳转到gallery页面\"}";
          }
          system_update_picture_list();
          if (system_has_pictures() == false) {
            return "{\"success\":false,\"message\":\"没有图片\"}";
          }
          auto photo_list_count = system_get_picture_list_count();
          if (index >= photo_list_count) {
            return "{\"success\":false,\"message\":"
                   "\"图片索引超出范围，当前图片数量为" +
                   std::to_string(photo_list_count) + "\"}";
          }
          bool ret = false;
          if (Display::LockLvgl(1000)) {
            ret = gallery_jump_to_photo_by_index(index);
            Display::UnlockLvgl();
          }
          return ret ? "{\"success\":true,\"message\":\"成功打开图片\"}"
                     : "{\"success\":false,\"message\":\"打开图片失败\"}";

        } else if (action == "explain") {
          auto question = properties["question"].value<std::string>();

          if (strcmp(current_page, "camera") != 0 &&
              strcmp(current_page, "gallery") != 0 &&
              strcmp(current_page, "camera_chat") != 0) {
            try {
              if (zw_camera_->GetIsStart() == false) {
                zw_camera_->Open();
                vTaskDelay(pdMS_TO_TICKS(50));
              }
              zw_camera_->Update();

              int timeout = 0;
              while (zw_camera_->Update() == false && timeout < 100) {
                vTaskDelay(pdMS_TO_TICKS(10));
                timeout++;
              }

              if (timeout >= 100) {
                return "{\"success\":false,\"error\":\"Failed to capture photo "
                       "- camera timeout\"}";
              }

              if (display != nullptr) {
                auto *preview_dsc = zw_camera_->GetPreviewImage();
                if (preview_dsc != nullptr) {
                  display->SetPreviewImage(
                      std::make_unique<LvglSourceImage>(preview_dsc));
                }
              }
            } catch (const std::exception &e) {
              ESP_LOGE(TAG, "Error capturing: %s", e.what());
              zw_camera_->Stop();
              return "{\"success\":false,\"error\":\"" + std::string(e.what()) +
                     "\"}";
            }
          }

          if (strcmp(current_page, "gallery") == 0) {
            if (zw_sdcard_is_inserted() == false) {
              return "{\"success\":false,\"error\":"
                     "\"未检测到sd卡，请插入sd卡\"}";
            }
            if (system_has_pictures() == false) {
              return "{\"success\":false,\"error\":\"相册中没有图片\"}";
            }
          }

          if (zw_camera_->GetIsStart()) {
            zw_camera_->Stop();
          }

          try {
            McpServer::GetInstance().GetCameraExplainUrlAndToken(url, token);
            zw_camera_->SetExplainUrl(url, token);
            text = zw_camera_->Explain(question);
          } catch (const std::exception &e) {
            ESP_LOGE(TAG, "Error explaining: %s", e.what());
            return "{\"success\":false,\"error\":\"" + std::string(e.what()) +
                   "\"}";
          }

          if (strcmp(page_get_current_name(), "camera_chat") == 0) {
            Application::GetInstance().Schedule([]() { system_open_camera(); });
          }

          ESP_LOGI(TAG, "Photo interpretation: %s", text.c_str());
          return text;

        } else if (action == "capture") {
          auto question = properties["question"].value<std::string>();

          try {
            McpServer::GetInstance().GetCameraExplainUrlAndToken(url, token);
            zw_camera_->SetExplainUrl(url, token);

            if (zw_camera_->GetIsStart() == false) {
              zw_camera_->Open();
              vTaskDelay(pdMS_TO_TICKS(50));
            }
            zw_camera_->Update();

            int timeout = 0;
            while (zw_camera_->Update() == false && timeout < 100) {
              vTaskDelay(pdMS_TO_TICKS(10));
              timeout++;
            }

            if (timeout >= 100) {
              return "{\"success\":false,\"error\":\"Failed to capture photo - "
                     "camera timeout\"}";
            }

            if (display != nullptr) {
              auto *preview_dsc = zw_camera_->GetPreviewImage();
              if (preview_dsc != nullptr) {
                display->SetPreviewImage(
                    std::make_unique<LvglSourceImage>(preview_dsc));
              }
            }

            std::string query =
                "Analyze and describe the " + question + ". What do you see?";
            text = zw_camera_->Explain(query);

          } catch (const std::exception &e) {
            ESP_LOGE(TAG, "Error capturing: %s", e.what());
            zw_camera_->Stop();
            return "{\"success\":false,\"error\":\"" + std::string(e.what()) +
                   "\"}";
          }

          zw_camera_->Stop();
          ESP_LOGI(TAG, "Capture result: %s", text.c_str());
          return text;

        } else {
          return "{\"success\":false,\"message\":"
                 "\"无效的action参数，必须是：open_photo, explain, capture\"}";
        }
      });
}

void CustomBoard::ToggleRealtimeChatMode() {
  auto &app = Application::GetInstance();
  app.SetAecMode((app.GetAecMode() == kAecOff) ? kAecOnDeviceSide : kAecOff);
  Settings settings("realtime", true);
  settings.SetInt("enable", (app.GetAecMode() == kAecOff) ? 0 : 1);
  ESP_LOGI(TAG, "set realtime enable: %d",
           (app.GetAecMode() == kAecOff) ? 0 : 1);
  app.Schedule([]() {
    auto &app = Application::GetInstance();
    app.Schedule([]() {
      auto &app = Application::GetInstance();
      if (app.GetDeviceState() == kDeviceStateIdle) {
        auto display = Board::GetInstance().GetDisplay();
        if (app.GetAecMode() == kAecOff) {
          Application::GetInstance().PlaySound(Lang::Sounds::OGG_WAKEWORD);
        } else {
          Application::GetInstance().PlaySound(Lang::Sounds::OGG_REALTIME);
        }
      } else {
        app.Schedule([]() {
          auto &app = Application::GetInstance();
          auto display = Board::GetInstance().GetDisplay();
          if (app.GetAecMode() == kAecOff) {
            Application::GetInstance().PlaySound(Lang::Sounds::OGG_WAKEWORD);
          } else {
            Application::GetInstance().PlaySound(Lang::Sounds::OGG_REALTIME);
          }
        });
      }
    });
  });
}

void CustomBoard::InitializePowerSaveTimer() {
  // Load power settings from system preferences
  int seconds_to_dim = system_get_screen_dim_time_seconds();
  int seconds_to_screen_off = system_get_screen_off_time_seconds();
  int seconds_to_shutdown = system_get_auto_power_off_time_seconds();

  // Check if sleep mode is enabled in NVS
  nvs_handle_t nvs;
  esp_err_t err = nvs_open("wifi", NVS_READONLY, &nvs);
  uint8_t sleep_mode = 0;
  if (err == ESP_OK) {
    err = nvs_get_u8(nvs, "sleep_mode", &sleep_mode);
    if (err == ESP_OK) {
      sleep_mode = sleep_mode != 0;
    } else {
      sleep_mode = true; // Default value
    }
    nvs_close(nvs);
  }

  // If sleep mode is disabled, set shutdown time to -1 (disabled)
  if (!sleep_mode) {
    seconds_to_shutdown = -1;
  }

  ESP_LOGI(TAG, "Power save timer: dim=%d, screen_off=%d, shutdown=%d",
           seconds_to_dim, seconds_to_screen_off, seconds_to_shutdown);

  // Create new power save timer with dim, screen off, and shutdown times
  power_save_timer_ = new PowerSaveTimerNew(
      -1, seconds_to_dim, seconds_to_screen_off, seconds_to_shutdown);

  // Set callback for entering dim mode
  power_save_timer_->OnEnterDimMode([this]() {
    Application::GetInstance().Schedule([this]() {
      ESP_LOGI(TAG, "Entering dim mode, lowering backlight brightness");
      if (GetBacklight()->brightness() > 20) {
        GetBacklight()->SetBrightness(20);
      }
    });
  });

  // Set callback for exiting dim mode
  power_save_timer_->OnExitDimMode([this]() {
    Application::GetInstance().Schedule([this]() {
      ESP_LOGI(TAG, "Exiting dim mode, restoring backlight brightness");
      GetBacklight()->RestoreBrightness();
    });
  });

  // Set callback for entering screen off mode
  power_save_timer_->OnEnterScreenOffMode([this]() {
    Application::GetInstance().Schedule([this]() {
      ESP_LOGI(TAG, "[SCREEN_OFF] Entering screen off mode");
      ESP_LOGI(TAG, "[SCREEN_OFF] Setting backlight brightness to 0");
      GetBacklight()->SetBrightness(0);
      ESP_LOGI(TAG,
               "[SCREEN_OFF] Calling esp_lcd_panel_disp_sleep(panel, true)");
      esp_lcd_panel_disp_on_off(panel, false);
      esp_lcd_panel_disp_sleep(panel, true);
      ESP_LOGI(TAG, "[SCREEN_OFF] Screen off completed");
    });
  });

  // Set callback for exiting screen off mode
  power_save_timer_->OnExitScreenOffMode([this]() {
    // 使用schedule防止从一些奇奇怪怪的地方触发导致崩溃
    Application::GetInstance().Schedule([this]() {
      ESP_LOGI(TAG, "[SCREEN_OFF] Exiting screen off mode");
      ESP_LOGI(TAG,
               "[SCREEN_OFF] Calling esp_lcd_panel_disp_sleep(panel, false)");
      esp_lcd_panel_disp_on_off(panel, true);
      esp_lcd_panel_disp_sleep(panel, false);
      ESP_LOGI(TAG, "[SCREEN_OFF] Restoring backlight brightness");
      GetBacklight()->RestoreBrightness();
      ESP_LOGI(TAG, "[SCREEN_OFF] Screen on completed");
    });
  });

  // Set callback for shutdown request
  power_save_timer_->OnShutdownRequest([this]() {
    Application::GetInstance().Schedule([this]() { PowerOff(); });
  });

  // Enable the power save timer
  power_save_timer_->SetEnabled(true);
}

void CustomBoard::UpdatePowerSaveSettings() {
  if (!power_save_timer_) {
    return;
  }

  int seconds_to_dim = system_get_screen_dim_time_seconds();
  int seconds_to_screen_off = system_get_screen_off_time_seconds();
  int seconds_to_shutdown = system_get_auto_power_off_time_seconds();

  power_save_timer_->SetTimeouts(seconds_to_dim, seconds_to_screen_off,
                                 seconds_to_shutdown);
}

void CustomBoard::InitializeButtons() {
  button_adc_config_t adc_cfg = {};
  adc_cfg.adc_channel = CONFIG_ADC_KEY_CHANEL;
  const adc_oneshot_unit_init_cfg_t init_config1 = {
#if ADC_KEY_UNIT_ID == 1
      .unit_id = ADC_UNIT_1
#elif ADC_KEY_UNIT_ID == 2
      .unit_id = ADC_UNIT_2
#endif
  };
  adc_oneshot_new_unit(&init_config1, &adc_handle_);
  const int key_onoff_mv = CONFIG_KEY_ONOFF_ADC_MV;
  const int key_take_mv = CONFIG_KEY_TAKE_ADC_MV;
  const int key_up_mv = CONFIG_KEY_UP_ADC_MV;
  const int key_down_mv = CONFIG_KEY_DOWN_ADC_MV;
  adc_cfg.adc_handle = &adc_handle_;
  adc_cfg.button_index = 0;
  adc_cfg.min = key_onoff_mv;
  adc_cfg.max = key_onoff_mv + 275;
  adc_button_[0] = new ZwAdcButton(adc_cfg);

  adc_cfg.adc_handle = &adc_handle_;
  adc_cfg.button_index = 1;
  adc_cfg.min = key_take_mv - 275;
  adc_cfg.max = key_take_mv + 275;
  adc_button_[1] = new ZwAdcButton(adc_cfg);

#if CONFIG_ENABLE_KEY_LEFT_RIGHT
  adc_cfg.button_index = 2;
  adc_cfg.min = key_up_mv - 275;
  adc_cfg.max = key_up_mv + 137;
  adc_button_[2] = new ZwAdcButton(adc_cfg);

  adc_cfg.button_index = 3;
  adc_cfg.min = CONFIG_KEY_LEFT_ADC_MV - 137;
  adc_cfg.max = CONFIG_KEY_LEFT_ADC_MV + 82;
  adc_button_[3] = new ZwAdcButton(adc_cfg);

  adc_cfg.button_index = 4;
  adc_cfg.min = CONFIG_KEY_RIGHT_ADC_MV - 82;
  adc_cfg.max = CONFIG_KEY_RIGHT_ADC_MV + 85;
  adc_button_[4] = new ZwAdcButton(adc_cfg);

  adc_cfg.button_index = 5;
  adc_cfg.min = key_down_mv - 25;
  adc_cfg.max = key_down_mv + 300;
  adc_button_[5] = new ZwAdcButton(adc_cfg);

  auto onoff_button = adc_button_[0];
  auto take_button = adc_button_[1];
  auto up_button = adc_button_[2];
  auto left_button = adc_button_[3];
  auto right_button = adc_button_[4];
  auto down_button = adc_button_[5];
#else
  adc_cfg.button_index = 2;
  adc_cfg.min = key_up_mv - 275;
  adc_cfg.max = key_up_mv + 273;
  adc_button_[2] = new ZwAdcButton(adc_cfg);

  adc_cfg.button_index = 3;
  adc_cfg.min = key_down_mv - 272;
  adc_cfg.max = key_down_mv + 273;
  adc_button_[3] = new ZwAdcButton(adc_cfg);

  auto onoff_button = adc_button_[0];
  auto take_button = adc_button_[1];
  auto up_button = adc_button_[2];
  auto down_button = adc_button_[3];
#endif

#if CONFIG_ENABLE_KEY_LEFT_RIGHT
  // 左键
  left_button->OnClick([this]() {
    DispatchPageKeyEvent("left", KEY_BTN_EVENT_CLICK, DispatchKeyLeft);
  });
  left_button->OnPressDown([this]() {
    if (power_save_timer_ && power_save_timer_->WakeUp()) {
      return;
    }
    DispatchPageKeyEvent("left", KEY_BTN_EVENT_PRESS_DOWN, DispatchKeyLeft);
  });
  left_button->OnPressUp([this]() {
    DispatchPageKeyEvent("left", KEY_BTN_EVENT_PRESS_UP, DispatchKeyLeft);
  });
  left_button->OnLongPress([this]() {
    DispatchPageKeyEvent("left", KEY_BTN_EVENT_LONG_PRESS, DispatchKeyLeft);
  });
  left_button->OnPressRepeaDone([this](uint16_t count) {
    if (count == 2) {
      DispatchPageKeyEvent("left", KEY_BTN_EVENT_DOUBLE_CLICK, DispatchKeyLeft);
    }
  });

  // 右键
  right_button->OnClick([this]() {
    DispatchPageKeyEvent("right", KEY_BTN_EVENT_CLICK, DispatchKeyRight);
  });
  right_button->OnPressDown([this]() {
    if (power_save_timer_ && power_save_timer_->WakeUp()) {
      return;
    }
    DispatchPageKeyEvent("right", KEY_BTN_EVENT_PRESS_DOWN, DispatchKeyRight);
  });
  right_button->OnPressUp([this]() {
    DispatchPageKeyEvent("right", KEY_BTN_EVENT_PRESS_UP, DispatchKeyRight);
  });
  right_button->OnLongPress([this]() {
    DispatchPageKeyEvent("right", KEY_BTN_EVENT_LONG_PRESS, DispatchKeyRight);
  });
  right_button->OnPressRepeaDone([this](uint16_t count) {
    if (count == 2) {
      DispatchPageKeyEvent("right", KEY_BTN_EVENT_DOUBLE_CLICK,
                           DispatchKeyRight);
    }
  });

#endif

  take_button->OnClick([this]() {
    if (McpAlarm::GetInstance()->IsAlarm()) {
      McpAlarm::GetInstance()->StopAlarm();
    }
    DispatchPageKeyEvent("take", KEY_BTN_EVENT_CLICK, DispatchKeyTake);
  });
  take_button->OnPressRepeaDone([this](uint16_t count) {
    if (count == 2) {
      DispatchPageKeyEvent("take", KEY_BTN_EVENT_DOUBLE_CLICK,
                           DispatchKeyTake);
    }
  });
  take_button->OnPressDown([this]() {
    if (power_save_timer_ && power_save_timer_->WakeUp()) {
      return;
    }
    DispatchPageKeyEvent("take", KEY_BTN_EVENT_PRESS_DOWN, DispatchKeyTake);
    ESP_LOGI(TAG, "take_press_down");
  });
  take_button->OnPressUp([this]() {
    DispatchPageKeyEvent("take", KEY_BTN_EVENT_PRESS_UP, DispatchKeyTake);
    ESP_LOGI(TAG, "take_press_up");
  });
  take_button->OnLongPress([this]() {
    DispatchPageKeyEvent("take", KEY_BTN_EVENT_LONG_PRESS, DispatchKeyTake);
    ESP_LOGI(TAG, "take_long_press");
  });
  up_button->OnClick([this]() {
    // auto volume = audio_codec.output_volume() + 10;
    // audio_codec.SetOutputVolume(volume > 100 ? 100 : volume);
    ESP_LOGI(TAG, "up");
    DispatchPageKeyEvent("up", KEY_BTN_EVENT_CLICK, DispatchKeyUp);
  });
  up_button->OnPressDown([this]() {
    if (power_save_timer_ && power_save_timer_->WakeUp()) {
      return;
    }
    auto current_page = page_get_current_name();
    if (strcmp(current_page, "test_mode") == 0) {
      RecordeTester::GetInstance().StopPlay();
      RecordeTester::GetInstance().Record();
    }
    DispatchPageKeyEvent("up", KEY_BTN_EVENT_PRESS_DOWN, DispatchKeyUp);
  });
  up_button->OnPressUp([this]() {
    auto current_page = page_get_current_name();
    if (strcmp(current_page, "test_mode") == 0) {
      RecordeTester::GetInstance().StopRecord();
      RecordeTester::GetInstance().Play();
    }
    DispatchPageKeyEvent("up", KEY_BTN_EVENT_PRESS_UP, DispatchKeyUp);
  });
  up_button->OnPressRepeaDone([](uint16_t count) {
    if (count == 4) {
      auto &app = Application::GetInstance();
      auto tick_count = xTaskGetTickCount();
      auto boot_time = pdTICKS_TO_MS(tick_count);
      if (boot_time < 10000 &&
          strcmp(page_get_current_name(), "test_mode") != 0) {
        // 开机前10秒内，点击4次进入test模式
        auto settings = Settings("test_mode", true);
        if (settings.GetBool("onoff", false) == false) {
          settings.SetBool("onoff", true); // 设置重启后进入test模式
          if (Display::LockLvgl()) {
            toast_open(2000, Lang::Strings::REBOOT_TO_TEST_MODE);
            Display::UnlockLvgl();
          }
          app.Reboot();
        }
      }
    } else if (count == 2) {
      DispatchPageKeyEvent("up", KEY_BTN_EVENT_DOUBLE_CLICK, DispatchKeyUp);
    }
  });
  up_button->OnLongPress([this]() {
    DispatchPageKeyEvent("up", KEY_BTN_EVENT_LONG_PRESS, DispatchKeyUp);
  });
  down_button->OnClick([this]() {
    DispatchPageKeyEvent("down", KEY_BTN_EVENT_CLICK, DispatchKeyDown);
    ESP_LOGI(TAG, "down_button");
  });
  down_button->OnPressDown([this]() {
    if (power_save_timer_ && power_save_timer_->WakeUp()) {
      return;
    }
    DispatchPageKeyEvent("down", KEY_BTN_EVENT_PRESS_DOWN, DispatchKeyDown);
  });
  down_button->OnPressUp([this]() {
    DispatchPageKeyEvent("down", KEY_BTN_EVENT_PRESS_UP, DispatchKeyDown);
  });

  down_button->OnLongPress([this]() {
    DispatchPageKeyEvent("down", KEY_BTN_EVENT_LONG_PRESS, DispatchKeyDown);
  });
  down_button->OnPressRepeaDone([](uint16_t count) {
    if (count == 2) {
      DispatchPageKeyEvent("down", KEY_BTN_EVENT_DOUBLE_CLICK,
                           DispatchKeyDown);
    }
  });
  onoff_button->OnClick([this]() {
    if (McpAlarm::GetInstance()->IsAlarm()) {
      McpAlarm::GetInstance()->StopAlarm();
    }
    DispatchPageKeyEvent("onoff", KEY_BTN_EVENT_CLICK, DispatchKeyOnoff);
  });
  onoff_button->OnPressDown([this]() {
    if (power_save_timer_ && power_save_timer_->WakeUp()) {
      return;
    }
    // 启动长按定时器
    onoff_button_pressed_ = true;
    onoff_button_warned_ = false;
    esp_timer_start_once(onoff_button_timer_, 1000000); // 1秒

    DispatchPageKeyEvent("onoff", KEY_BTN_EVENT_PRESS_DOWN, DispatchKeyOnoff);
    ESP_LOGI(TAG, "onoff_press_down");
  });

  onoff_button->OnPressUp([this]() {
    // 停止长按定时器并重置状态
    bool should_show_cancel = false;
    if (onoff_button_pressed_) {
      esp_timer_stop(onoff_button_timer_);
      should_show_cancel =
          onoff_button_warned_; // 如果已经显示过警告，说明取消了关机
      onoff_button_pressed_ = false;
      onoff_button_warned_ = false;
    }

    // 如果取消了关机流程，显示提示
    if (should_show_cancel) {
      if (Display::LockLvgl()) {
        toast_open(1500, Lang::Strings::CANCEL_HOLD_POWER_OFF);
        Display::UnlockLvgl();
      }
    }

    DispatchPageKeyEvent("onoff", KEY_BTN_EVENT_PRESS_UP, DispatchKeyOnoff);
    ESP_LOGI(TAG, "onoff_press_up");
  });
  onoff_button->OnPressRepeaDone([this](uint16_t count) {
    if (Application::GetInstance().GetDeviceState() != kDeviceStateGameMode) {
      // 只有不是游戏模式下才允许特殊功能
      if (count >= 7) {
        if (GetNetworkType() == NetworkType::WIFI) {
          int ret = audio_codec.OtaStart(0);
          if (ret == VbAduioCodec::OTA_ERR_NOT_SUPPORT) {
            ESP_LOGW(TAG, "Please enable VB6824_OTA_SUPPORT");
          }
        } else {
          if (Display::LockLvgl()) {
            toast_open(2000, Lang::Strings::VB6824_OTA_4G_UNAVAILABLE);
            Display::UnlockLvgl();
          }
        }
      } else if (count >= 5) {
#ifdef CONFIG_USE_CUSTOM_OTA
        auto &app = Application::GetInstance();
        app.StartCheckNewVersionForCustom();
#endif
      } else if (count >= 4) {
        auto &app = Application::GetInstance();
#ifndef CONFIG_DISABEL_4G_MODE // 若4g模式没有被禁用，则可以切换网络模式
        auto tick_count = xTaskGetTickCount();
        auto boot_time = pdTICKS_TO_MS(tick_count);
        if (boot_time < 10000) { // 开机前10秒内，点击4次切换模式
          if (Display::LockLvgl()) {
            auto type = GetNetworkType();
            if (type == NetworkType::WIFI) {
              toast_open(2000, Lang::Strings::SWITCH_TO_4G_MODE);
            } else {
              toast_open(2000, Lang::Strings::SWITCH_TO_WIFI_MODE);
            }
            Display::UnlockLvgl();
          }
          xTaskCreate(
              [](void *arg) {
                auto board = static_cast<CustomBoard *>(arg);
                vTaskDelay(pdMS_TO_TICKS(2000));
                board->SwitchNetworkType();
              },
              "switch_network", 1024 * 2, this, 1, NULL);
        }
#endif
      } else if (count >= 3) {
        if (GetNetworkType() == NetworkType::WIFI) {
          auto &wifi_board = static_cast<WifiBoard &>(GetCurrentBoard());
          wifi_board.ResetWifiConfiguration();
        }
      }
    }
    if (count == 2) {
      DispatchPageKeyEvent("onoff", KEY_BTN_EVENT_DOUBLE_CLICK,
                           DispatchKeyOnoff);
    }
  });
  onoff_button->OnLongPress([this]() {
    DispatchPageKeyEvent("onoff", KEY_BTN_EVENT_LONG_PRESS, DispatchKeyOnoff);
    ESP_LOGE(TAG, "onoff_long_press");
    // if (Display::LockLvgl()) {
    //   dialog_yes_no_open(
    //       "关机", "是否立即关机？",
    //       [](dialog_yes_no_result_t result, void *user_data) {
    //         auto self = static_cast<CustomBoard *>(user_data);
    //         if (result == DIALOG_YES_NO_RESULT_YES) {
    //           self->PowerOff();
    //         } else {
    //           toast_open(2000, "取消关机");
    //         }
    //       },
    //       this);
    //   Display::UnlockLvgl();
    // }
  });
}

void CustomBoard::InitializeSpi() {
  spi_bus_config_t buscfg = {};
  buscfg.mosi_io_num = (gpio_num_t)CONFIG_LCD_SDA_GPIO;
  buscfg.miso_io_num = GPIO_NUM_NC;
  buscfg.sclk_io_num = (gpio_num_t)CONFIG_LCD_CLK_GPIO;
  buscfg.quadwp_io_num = GPIO_NUM_NC;
  buscfg.quadhd_io_num = GPIO_NUM_NC;
  buscfg.max_transfer_sz = 64;
  ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_CH_AUTO));
}

void CustomBoard::InitializeLcdDisplay() {
  esp_lcd_panel_io_handle_t panel_io = nullptr;
  esp_lcd_panel_io_spi_config_t io_config = {};

#if CONFIG_LCD_CS_GPIO == -1 || !defined(CONFIG_LCD_CS_GPIO)
  io_config.cs_gpio_num = GPIO_NUM_NC;
#else
  io_config.cs_gpio_num = (gpio_num_t)CONFIG_LCD_CS_GPIO;
#endif
  io_config.dc_gpio_num = (gpio_num_t)CONFIG_LCD_CD_GPIO;
  io_config.flags.sio_mode = true;
#if CONFIG_LCD_TYPE_ST7789 || CONFIG_LCD_TYPE_ST7789_IDF
  io_config.spi_mode = 3;
  io_config.pclk_hz = 80 * 1000 * 1000;
#else
  io_config.spi_mode = 0;
  io_config.pclk_hz = 40 * 1000 * 1000;
#endif
  io_config.trans_queue_depth = 10;
  io_config.lcd_cmd_bits = 8;
  io_config.lcd_param_bits = 8;
  ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi(SPI2_HOST, &io_config, &panel_io));

  gpio_set_pull_mode((gpio_num_t)CONFIG_LCD_RESET_GPIO,
                     GPIO_PULLUP_ONLY); // 上拉防止误复位

  esp_lcd_panel_dev_config_t panel_config = {};
  panel_config.reset_gpio_num = (gpio_num_t)CONFIG_LCD_RESET_GPIO;
  panel_config.rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB;
  panel_config.bits_per_pixel = 16;
#if CONFIG_LCD_TYPE_ST7789
  ESP_ERROR_CHECK(
      esp_lcd_new_panel_st7789_fix(panel_io, &panel_config, &panel));
#elif CONFIG_LCD_TYPE_NV3030
  ESP_ERROR_CHECK(esp_lcd_new_panel_nv3030(panel_io, &panel_config, &panel));
#elif CONFIG_LCD_TYPE_ST7789_IDF
  ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(panel_io, &panel_config, &panel));
#endif

  // uint8_t param[2];
  // esp_lcd_panel_io_rx_param(panel_io, 0xda, param, 2);
  // ESP_LOGI(TAG, "panel_id: 0x%x, 0x%x", param[0], param[1]);

  esp_lcd_panel_reset(panel);

  esp_lcd_panel_init(panel);
  bool display_invert = false;
  bool display_swap_xy = false;
  bool display_mirror_x = false;
  bool display_mirror_y = false;
#ifdef CONFIG_DISPLAY_INVERT_COLOR
  display_invert = true;
#endif
#ifdef CONFIG_DISPLAY_SWAP_XY
  display_swap_xy = true;
#endif
#ifdef CONFIG_DISPLAY_MIRROR_X
  display_mirror_x = true;
#endif
#ifdef CONFIG_DISPLAY_MIRROR_Y
  display_mirror_y = true;
#endif
  esp_lcd_panel_invert_color(panel, display_invert);
  esp_lcd_panel_swap_xy(panel, display_swap_xy);
  esp_lcd_panel_mirror(panel, display_mirror_x, display_mirror_y);
  display = new XjLcdDisplay(panel_io, panel, CONFIG_DISPLAY_WIDTH,
                             CONFIG_DISPLAY_HEIGHT, CONFIG_DISPLAY_OFFSET_X,
                             CONFIG_DISPLAY_OFFSET_Y, display_mirror_x,
                             display_mirror_y, display_swap_xy);
  esp_register_shutdown_handler([]() {
    // 在重启前关闭屏幕背光，复位屏幕，避免重启过程中屏幕异常显示
    auto &board = CustomBoard::GetInstance();
    board.GetBacklight()->SetBrightness(0);
    vTaskDelay(pdMS_TO_TICKS(200)); // 200ms等待亮度完全黑屏
    std::vector<uint16_t> buffer(CONFIG_DISPLAY_WIDTH,
                                 0x0000); // 黑屏后再刷全黑
    for (int y = 0; y < CONFIG_DISPLAY_HEIGHT; y++) {
      esp_lcd_panel_draw_bitmap(panel, 0, y, CONFIG_DISPLAY_WIDTH, y + 1,
                                buffer.data());
    }
    esp_lcd_panel_disp_on_off(panel, false);
    esp_lcd_panel_reset(panel);
  });
}

void CustomBoard::InitializeBacklight() {
  const gpio_num_t backlight_gpio = (gpio_num_t)CONFIG_LCD_BL_EN_GPIO;
  gpio_set_pull_mode(backlight_gpio, GPIO_PULLUP_PULLDOWN);
  gpio_set_level(backlight_gpio, 0);
#ifdef CONFIG_DISPLAY_BACKLIGHT_OUTPUT_INVERT
  backlight_invert = true;
#else
  bool backlight_invert = false;
#endif
  backlight = new PwmBacklight(backlight_gpio, backlight_invert, 78125);
  backlight->SetBrightness(0);
  // 等到初始化完成才亮背光
  xTaskCreate(
      [](void *arg) {
        auto this_ = (CustomBoard *)arg;
        while (is_board_initialized == false &&
               strcmp(page_get_current_name(), "startup") != 0) {
          vTaskDelay(pdMS_TO_TICKS(40));
        }
        vTaskDelay(pdMS_TO_TICKS(500));
        this_->backlight->RestoreBrightness();
        ESP_LOGW(TAG, "backlight on");
        vTaskDelete(NULL);
      },
      "restore_brightness", 1024 * 3, (void *)this, 1, NULL);
}

void CustomBoard::InitializeCamera() {
  take_photo_mutex_ = xSemaphoreCreateMutex();
  xSemaphoreGive(take_photo_mutex_);
  camera_config_t camera_cfg = {};
  camera_cfg.pin_pwdn = -1;
  camera_cfg.pin_reset = -1;
  camera_cfg.pin_d0 = CONFIG_CAM_D0_GPIO;
  camera_cfg.pin_d1 = CONFIG_CAM_D1_GPIO;
  camera_cfg.pin_d2 = CONFIG_CAM_D2_GPIO;
  camera_cfg.pin_d3 = CONFIG_CAM_D3_GPIO;
  camera_cfg.pin_d4 = CONFIG_CAM_D4_GPIO;
  camera_cfg.pin_d5 = CONFIG_CAM_D5_GPIO;
  camera_cfg.pin_d6 = CONFIG_CAM_D6_GPIO;
  camera_cfg.pin_d7 = CONFIG_CAM_D7_GPIO;
  camera_cfg.pin_xclk = CONFIG_CAM_MCLK_GPIO;
  camera_cfg.pin_pclk = CONFIG_CAM_PCLK_GPIO;
  camera_cfg.pin_href = CONFIG_CAM_HSYNC_GPIO;
  camera_cfg.pin_vsync = CONFIG_CAM_VSYNC_GPIO;
  camera_cfg.pin_sccb_sda = CONFIG_CAM_SDA_GPIO;
  camera_cfg.pin_sccb_scl = CONFIG_CAM_SCL_GPIO;
  camera_cfg.sccb_i2c_port = I2C_NUM_0;
  camera_cfg.xclk_freq_hz = 32 * 1000 * 1000;
  camera_cfg.ledc_timer = LEDC_TIMER_1;
  camera_cfg.ledc_channel = LEDC_CHANNEL_0;
  camera_cfg.pixel_format = PIXFORMAT_RGB565;
  camera_cfg.frame_size = FRAMESIZE_QVGA;
  camera_cfg.jpeg_quality = 0;
  camera_cfg.fb_count = 2;
  camera_cfg.fb_location = CAMERA_FB_IN_PSRAM;
  camera_cfg.grab_mode = CAMERA_GRAB_LATEST;
  zw_camera_ = new ZwCamera(camera_cfg, FRAMESIZE_QVGA, false);
}

void CustomBoard::InitBattery() {
  power_manager_ = new PowerManagerNew((gpio_num_t)CONFIG_BAT_CHARGE_DEC_GPIO,
                                       (gpio_num_t)CONFIG_BAT_DEC_GPIO, 5100,
                                       1000, adc_handle_);
  power_manager_->OnChargingStatusChanged([this](bool charging) {
    if (charging) {
      power_save_timer_->WakeUp();
      power_save_timer_->SetEnabled(false);
    } else {
      power_save_timer_->SetEnabled(true);
    }
  });
  power_manager_->OnLowBatteryStatusChanged([this](bool is_low) {
    if (is_low == false || power_manager_->IsCharging()) {
      return;
    }
    Application::GetInstance().PlaySound(Lang::Sounds::OGG_LOW_BATTERY);
    if (Display::LockLvgl()) {
      toast_open(1500, Lang::Strings::BATTERY_NEED_CHARGE);
      Display::UnlockLvgl();
    }
  });

  power_manager_->OnExtremeLowBatteryStatusChanged([this](bool is_extreme) {
    if (is_extreme == false || power_manager_->IsCharging()) {
      return;
    }
    Application::GetInstance().PlaySound(Lang::Sounds::OGG_LOW_BATTERY);
    xTaskCreate(
        [](void *arg) {
          auto this_ = (CustomBoard *)arg;
          bool should_shutdown = true;
          for (int i = 0; i < 30; i++) {
            if (this_->power_manager_->IsCharging()) {
              should_shutdown = false;
              if (Display::LockLvgl()) {
                toast_open(1500, Lang::Strings::BATTERY_CHARGING_CANCEL_POWER_OFF);
                Display::UnlockLvgl();
              }
              break;
            }
            if (Display::LockLvgl()) {
              toast_open(1500, Lang::Strings::EXTREME_LOW_BATTERY_SHUTDOWN_FORMAT,
                         this_->power_manager_->GetBatteryLevel(), 30 - i);
              Display::UnlockLvgl();
            }
            vTaskDelay(pdMS_TO_TICKS(1000));
          }
          if (should_shutdown) {
            this_->PowerOff();
          }
          vTaskDelete(NULL);
        },
        "shutdown", 1024 * 2, (void *)this, 1, NULL);
  });
}

void CustomBoard::InitializeSdcard() {
  // 如果已经插入sd才进行初始化
  if (zw_sdcard_is_inserted()) {
    // sd卡延迟初始化
    xTaskCreate(
        [](void *arg) {
          vTaskDelay(pdMS_TO_TICKS(300));
          if (zw_sdcard_init() == ESP_OK) {
            auto &zw_music_player = ZwMusicPlayer::GetInstance();
            zw_music_player.UpdateMusicPathList();
          }
          vTaskDelete(NULL);
        },
        "mount_sdcard", 1024 * 3, NULL, 1, NULL);
  }
  zw_sdcard_set_detect_callback([](bool inserted) {
    if (inserted) {
      if (Display::LockLvgl()) {
        toast_open(1500, Lang::Strings::SD_CARD_INSERTED);
        Display::UnlockLvgl();
      }
      if (zw_sdcard_init() == ESP_OK) {
        ZwMusicPlayer::GetInstance().UpdateMusicPathList();
      } else {
        ESP_LOGE(TAG, "SD card init error");
      }
      ESP_LOGI(TAG, "SD card inserted");
    } else {
      zw_sdcard_deinit();
      ZwMusicPlayer::GetInstance().UpdateMusicPathList();
      ESP_LOGI(TAG, "SD card removed");
      if (Display::LockLvgl()) {
        toast_open(1500, Lang::Strings::SD_CARD_REMOVED);
        Display::UnlockLvgl();
      }
    }
    // 不论插入还是拔出，如果当前界面是相册界面，则强制关闭这个界面
    if (strcmp(page_get_current_name(), "gallery") == 0) {
      if (Display::LockLvgl()) {
        page_back();
        Display::UnlockLvgl();
      }
    }
    // 无论插没插入，都要刷新一下图片列表
    system_update_picture_list();
  });
  zw_sdcard_set_on_mount_failed_callback([]() {
    if (Display::LockLvgl()) {
      toast_open(4000, Lang::Strings::SD_CARD_MOUNT_FAILED);
      Display::UnlockLvgl();
    }
  });
}

void CustomBoard::InitializeMusic() {
  auto &zw_music_player = ZwMusicPlayer::GetInstance();
  zw_music_player.InitializeMusic();
}

SemaphoreHandle_t CustomBoard::GetTakePhotoMutex() { return take_photo_mutex_; }

AudioCodec *CustomBoard::GetAudioCodec() { return &audio_codec; }

Display *CustomBoard::GetDisplay() { return display; }

Backlight *CustomBoard::GetBacklight() { return backlight; }

ZwCamera *CustomBoard::GetZwCamera() { return zw_camera_; }

void CustomBoard::OnStateChanged() {
  // is_capturing_mode = false;
  // auto state = Application::GetInstance().GetDeviceState();
  // if (state == kDeviceStateSpeaking || state == kDeviceStateListening) {
  //   if (mp3_player_is_playing()) {
  //     mp3_player_pause();
  //   }
  // }
  is_capturing_mode = false;
  auto state = Application::GetInstance().GetDeviceState();
  // if (state == kDeviceStateIdle) {
  //   g_is_stt_music_command_excuted = false;
  // }
  if (state == kDeviceStateSpeaking || state == kDeviceStateListening) {
    if (mp3_player_is_playing()) {
      ZwMusicPlayer::GetInstance().Pause();
    }
  }
  if (Display::LockLvgl(2000)) {
    auto page_name = page_get_current_name();
    // 设对话状态
    if (strcmp(page_name, "ai_chat") == 0 ||
        strcmp(page_name, "ai_chat_text") == 0) {
      if (ai_chat_floating_is_open()) {
        ai_chat_floating_close();
      }
      std::string status;
      if (state == kDeviceStateIdle) {
        status = Lang::Strings::STANDBY;
      } else if (state == kDeviceStateListening) {
        status = Lang::Strings::LISTENING;
      } else if (state == kDeviceStateSpeaking) {
        status = Lang::Strings::SPEAKING;
      }
      statusbar_set_left_text(status.c_str());
    } else {
      if ((state == kDeviceStateListening || state == kDeviceStateSpeaking) &&
          ai_chat_floating_is_open() == false &&
          strcmp(page_name, "camera_chat") != 0) {
        if (is_wake_up_trigger_by_wake_word_ == false) {
          // 如果是从相册或者拍照页面打开的话，且不是从唤醒词触发的
          if (strcmp(page_name, "gallery") == 0) {
            ai_chat_floating_open_with_chat_text(
                Lang::Strings::AI_CHAT_GALLERY_HINT);
          } else if (strcmp(page_name, "camera") == 0) {
            ai_chat_floating_open_with_chat_text(
                Lang::Strings::AI_CHAT_CAMERA_HINT);
          }
          ESP_LOGI(TAG, "is wake up trigger by wake word: not");
        } else {
          ai_chat_floating_open();
          is_wake_up_trigger_by_wake_word_ = false;
        }
        // if (is_wake_up_trigger_by_wake_word_ == true) {
        //   ai_chat_floating_open();
        //   is_wake_up_trigger_by_wake_word_ = false;
        // }
      } else if (state == kDeviceStateIdle &&
                 ai_chat_floating_is_open() == true) {
        ai_chat_floating_close();
        is_wake_up_trigger_by_wake_word_ = false;
      }
      if (state == kDeviceStateListening) {
        statusbar_set_left_text(Lang::Strings::LISTENING);
      } else if (state == kDeviceStateSpeaking) {
        statusbar_set_left_text(Lang::Strings::SPEAKING);
      }
    }

    // 防止音乐播放后显示说话中
    if (state != kDeviceStateSpeaking &&
        strcmp(statusbar_get_left_text(), Lang::Strings::SPEAKING) == 0) {
      statusbar_set_left_text("");
    }
    Display::UnlockLvgl();
  }
}

bool CustomBoard::GetBatteryLevel(int &level, bool &charging,
                                  bool &discharging) {
  if (power_manager_) {
    auto temp_level = power_manager_->GetBatteryLevel();
    if (temp_level > 10 && temp_level <= 25) {
      temp_level = 25;
    } else if (temp_level >= 26 && temp_level <= 50) {
      temp_level = 50;
    } else if (temp_level >= 51 && temp_level <= 75) {
      temp_level = 75;
    } else if (temp_level >= 76 && temp_level <= 100) {
      temp_level = 100;
    }
    level = temp_level;
    charging = power_manager_->IsCharging();
    discharging = power_manager_->IsDischarging();
    return true;
  } else {
    return Board::GetBatteryLevel(level, charging, discharging);
  }
}

void CustomBoard::StartNetwork() {
  DualNetworkBoard::StartNetwork();

}
