#include "application.h"
#include "board.h"
#include "dual_network_board.h"
#include "display.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include "freertos/idf_additions.h"
#include "freertos/projdefs.h"
#include "portmacro.h"
#include "system_info.h"
#include "audio_codec.h"
#include "mqtt_protocol.h"
#include "time_manager.h"
#include "websocket_protocol.h"
#include "assets/lang_config.h"
#include "mcp_server.h"
#include "assets.h"
#include "iccid_utils.h"
#include "settings.h"
#include "lvgl_theme.h"

#include <cstddef>
#include <cstring>
#include <esp_log.h>
#include <cJSON.h>
#include <driver/gpio.h>
#include <arpa/inet.h>
#include <font_awesome.h>

#include "custom_ota.h"
#include "wifi_station.h"

#ifdef CONFIG_USE_EXTERNAL_APP
extern"C"{
#include "app/page/toast/toast.h"
#include "app/page/page.h"
#include "app/page/dialog_yes_no/dialog_yes_no.h"
#include "app/system.h"
#include "app/page/ota_upgrade/ota_upgrade.h"
LV_FONT_DECLARE(BUILTIN_TEXT_FONT);
}
// #include "esp_lv_adapter.h"
#include "esp_lv_adapter.h"
static std::string activation_message;
const char* system_activation_get_message(){
    return activation_message.c_str();
}
#endif

#define TAG "Application"

static const char* const STATE_STRINGS[] = {
    "unknown",
    "starting",
    "configuring",
    "idle",
    "connecting",
    "listening",
    "speaking",
    "upgrading",
    "activating",
    "audio_testing",
    "fatal_error",
    "game_mode",
    "invalid_state"
};

Application::Application() {
    event_group_ = xEventGroupCreate();

#if CONFIG_USE_DEVICE_AEC && CONFIG_USE_SERVER_AEC
#error "CONFIG_USE_DEVICE_AEC and CONFIG_USE_SERVER_AEC cannot be enabled at the same time"
#elif CONFIG_USE_DEVICE_AEC
    aec_mode_ = kAecOnDeviceSide;
#elif CONFIG_USE_SERVER_AEC
    aec_mode_ = kAecOnServerSide;
#else
    aec_mode_ = kAecOff;
#endif

    esp_timer_create_args_t clock_timer_args = {
        .callback = [](void* arg) {
            Application* app = (Application*)arg;
            xEventGroupSetBits(app->event_group_, MAIN_EVENT_CLOCK_TICK);
        },
        .arg = this,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "clock_timer",
        .skip_unhandled_events = true
    };
    esp_timer_create(&clock_timer_args, &clock_timer_handle_);
}

Application::~Application() {
    if (clock_timer_handle_ != nullptr) {
        esp_timer_stop(clock_timer_handle_);
        esp_timer_delete(clock_timer_handle_);
    }
    vEventGroupDelete(event_group_);
}

void Application::CheckAssetsVersion() {
    auto& board = Board::GetInstance();
    auto display = board.GetDisplay();
    auto& assets = Assets::GetInstance();

    if (!assets.partition_valid()) {
        ESP_LOGW(TAG, "Assets partition is disabled for board %s", BOARD_NAME);
        return;
    }
    
    Settings settings("assets", true);
    // Check if there is a new assets need to be downloaded
    std::string download_url = settings.GetString("download_url");

    if (!download_url.empty()) {
        settings.EraseKey("download_url");

        char message[256];
        snprintf(message, sizeof(message), Lang::Strings::FOUND_NEW_ASSETS, download_url.c_str());
        Alert(Lang::Strings::LOADING_ASSETS, message, "cloud_arrow_down", Lang::Sounds::OGG_UPGRADE);
        
        // Wait for the audio service to be idle for 3 seconds
        vTaskDelay(pdMS_TO_TICKS(3000));
        SetDeviceState(kDeviceStateUpgrading);
        board.SetPowerSaveMode(false);
        display->SetChatMessage("system", Lang::Strings::PLEASE_WAIT);
        is_upgrading = true;
        vTaskDelay(pdMS_TO_TICKS(1000));
        // if (Display::LockLvgl()) {
        //   if (strcmp(page_get_current_name(), "ota_upgrade") != 0) {
        //     page_start("ota_upgrade");
        //   }
        //   Display::UnlockLvgl();
        // }
        bool success = assets.Download(download_url, [display, this](int progress, size_t speed) -> void {
            
            std::thread([display, progress, speed]() {
                char buffer[32];
                snprintf(buffer, sizeof(buffer), "%d%% %uKB/s", progress, speed / 1024);
                // display->SetChatMessage("system", buffer);
                if (Display::LockLvgl()) {
                  if (strcmp(page_get_current_name(), "ota_upgrade") == 0) {
                    ota_upgrade_set_msg_fmt(Lang::Strings::UPDATING_ASSETS_SPEED_FORMAT,
                                            speed / 1024.0f);
                    ota_upgrade_update_progress(progress);
                  } else {
                    page_start("ota_upgrade");
                  }
                  Display::UnlockLvgl();
                }
            }).detach();
        });

        board.SetPowerSaveMode(true);
        vTaskDelay(pdMS_TO_TICKS(1000));
        is_upgrading = false;
        if (!success) {
            Alert(Lang::Strings::ERROR, Lang::Strings::DOWNLOAD_ASSETS_FAILED, "circle_xmark", Lang::Sounds::OGG_EXCLAMATION);
            if (Display::LockLvgl()) {
              Display::OpenToast(2000, Lang::Strings::DOWNLOAD_ASSETS_FAILED);
              if (strcmp(page_get_current_name(), "ota_upgrade") == 0) {
                page_back();
              }
              Display::UnlockLvgl();
            }
            vTaskDelay(pdMS_TO_TICKS(2000));
            return;
        }
        if(success){
            if(display->Lock(5000)){
                display->ShowNotification(Lang::Strings::UPDATE_DONE_REBOOTING, 3000);
                display->Unlock();
            }
            vTaskDelay(pdMS_TO_TICKS(2000));
            Reboot();
        }
    }

    // Apply assets
    // assets.Apply();
    display->SetChatMessage("system", "");
    // display->SetEmotion("microchip_ai");
}

void Application::CheckNewVersion(Ota& ota) {
    const int MAX_RETRY = 10;
    int retry_count = 0;
    int retry_delay = 10; // 初始重试延迟为10秒

#ifdef CONFIG_USE_CUSTOM_OTA
    CustomOta& custom_ota = GetCustomOta();
    for(int i = 0; i < 3; i++){ // 重试3次
        if(custom_ota.CheckVersion()==false){
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }
        break;
    }
    
    // 如果有新版本且不是强制更新，则提示升级
    if (custom_ota.HasNewVersion() && !custom_ota.forced()) {
      if (Display::LockLvgl(5000)) {
        // toast_open(12000, "检测到新版本%s，请快速按6下开关机键进入升级模式",
        //            custom_ota.GetFirmwareVersion().c_str());‘
        char toast_msg[128];
        snprintf(toast_msg, sizeof(toast_msg),
                 Lang::Strings::NEW_VERSION_UPGRADE_PROMPT_FORMAT,
                 custom_ota.GetFirmwareVersion().c_str());
        dialog_yes_no_open(
            Lang::Strings::SYSTEM_UPDATE, toast_msg,
            [](dialog_yes_no_result_t result, void *user_data) {
              if (result == DIALOG_YES_NO_RESULT_YES) {
                ESP_LOGI(TAG, "Start upgrade");
                xTaskCreate(
                    [](void *arg) {
                      if (Application::GetInstance().GetIsUpgrading() ||
                          Application::GetInstance().GetIsAssetsUpgrading()) {
                        if (Display::LockLvgl()) {
                          toast_open(2000, Lang::Strings::WAIT_UPGRADE_DONE);
                          Display::UnlockLvgl();
                        }
                        vTaskDelete(NULL);
                        return;
                      }
                      // ESP_LOGI(TAG, "Start upgrade, 2");
                      vTaskDelay(pdMS_TO_TICKS(200));
                      auto &app = Application::GetInstance();
                      app.CheckNewVersionForCustom();
                      //   ESP_LOGI(TAG, "Start upgrade, 3");
                      vTaskDelete(NULL);
                    },
                    "dialog_start_ota", 1024 * 4, NULL, 1, NULL);
                // ESP_LOGI(TAG, "Start upgrade, 1");
              }
            },
            NULL);
        Display::UnlockLvgl();
      }
      for (int i = 0; i < 3; i++) { // 重试3次
        if (ota.CheckVersion() == false) {
          vTaskDelay(pdMS_TO_TICKS(1000));
          continue;
        }
        break;
      }
    //   return;
    }
#endif

    auto& board = Board::GetInstance();
    while (true) {
        SetDeviceState(kDeviceStateActivating);
        auto display = board.GetDisplay();
        display->SetStatus(Lang::Strings::CHECKING_NEW_VERSION);

        if (!ota.CheckVersion()) {
            retry_count++;
            if (retry_count >= MAX_RETRY) {
                ESP_LOGE(TAG, "Too many retries, exit version check");
                return;
            }

            char buffer[256];
            snprintf(buffer, sizeof(buffer), Lang::Strings::CHECK_NEW_VERSION_FAILED, retry_delay, ota.GetCheckVersionUrl().c_str());
            Alert(Lang::Strings::ERROR, buffer, "cloud_slash", Lang::Sounds::OGG_EXCLAMATION);

            ESP_LOGW(TAG, "Check new version failed, retry in %d seconds (%d/%d)", retry_delay, retry_count, MAX_RETRY);
            for (int i = 0; i < retry_delay; i++) {
                vTaskDelay(pdMS_TO_TICKS(1000));
                if (device_state_ == kDeviceStateIdle) {
                    break;
                }
            }
            retry_delay *= 2; // 每次重试后延迟时间翻倍
            if (retry_count >=
                5) { // 重试了5次都尝试失败的时候，则提示网络可能有问题
              auto &board = Board::GetInstance();
              if (board.GetBoardType() == "ml307") {
                if (Display::LockLvgl()) {
                  Settings settings("board");
                  std::string iccid = settings.GetString(
                      "iccid"); // 通过设置获取而不是板子强制转换，防止是dualboard
                  iccid = NormalizeIccid(std::move(iccid));
                  auto msg =
                      std::string(Lang::Strings::SERVER_RETRY_4G_FAILED_PREFIX) +
                      iccid + "\n" +
                      Lang::Strings::SERVER_RETRY_4G_FAILED_SUFFIX;
                  dialog_yes_no_open_ex(
                      Lang::Strings::TIP, msg.c_str(), Lang::Strings::OK, NULL,
                      [](dialog_yes_no_result_t, void *) {}, NULL);
                  Display::UnlockLvgl();
                }
              } else if (board.GetBoardType() == "wifi") {
                if (Display::LockLvgl()) {
                  auto msg = std::string(Lang::Strings::SERVER_RETRY_WIFI_FAILED_PREFIX) +
                             WifiStation::GetInstance().GetSsid() +
                             "\n" + Lang::Strings::CONTACT_SUPPORT;
                  dialog_yes_no_open_ex(
                      Lang::Strings::TIP, msg.c_str(), Lang::Strings::OK, NULL,
                      [](dialog_yes_no_result_t, void *) {}, NULL);
                  Display::UnlockLvgl();
                }
              }
            }
            continue;
        }
        retry_count = 0;
        retry_delay = 10; // 重置重试延迟时间
#ifdef CONFIG_USE_CUSTOM_OTA
        if (ota.HasNewVersion() || (custom_ota.HasNewVersion() && custom_ota.forced())) {
            Ota *_ota = nullptr;
            if(ota.HasNewVersion()){
                _ota = &ota;
            }else{
                _ota = &custom_ota;
            }
#else
        if (ota.HasNewVersion()){
            Ota *_ota = &ota;
#endif
            if (UpgradeFirmware(*_ota)) {
                return; // This line will never be reached after reboot
            }
            // If upgrade failed, continue to normal operation (don't break, just fall through)
        }

        // No new version, mark the current version as valid
        ota.MarkCurrentVersionValid();
        if (!ota.HasActivationCode() && !ota.HasActivationChallenge()) {
            xEventGroupSetBits(event_group_, MAIN_EVENT_CHECK_NEW_VERSION_DONE);
            // Exit the loop if done checking new version
            break;
        }

        display->SetStatus(Lang::Strings::ACTIVATION);
        // Activation code is shown to the user and waiting for the user to input
        if (ota.HasActivationCode()) {
            ShowActivationCode(ota.GetActivationCode(), ota.GetActivationMessage());
        }

        // This will block the loop until the activation is done or timeout
        for (int i = 0; i < 10; ++i) {
            ESP_LOGI(TAG, "Activating... %d/%d", i + 1, 10);
            esp_err_t err = ota.Activate();
            if (err == ESP_OK) {
                xEventGroupSetBits(event_group_, MAIN_EVENT_CHECK_NEW_VERSION_DONE);
                break;
            } else if (err == ESP_ERR_TIMEOUT) {
                vTaskDelay(pdMS_TO_TICKS(3000));
            } else {
                vTaskDelay(pdMS_TO_TICKS(10000));
            }
            if (device_state_ == kDeviceStateIdle) {
              if (Display::LockLvgl(1000)) {
                if (strcmp(page_get_current_name(), "activation") == 0) {
                  page_back();
                }
                Display::UnlockLvgl();
              }
              break;
            }
        }
    }
}

#ifdef CONFIG_USE_CUSTOM_OTA
void Application::CheckNewVersionForCustom() {
    
    auto& board = Board::GetInstance();
    auto display = board.GetDisplay();

    // if(protocol_){
    //     protocol_->EnableAutoReconnect(false);
    // }
    if (device_state_ == kDeviceStateSpeaking) {
      ToggleChatState();
      do {
        vTaskDelay(pdMS_TO_TICKS(300));
      } while (GetDeviceState() != kDeviceStateListening);
    }
    if (device_state_ == kDeviceStateListening) {
      ToggleChatState();
    }
    // 让它变成idle模式后才检查，防止在setuphttp的时候mqtt断开
    do {
      vTaskDelay(pdMS_TO_TICKS(3000));
    } while (GetDeviceState() != kDeviceStateIdle);

    if (Display::LockLvgl()) {
        Display::OpenToast(6000, Lang::Strings::CHECKING_UPDATE);
        Display::UnlockLvgl();
    }
    
    CustomOta custom_ota = GetCustomOta();
    custom_ota.CheckVersion();
  
    if (custom_ota.HasNewVersion()) {
        ESP_LOGI(TAG, "has new version");
        Close();
        vTaskDelay(pdMS_TO_TICKS(200));
        // Alert(Lang::Strings::OTA_UPGRADE, Lang::Strings::UPGRADING, "happy", Lang::Sounds::OGG_UPGRADE);
        // Wait for the chat state to be idle
        // do {
        //     vTaskDelay(pdMS_TO_TICKS(3000));
        // } while (GetDeviceState() != kDeviceStateIdle);

        // Use main task to do the upgrade, not cancelable
        SetDeviceState(kDeviceStateUpgrading);
        
        // display->SetIcon(FONT_AWESOME_DOWNLOAD);
        std::string message = std::string(Lang::Strings::NEW_VERSION) + custom_ota.GetFirmwareVersion();
        display->SetChatMessage("system", message.c_str());

        board.SetPowerSaveMode(false);
        audio_service_.Stop();
        vTaskDelay(pdMS_TO_TICKS(500));

        ota_start_time = xTaskGetTickCount();
        is_upgrading = true;
        // if (Display::LockLvgl()) {
        //   if (strcmp(page_get_current_name(), "ota_upgrade") != 0) {
        //     page_start("ota_upgrade");
        //   }
        //   Display::UnlockLvgl();
        // }
        bool upgrade_success = custom_ota.StartUpgrade(
            [this](int progress, size_t speed) {
              if (xTaskGetTickCount() - ota_start_time >= pdMS_TO_TICKS(1000)) {
                ota_start_time = xTaskGetTickCount();
                xTaskCreate(
                    [](void *arg) {
                      auto tuple = (std::tuple<int, size_t> *)arg;
                      if (Display::LockLvgl()) {
                        // toast_open(20000,
                        //            "正在升级系统:%u%%\n下"
                        //            "%uB/s\n请等待升级完成!",
                        //            std::get<0>(*tuple), std::get<1>(*tuple));
                        toast_force_close();
                        if (strcmp(page_get_current_name(), "ota_upgrade") ==
                            0) {
                          ota_upgrade_set_msg_fmt(Lang::Strings::UPGRADING_SPEED_FORMAT,(std::get<1>(*tuple))/1024.0f);
                          ota_upgrade_update_progress(std::get<0>(*tuple));
                        }else{
                            page_start("ota_upgrade");
                        }
                        Display::UnlockLvgl();
                      }
                      delete tuple;
                      vTaskDelete(NULL);
                    },
                    "toast_update", 1024 * 2,
                    new std::tuple<int, size_t>(progress, speed), 1, NULL);
              }
            });
        is_upgrading = false;
        if (!upgrade_success) {
            // Upgrade failed, restart audio service and continue running
            ESP_LOGE(TAG, "Firmware upgrade failed, restarting audio service and continuing operation...");
            audio_service_.Start(); // Restart audio service
            board.SetPowerSaveMode(true); // Restore power save mode
            Alert(Lang::Strings::ERROR, Lang::Strings::UPGRADE_FAILED, "sad", Lang::Sounds::OGG_EXCLAMATION);
            vTaskDelay(pdMS_TO_TICKS(3000));
            // Continue to normal operation (don't break, just fall through)
            if (Display::LockLvgl()) {
              if (strcmp(page_get_current_name(), "ota_upgrade") == 0) {
                ota_upgrade_set_msg_fmt(Lang::Strings::UPGRADE_FAILED_REBOOT_HINT);
              }
              Display::UnlockLvgl();
            }
        } else {
          // Upgrade success, ask if reboot immediately
          if (Display::LockLvgl()) {
            toast_force_close();
            if (Display::LockLvgl()) {
              if (strcmp(page_get_current_name(), "ota_upgrade") == 0) {
                ota_upgrade_set_msg_fmt(
                    Lang::Strings::UPGRADE_SUCCESS_REBOOT_HINT);
                ota_upgrade_update_progress(100);
              }
              Display::UnlockLvgl();
            }
            dialog_yes_no_open(
                Lang::Strings::UPGRADE_SUCCESS, Lang::Strings::REBOOT_TO_NEW_VERSION_PROMPT,
                [](dialog_yes_no_result_t result, void *user_data) {
                  auto app = (Application*)user_data;
                  if (result == DIALOG_YES_NO_RESULT_YES) {
                    ESP_LOGI(TAG, "Firmware upgrade successful, rebooting...");
                    auto display = Board::GetInstance().GetDisplay();
                    display->SetChatMessage("system", Lang::Strings::REBOOTING_SYSTEM);
                    vTaskDelay(
                        pdMS_TO_TICKS(1000)); // Brief pause to show message
                    app->Reboot();
                  }
                },
                this);
            Display::UnlockLvgl();
          }
          return; // This line will never be reached after reboot
        }
    }else{
        ESP_LOGI(TAG, "not new version");
        Close();
        vTaskDelay(pdMS_TO_TICKS(200));
        std::string hint = Lang::Strings::VERSION;
        hint += ": ";
        hint += custom_ota.GetCurrentVersion();
        hint += "\n";
        hint += Lang::Strings::NEW_VERSION;
        hint += ": ";
        hint += custom_ota.GetFirmwareVersion();
        hint += "\n";
        // std::string_view sound;
        Alert(Lang::Strings::OTA_UPGRADE, hint.c_str(), "happy", Lang::Sounds::OGG_SUCCESS);
    }
}

void Application::StartCheckNewVersionForCustom() {
    if(custom_ota_task_is_start){
        ESP_LOGI(TAG, "NewVersionForCustom is start");
        return;
    }
    
    custom_ota_task_is_start = true;

    xTaskCreate([](void* arg) {
        Application* app = (Application*)arg;
        app->CheckNewVersionForCustom();
        app->custom_ota_task_is_start = false;
        vTaskDelete(NULL);
#ifdef CONFIG_IDF_TARGET_ESP32C2
    }, "custom_ota", 4096, this, 2, nullptr);
#else
    }, "custom_ota", 4096 * 2, this, 2, nullptr);
#endif
}
#endif

void Application::ShowActivationCode(const std::string& code, const std::string& message) {
    struct digit_sound {
        char digit;
        const std::string_view& sound;
    };
    static const std::array<digit_sound, 10> digit_sounds{{
        digit_sound{'0', Lang::Sounds::OGG_0},
        digit_sound{'1', Lang::Sounds::OGG_1}, 
        digit_sound{'2', Lang::Sounds::OGG_2},
        digit_sound{'3', Lang::Sounds::OGG_3},
        digit_sound{'4', Lang::Sounds::OGG_4},
        digit_sound{'5', Lang::Sounds::OGG_5},
        digit_sound{'6', Lang::Sounds::OGG_6},
        digit_sound{'7', Lang::Sounds::OGG_7},
        digit_sound{'8', Lang::Sounds::OGG_8},
        digit_sound{'9', Lang::Sounds::OGG_9}
    }};

    char localized_message[256];
    snprintf(localized_message, sizeof(localized_message),
             Lang::Strings::ACTIVATION_MESSAGE_FORMAT, code.c_str());

    // This sentence uses 9KB of SRAM, so we need to wait for it to finish
    Alert(Lang::Strings::ACTIVATION, localized_message, "link", Lang::Sounds::OGG_ACTIVATION);

#ifdef CONFIG_USE_EXTERNAL_APP
    auto display = Board::GetInstance().GetDisplay();
    if (display->Lock()) {
        // The server hint may already end with a code. Use the code field as
        // the source of truth, and keep only the preceding hint/address.
        std::string activation_hint = message;
        auto hint_end = activation_hint.find_last_not_of(" \t\r\n");
        activation_hint.erase(hint_end == std::string::npos ? 0 : hint_end + 1);
        auto separator = activation_hint.find_last_of(" \t\r\n");
        auto token_start = separator == std::string::npos ? 0 : separator + 1;
        if (activation_hint.size() - token_start == code.size() &&
            activation_hint.find_first_not_of("0123456789", token_start) == std::string::npos) {
            activation_hint.erase(token_start);
            hint_end = activation_hint.find_last_not_of(" \t\r\n");
            activation_hint.erase(hint_end == std::string::npos ? 0 : hint_end + 1);
        }
        activation_message = code;
        if (!activation_hint.empty()) {
            activation_message += "\n\n" + activation_hint;
        }
        if (strcmp(page_get_current_name(), "activation") != 0 && strcmp(page_get_current_name(), "test_mode") != 0) {
          page_start("activation");
        }
        display->Unlock();
    }
#endif

    for (const auto& digit : code) {
        auto it = std::find_if(digit_sounds.begin(), digit_sounds.end(),
            [digit](const digit_sound& ds) { return ds.digit == digit; });
        if (it != digit_sounds.end()) {
            audio_service_.PlaySound(it->sound);
        }
    }
}

void Application::Alert(const char* status, const char* message, const char* emotion, const std::string_view& sound) {
    ESP_LOGW(TAG, "Alert [%s] %s: %s", emotion, status, message);
    auto display = Board::GetInstance().GetDisplay();
    display->SetStatus(status);
    display->SetEmotion(emotion);
    display->SetChatMessage("system", message);
#ifdef CONFIG_USE_EXTERNAL_APP
    if (Display::LockLvgl()) {
      toast_open(5000,
                 (std::string(status) + "\n" + std::string(message)).c_str());
      Display::UnlockLvgl();
    }
#endif
    if (!sound.empty()) {
        audio_service_.PlaySound(sound);
    }
}

void Application::DismissAlert() {
    if (device_state_ == kDeviceStateIdle) {
        auto display = Board::GetInstance().GetDisplay();
        display->SetStatus(Lang::Strings::STANDBY);
        display->SetEmotion("neutral");
        display->SetChatMessage("system", "");
    }
}

void Application::ToggleChatState() {
    if (device_state_ == kDeviceStateActivating) {
        SetDeviceState(kDeviceStateIdle);
        return;
    } 
#ifdef CONFIG_USE_AUDIO_TEST
    else if (device_state_ == kDeviceStateWifiConfiguring) {
        audio_service_.EnableAudioTesting(true);
        SetDeviceState(kDeviceStateAudioTesting);
        return;
    } else if (device_state_ == kDeviceStateAudioTesting) {
        audio_service_.EnableAudioTesting(false);
        SetDeviceState(kDeviceStateWifiConfiguring);
        return;
    }
#endif

    if (!protocol_) {
        ESP_LOGE(TAG, "Protocol not initialized");
        return;
    }

    if (device_state_ == kDeviceStateIdle) {
        Schedule([this]() {
            if (!EnsureAudioChannelReady(false)) {
                return;
            }
            SetListeningMode(aec_mode_ == kAecOff ? kListeningModeAutoStop : kListeningModeRealtime);
        });
    } else if (device_state_ == kDeviceStateSpeaking) {
        Schedule([this]() {
            AbortSpeaking(kAbortReasonNone);
        });
    } else if (device_state_ == kDeviceStateListening) {
        Schedule([this]() {
            protocol_->CloseAudioChannel();
        });
    }
}

void Application::StartListening() {
    if (device_state_ == kDeviceStateActivating) {
        SetDeviceState(kDeviceStateIdle);
        return;
    } else if (device_state_ == kDeviceStateWifiConfiguring) {
        audio_service_.EnableAudioTesting(true);
        SetDeviceState(kDeviceStateAudioTesting);
        return;
    }

    if (!protocol_) {
        ESP_LOGE(TAG, "Protocol not initialized");
        return;
    }
    
    if (device_state_ == kDeviceStateIdle) {
        Schedule([this]() {
            if (!EnsureAudioChannelReady(false)) {
                return;
            }
            SetListeningMode(kListeningModeManualStop);
        });
    } else if (device_state_ == kDeviceStateSpeaking) {
        Schedule([this]() {
            AbortSpeaking(kAbortReasonNone);
            SetListeningMode(kListeningModeManualStop);
        });
    }
}

void Application::StopListening() {
    if (device_state_ == kDeviceStateAudioTesting) {
        audio_service_.EnableAudioTesting(false);
        SetDeviceState(kDeviceStateWifiConfiguring);
        return;
    }

    const std::array<int, 3> valid_states = {
        kDeviceStateListening,
        kDeviceStateSpeaking,
        kDeviceStateIdle,
    };
    // If not valid, do nothing
    if (std::find(valid_states.begin(), valid_states.end(), device_state_) == valid_states.end()) {
        return;
    }

    Schedule([this]() {
        if (device_state_ == kDeviceStateListening) {
            protocol_->SendStopListening();
            SetDeviceState(kDeviceStateIdle);
        }
    });
}

void Application::Start() {
    Settings settings("assets", false);
    std::string download_url = settings.GetString("download_url"); //如果有地址的话，说明这次的启动是更新资源
    if(download_url.empty()==false){
        is_assets_upgrading = true;
    }

    auto& time_manager = TimeManager::GetInstance();
    time_manager.LoadTimeSettings();

    auto& board = Board::GetInstance();

    if(is_assets_upgrading == false){
        Assets::GetInstance().Apply();
        esp_timer_handle_t timer;
        esp_timer_create_args_t timer_args = {
            .callback =
                [](void *arg) {
                  if (Assets::GetInstance().unsupported_multinet_model()) {
                    Display::OpenToastProtected(
                        4000,
                        "multinet模型支持暂不稳定，请使用wakenet模型");
                  }

                  bool text_font_found = false;
                  void *index_json = nullptr;
                  size_t index_json_size = 0;
                  Assets::GetInstance().GetAssetData("index.json", index_json,
                                                     index_json_size);
                  bool index_json_found = Assets::GetInstance().GetAssetData(
                      "index.json", index_json, index_json_size);
                  if (index_json != nullptr || index_json_found) {
                    cJSON *root = cJSON_ParseWithLength(
                        (const char *)index_json, index_json_size);
                    if (root) {
                      cJSON *text_font_item =
                          cJSON_GetObjectItem(root, "text_font");
                      if (text_font_item && cJSON_IsString(text_font_item)) {
                        text_font_found = true;
                      }
                      cJSON_Delete(root);
                    }
                  }
                  if (text_font_found == false ||
                      system_get_text_font() == &BUILTIN_TEXT_FONT) {
                    if (Display::LockLvgl(5000)) {
                      dialog_yes_no_open_ex(
                          "字体缺失",
                          "当前使用基础字体，部分文本可能显示异常，请到小智后"
                          "台配置字体",
                          "知道了", NULL,
                          [](dialog_yes_no_result_t result, void *user_data) {},
                          NULL);
                      Display::UnlockLvgl();
                    }
                  }
                },
            .arg = this,
            .dispatch_method = ESP_TIMER_TASK,
            .name = "check_assets_oneshot",
            .skip_unhandled_events = true};
        esp_timer_create(&timer_args, &timer);
        esp_timer_start_once(timer, 3000000);
    }

    SetDeviceState(kDeviceStateStarting);

    /* Setup the display */
    auto display = board.GetDisplay();

    // Print board name/version info
    display->SetChatMessage("system", SystemInfo::GetUserAgent().c_str());

    /* Setup the audio service */
    auto codec = board.GetAudioCodec();
    audio_service_.Initialize(codec);
    audio_service_.Start();

    AudioServiceCallbacks callbacks;
    callbacks.on_send_queue_available = [this]() {
        xEventGroupSetBits(event_group_, MAIN_EVENT_SEND_AUDIO);
    };
    callbacks.on_wake_word_detected = [this](const std::string& wake_word) {
        xEventGroupSetBits(event_group_, MAIN_EVENT_WAKE_WORD_DETECTED);
    };
    callbacks.on_vad_change = [this](bool speaking) {
        xEventGroupSetBits(event_group_, MAIN_EVENT_VAD_CHANGE);
    };
    audio_service_.SetCallbacks(callbacks);

    // Start the main event loop task with priority 3
    xTaskCreate([](void* arg) {
        ((Application*)arg)->MainEventLoop();
        vTaskDelete(NULL);
    }, "main_event_loop", 2048 * 4, this, 3, &main_event_loop_task_handle_);

    /* Start the clock timer to update the status bar */
    esp_timer_start_periodic(clock_timer_handle_, 1000000);

    auto settings_test = Settings("test_mode", true);
    if (settings_test.GetBool("onoff", false) ==
        true) { // 如果是测试模式，则不要开网络或配网
      settings_test.SetBool("onoff", false);
      xTaskCreate(
          [](void *arg) {
            // 检查是否处于ai_chat页面，这是为了检查页面是否已经初始化完成
            while (1) {
              bool is_ai_chat = false;
              if (Display::LockLvgl()) {
                is_ai_chat = (strcmp(page_get_current_name(), "ai_chat") == 0);
                Display::UnlockLvgl();
              }
              vTaskDelay(pdMS_TO_TICKS(200));
              if (is_ai_chat) {
                break;
              }
            }

            if (Display::LockLvgl()) {
              toast_open(2000, Lang::Strings::ENTER_TEST_MODE);
              page_start("test_mode");
              Display::UnlockLvgl();
            }
            vTaskDelete(NULL);
          },
          "test_mode", 2048, NULL, 5, NULL);
      Settings settings("network", true);
      int network_type =
          settings.GetInt("type", (int32_t)NetworkType::WIFI);
      auto type = (network_type == 1) ? NetworkType::ML307 : NetworkType::WIFI;
      ESP_LOGI(TAG, "Network type: %s", type == NetworkType::WIFI ? "WIFI" : "ML307");
      if (type == NetworkType::WIFI) {
        // 如果是wifi模式，则阻塞，防止执行下面的代码
        while (1) {
          vTaskDelay(pdMS_TO_TICKS(1000));
        }
      }
    }

    /* Wait for the network to be ready */
    board.StartNetwork();

    // Update the status bar immediately to show the network state
    display->UpdateStatusBar(true);

    // Check for new assets version
    CheckAssetsVersion();

    // Check for new firmware version or get the MQTT broker address
    Ota ota;
    CheckNewVersion(ota);

    // Initialize the protocol
    display->SetStatus(Lang::Strings::LOADING_PROTOCOL);

    // Add MCP common tools before initializing the protocol
    auto& mcp_server = McpServer::GetInstance();
    mcp_server.AddCommonTools();
    mcp_server.AddUserOnlyTools();

#ifdef CONFIG_CONNECTION_FORCE_FIXED_WEBSOCKET
    protocol_ = std::make_unique<WebsocketProtocol>();
#else
    if (ota.HasMqttConfig()) {
        protocol_ = std::make_unique<MqttProtocol>();
    } else if (ota.HasWebsocketConfig()) {
        protocol_ = std::make_unique<WebsocketProtocol>();
    } else {
        ESP_LOGW(TAG, "No protocol specified in the OTA config, using MQTT");
        protocol_ = std::make_unique<MqttProtocol>();
    }
#endif

    protocol_->OnConnected([this]() {
      // MQTT callbacks run on a network task. Notify from the application task,
      // and announce only the first connection so recovery cannot interrupt
      // music or an ongoing conversation with another connection sound.
      Schedule([this]() {
        DismissAlert();
        if (!server_connected_announced_) {
          server_connected_announced_ = true;
          Display::OpenToastProtected(2000, Lang::Strings::SERVER_CONNECTED);
          PlaySound(Lang::Sounds::OGG_SERVER_CONNECTED);
        } else {
          ESP_LOGI(TAG, "Server connection restored");
        }
        if (protocol_ && (device_state_ == kDeviceStateUnknown ||
            device_state_ == kDeviceStateStarting ||
            device_state_ == kDeviceStateActivating)) {
          SetDeviceState(kDeviceStateIdle);
        }
      });
    });

    // Fix: Register OnDisconnected callback to clean up state on MQTT disconnect
    protocol_->OnDisconnected([this, &board]() {
      ESP_LOGI(TAG, "Protocol disconnected, cleaning up state");
      Schedule([this, &board]() {
        // The protocol may already have been released for reboot/OTA.
        if (!protocol_ || (device_state_ != kDeviceStateIdle &&
            device_state_ != kDeviceStateConnecting &&
            device_state_ != kDeviceStateListening &&
            device_state_ != kDeviceStateSpeaking)) {
          return;
        }
        // Close audio channel if still open
        if (protocol_->IsAudioChannelOpened()) {
          protocol_->CloseAudioChannel();
        }
        aborted_ = true;
        tts_start_pending_ = false;
        audio_service_.ResetDecoder();
        SetDeviceState(kDeviceStateIdle);
        board.SetPowerSaveMode(true);
      });
    });

    protocol_->OnNetworkError([this](const std::string& message) {
        last_error_message_ = message;
        xEventGroupSetBits(event_group_, MAIN_EVENT_ERROR);
        PlaySound(Lang::Sounds::OGG_SERVER_CONNECT_FAILED);
        Display::OpenToastProtected(2000, Lang::Strings::SERVER_CONNECT_FAILED);
    });
    protocol_->OnIncomingAudio([this](std::unique_ptr<AudioStreamPacket> packet) {
        if (!aborted_ && (device_state_ == kDeviceStateSpeaking || tts_start_pending_)) {
            audio_service_.PushPacketToDecodeQueue(std::move(packet));
        }
    });
    protocol_->OnAudioChannelOpened([this, codec, &board]() {
        board.SetPowerSaveMode(false);
        if (protocol_->server_sample_rate() != codec->output_sample_rate()) {
            ESP_LOGW(TAG, "Server sample rate %d does not match device output sample rate %d, resampling may cause distortion",
                protocol_->server_sample_rate(), codec->output_sample_rate());
        }
    });
    protocol_->OnAudioChannelClosed([this, &board]() {
        board.SetPowerSaveMode(true);
        Schedule([this]() {
            // A close notification can outlive its session while a button or
            // wake word opens the next one. Keep the new conversation's state.
            if (!protocol_ || protocol_->IsAudioChannelOpened() ||
                (device_state_ != kDeviceStateIdle &&
                 device_state_ != kDeviceStateConnecting &&
                 device_state_ != kDeviceStateListening &&
                 device_state_ != kDeviceStateSpeaking)) {
                return;
            }
            auto display = Board::GetInstance().GetDisplay();
            display->SetChatMessage("system", "");
            SetDeviceState(kDeviceStateIdle);
        });
    });
    protocol_->OnIncomingJson([this, display](const cJSON* root) {
        // Parse JSON data
        auto type = cJSON_GetObjectItem(root, "type");
        if (strcmp(type->valuestring, "tts") == 0) {
            auto state = cJSON_GetObjectItem(root, "state");
            if (strcmp(state->valuestring, "start") == 0) {
                if (device_state_ == kDeviceStateIdle || device_state_ == kDeviceStateListening) {
                    tts_start_pending_ = true;
                    audio_service_.ResetDecoder();
                }
                Schedule([this]() {
                    if (!protocol_ || !protocol_->IsAudioChannelOpened()) {
                        tts_start_pending_ = false;
                        return;
                    }
                    aborted_ = false;
                    if (device_state_ == kDeviceStateIdle || device_state_ == kDeviceStateListening) {
                        SetDeviceState(kDeviceStateSpeaking);
#if (defined(CONFIG_SPEAKING_FIRST_MUTE_TIME) && CONFIG_SPEAKING_FIRST_MUTE_TIME > 0)
                        audio_service_.PushMuteAudio(CONFIG_SPEAKING_FIRST_MUTE_TIME);
#endif
                    }
                    tts_start_pending_ = false;
                });
            } else if (strcmp(state->valuestring, "stop") == 0) {
                Schedule([this]() {
                    tts_start_pending_ = false;
                    if (device_state_ == kDeviceStateSpeaking) {
                        if (listening_mode_ == kListeningModeManualStop) {
                            SetDeviceState(kDeviceStateIdle);
                        } else {
                            if (aborted_) {
                                SetDeviceState(kDeviceStateListening);
                            } else {
                                Schedule([this]() {
                                    bool wait = false;
                                    if(!aborted_){
                                        wait = true;
                                        audio_service_.WaitForPlayCompletion(1000);
                                    }
                                    if(device_state_ == kDeviceStateSpeaking && (!wait || (wait && !aborted_))){
                                        SetDeviceState(kDeviceStateListening);
                                    }
                                });
                            }
                        }
                    }
                });
            } else if (strcmp(state->valuestring, "sentence_start") == 0) {
                auto text = cJSON_GetObjectItem(root, "text");
                if (cJSON_IsString(text)) {
                    ESP_LOGI(TAG, "<< %s", text->valuestring);
                    Schedule([this, display, message = std::string(text->valuestring)]() {
                        display->SetChatMessage("assistant", message.c_str());
                    });
                }
            }
        } else if (strcmp(type->valuestring, "stt") == 0) {
            auto text = cJSON_GetObjectItem(root, "text");
            if (cJSON_IsString(text)) {
                ESP_LOGI(TAG, ">> %s", text->valuestring);
                Schedule([this, display, message = std::string(text->valuestring)]() {
                    display->SetChatMessage("user", message.c_str());
                });
            }
        } else if (strcmp(type->valuestring, "llm") == 0) {
            auto emotion = cJSON_GetObjectItem(root, "emotion");
            if (cJSON_IsString(emotion)) {
                Schedule([this, display, emotion_str = std::string(emotion->valuestring)]() {
                    display->SetEmotion(emotion_str.c_str());
                });
            }
        } else if (strcmp(type->valuestring, "mcp") == 0) {
            auto payload = cJSON_GetObjectItem(root, "payload");
            if (cJSON_IsObject(payload)) {
                McpServer::GetInstance().ParseMessage(payload);
            }
        } else if (strcmp(type->valuestring, "system") == 0) {
            auto command = cJSON_GetObjectItem(root, "command");
            if (cJSON_IsString(command)) {
                ESP_LOGI(TAG, "System command: %s", command->valuestring);
                if (strcmp(command->valuestring, "reboot") == 0) {
                    // Do a reboot if user requests a OTA update
                    Schedule([this]() {
                        Reboot();
                    });
                } else {
                    ESP_LOGW(TAG, "Unknown system command: %s", command->valuestring);
                }
            }
        } else if (strcmp(type->valuestring, "alert") == 0) {
            auto status = cJSON_GetObjectItem(root, "status");
            auto message = cJSON_GetObjectItem(root, "message");
            auto emotion = cJSON_GetObjectItem(root, "emotion");
            if (cJSON_IsString(status) && cJSON_IsString(message) && cJSON_IsString(emotion)) {
                Alert(status->valuestring, message->valuestring, emotion->valuestring, Lang::Sounds::OGG_VIBRATION);
            } else {
                ESP_LOGW(TAG, "Alert command requires status, message and emotion");
            }
#if CONFIG_RECEIVE_CUSTOM_MESSAGE
        } else if (strcmp(type->valuestring, "custom") == 0) {
            auto payload = cJSON_GetObjectItem(root, "payload");
            ESP_LOGI(TAG, "Received custom message: %s", cJSON_PrintUnformatted(root));
            if (cJSON_IsObject(payload)) {
                Schedule([this, display, payload_str = std::string(cJSON_PrintUnformatted(payload))]() {
                    display->SetChatMessage("system", payload_str.c_str());
                });
            } else {
                ESP_LOGW(TAG, "Invalid custom message format: missing payload");
            }
#endif
        } else {
            ESP_LOGW(TAG, "Unknown message type: %s", type->valuestring);
        }
    });
    bool protocol_started = protocol_->Start();

    SystemInfo::PrintHeapStats();
    SetDeviceState(kDeviceStateIdle);

    has_server_time_ = ota.HasServerTime();
    if (protocol_started) {
        std::string message = std::string(Lang::Strings::VERSION) + ota.GetCurrentVersion();
        display->ShowNotification(message.c_str());
        display->SetChatMessage("system", "");
        // Play the success sound to indicate the device is ready
        audio_service_.PlaySound(Lang::Sounds::OGG_SUCCESS);
    }
    
#ifdef CONFIG_START_CHAT_ON_POWER_ON
    Schedule([this](){
        vTaskDelay(pdMS_TO_TICKS(2000));
        WakeWordInvoke("你好");
    });
#endif

    // Print heap stats
    SystemInfo::PrintHeapStats();
}

void Application::Close() {
    if (device_state_ == kDeviceStateActivating) {
        SetDeviceState(kDeviceStateIdle);
        return;
    }

    if (!protocol_) {
        ESP_LOGE(TAG, "Protocol not initialized");
        return;
    }

    Schedule([this]() {
        if (protocol_) {
            protocol_->CloseAudioChannel();
        }
    });
}

void Application::PrepareForMusic(std::function<bool()> request_active) {
    Schedule([this, request_active = std::move(request_active)]() {
        if (request_active && !request_active()) return;
        if (!protocol_ || (device_state_ != kDeviceStateIdle &&
            device_state_ != kDeviceStateConnecting &&
            device_state_ != kDeviceStateListening &&
            device_state_ != kDeviceStateSpeaking)) {
            return;
        }
        // Serialize music/chat handover with MQTT reconnect and hello handling.
        // Abort before closing: CloseAudioChannel clears the session ID.
        if (device_state_ == kDeviceStateSpeaking && !aborted_) {
            protocol_->SendAbortSpeaking(kAbortReasonNone);
        }
        aborted_ = true;
        tts_start_pending_ = false;
        audio_service_.ResetDecoder();
        if (protocol_->IsAudioChannelOpened()) {
            protocol_->CloseAudioChannel();
        }
        SetDeviceState(kDeviceStateIdle);
    });
}

// void Application::OnClockTimer() {
//     clock_ticks_++;

//     auto display = Board::GetInstance().GetDisplay();
//     display->UpdateStatusBar();

//     // Print the debug info every 10 seconds
//     if (clock_ticks_ % 10 == 0) {
//         // SystemInfo::PrintTaskCpuUsage(pdMS_TO_TICKS(1000));
//         // SystemInfo::PrintTaskList();
//         SystemInfo::PrintHeapStats();
//     }
// }

// Add a async task to MainLoop
void Application::Schedule(std::function<void()> callback) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        main_tasks_.push_back(std::move(callback));
    }
    xEventGroupSetBits(event_group_, MAIN_EVENT_SCHEDULE);
}

// The Main Event Loop controls the chat state and websocket connection
// If other tasks need to access the websocket or chat state,
// they should use Schedule to call this function
void Application::MainEventLoop() {
    auto audio_send_queue_ = xQueueCreate(10, sizeof(AudioStreamPacket*));
    auto audio_send_task = [](void *arg) {
      Application &app = Application::GetInstance();
      auto audio_send_queue_ = static_cast<QueueHandle_t *>(arg);
      AudioStreamPacket *raw_packet;
      while (true) {
        if (xQueueReceive(*audio_send_queue_, &raw_packet, portMAX_DELAY) == pdTRUE) {
          // 重新包装为 unique_ptr 确保自动内存管理
          std::unique_ptr<AudioStreamPacket> packet(raw_packet);
          std::lock_guard<std::mutex> protocol_lock(app.protocol_send_mutex_);
          if (!app.protocol_ || !app.protocol_->IsAudioChannelOpened() ||
              !app.audio_service_.IsAudioProcessorRunning()) continue;
          if (!app.protocol_->SendAudio(std::move(packet)) && app.protocol_->IsAudioChannelOpened()) {
            ESP_LOGE(TAG, "Failed to send audio packet");
          }
        }
      }
    };

#if CONFIG_SPIRAM && CONFIG_FREERTOS_SUPPORT_STATIC_ALLOCATION
    if (xTaskCreateWithCaps(
            audio_send_task, "audio_send", 1024 * 6, &audio_send_queue_, 10, NULL,
            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
      ESP_LOGW(TAG, "Create audio_send task with PSRAM stack failed, fallback to internal RAM");
      xTaskCreate(audio_send_task, "audio_send", 1024 * 6, &audio_send_queue_, 10, NULL);
    }
#else
    xTaskCreate(
        audio_send_task,
        "audio_send", 1024 * 6, &audio_send_queue_, 10, NULL);
#endif
    while (true) {
        auto bits = xEventGroupWaitBits(event_group_, MAIN_EVENT_SCHEDULE |
            MAIN_EVENT_SEND_AUDIO |
            MAIN_EVENT_WAKE_WORD_DETECTED |
            MAIN_EVENT_VAD_CHANGE |
            MAIN_EVENT_CLOCK_TICK |
            MAIN_EVENT_ERROR, pdTRUE, pdFALSE, portMAX_DELAY);

        if (bits & MAIN_EVENT_ERROR) {
            SetDeviceState(kDeviceStateIdle);
            Alert(Lang::Strings::ERROR, last_error_message_.c_str(), "circle_xmark", Lang::Sounds::OGG_EXCLAMATION);
        }

        if (bits & MAIN_EVENT_SEND_AUDIO) {
            // while (auto packet = audio_service_.PopPacketFromSendQueue()) {
            //     if (protocol_ && !protocol_->SendAudio(std::move(packet))) {
            //         break;
            //     }
            // }
            while (auto packet = audio_service_.PopPacketFromSendQueue()) {
              if (!protocol_ || !protocol_->IsAudioChannelOpened() ||
                  !audio_service_.IsAudioProcessorRunning()) continue;
              packet->session_generation = protocol_->audio_generation();
              if (audio_send_queue_ != nullptr) {
                // 释放 unique_ptr 的所有权，获取原始指针
                AudioStreamPacket *raw_packet = packet.release();
                BaseType_t result = xQueueSend(audio_send_queue_, &raw_packet,
                                               pdMS_TO_TICKS(10));
                if (result != pdTRUE) {
                  ESP_LOGW(TAG, "Audio send queue full, dropping packet");
                  // 队列满时需要手动删除内存
                  delete raw_packet;
                }
              }
            }
        }

        if (bits & MAIN_EVENT_WAKE_WORD_DETECTED) {
            OnWakeWordDetected();
        }

        if (bits & MAIN_EVENT_VAD_CHANGE) {
            if (device_state_ == kDeviceStateListening) {
                auto led = Board::GetInstance().GetLed();
                led->OnStateChanged();
            }
        }

        if (bits & MAIN_EVENT_SCHEDULE) {
            std::unique_lock<std::mutex> lock(mutex_);
            auto tasks = std::move(main_tasks_);
            lock.unlock();
            for (auto& task : tasks) {
                task();
            }
        }

        if (bits & MAIN_EVENT_CLOCK_TICK) {
            clock_ticks_++;
            auto display = Board::GetInstance().GetDisplay();
            display->UpdateStatusBar();
        
            // Print the debug info every 10 seconds
            if (clock_ticks_ % 10 == 0) {
                // SystemInfo::PrintTaskCpuUsage(pdMS_TO_TICKS(1000));
                // SystemInfo::PrintTaskList();
                SystemInfo::PrintHeapStats();
            }
        }
    }
}

void Application::OnWakeWordDetected() {
    if (!protocol_) {
        return;
    }

    if (device_state_ == kDeviceStateIdle) {
        audio_service_.EncodeWakeWord();

        auto wake_word = audio_service_.GetLastWakeWord();
        ESP_LOGI(TAG, "Wake word detected: %s", wake_word.c_str());
        if (!EnsureAudioChannelReady(true)) {
            audio_service_.EnableWakeWordDetection(true);
            return;
        }
#if CONFIG_SEND_WAKE_WORD_DATA
        // Encode and send the wake word data to the server
        while (auto packet = audio_service_.PopWakeWordPacket()) {
            protocol_->SendAudio(std::move(packet));
        }
        // Set the chat state to wake word detected
        protocol_->SendWakeWordDetected(wake_word);
        SetListeningMode(aec_mode_ == kAecOff ? kListeningModeAutoStop : kListeningModeRealtime);
#else
        SetListeningMode(aec_mode_ == kAecOff ? kListeningModeAutoStop : kListeningModeRealtime);
        // Play the pop up sound to indicate the wake word is detected
        audio_service_.PlaySound(Lang::Sounds::OGG_POPUP);
#endif
    } else if (device_state_ == kDeviceStateSpeaking) {
        AbortSpeaking(kAbortReasonWakeWordDetected);
    } else if (device_state_ == kDeviceStateActivating) {
        SetDeviceState(kDeviceStateIdle);
    }
}

void Application::AbortSpeaking(AbortReason reason) {
    ESP_LOGI(TAG, "Abort speaking");
    if (aborted_) {
        SetDeviceState(kDeviceStateListening);
    } else {
        aborted_ = true;
        protocol_->SendAbortSpeaking(reason);
    }
}

bool Application::EnsureAudioChannelReady(bool prime_audio_channel) {
    if (!protocol_) {
        ESP_LOGE(TAG, "Protocol not initialized");
        return false;
    }

    if (!protocol_->IsAudioChannelOpened()) {
        SetDeviceState(kDeviceStateConnecting);
        if (!protocol_->OpenAudioChannel()) {
            return false;
        }
    }

    if (prime_audio_channel) {
        PrimeAudioChannel();
    }

    return true;
}

void Application::PrimeAudioChannel() {
    if (!protocol_) {
        return;
    }

    auto packet = audio_service_.GetMutePacket();
    protocol_->SendAudio(std::move(packet));
}

void Application::SendListenDetectText(const std::string& text) {
    if (!protocol_) {
        return;
    }

    auto json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "type", "listen");
    cJSON_AddStringToObject(json, "state", "detect");
    cJSON_AddStringToObject(json, "text", text.c_str());
    auto* json_str = cJSON_PrintUnformatted(json);
    ESP_LOGI(TAG, "send chat text json:%s", json_str);
    protocol_->SendText(std::string(json_str));
    cJSON_free(json_str);
    cJSON_Delete(json);
}

void Application::SetListeningMode(ListeningMode mode) {
    listening_mode_ = mode;
    SetDeviceState(kDeviceStateListening);
}

void Application::SetDeviceState(DeviceState state) {
    if (device_state_ == state) {
        return;
    }
    
    clock_ticks_ = 0;
    auto previous_state = device_state_;
    device_state_ = state;
    ESP_LOGI(TAG, "STATE: %s", STATE_STRINGS[device_state_]);

    // Send the state change event
    DeviceStateEventManager::GetInstance().PostStateChangeEvent(previous_state, state);

    auto& board = Board::GetInstance();
    auto display = board.GetDisplay();
    auto led = board.GetLed();
    led->OnStateChanged();
    board.OnStateChanged();
    switch (state) {
        case kDeviceStateUnknown:
        case kDeviceStateIdle:
            display->SetStatus(Lang::Strings::STANDBY);
            display->SetEmotion("neutral");
            audio_service_.EnableVoiceProcessing(false);
            audio_service_.EnableWakeWordDetection(true);
            break;
        case kDeviceStateConnecting:
            display->SetStatus(Lang::Strings::CONNECTING);
            display->SetEmotion("neutral");
            display->SetChatMessage("system", "");
            break;
        case kDeviceStateListening:
            display->SetStatus(Lang::Strings::LISTENING);
            display->SetEmotion("neutral");

            // Make sure the audio processor is running
            if (!audio_service_.IsAudioProcessorRunning()) {
                // Send the start listening command
                protocol_->SendStartListening(listening_mode_);
                audio_service_.EnableVoiceProcessing(true);
                audio_service_.EnableWakeWordDetection(false);
            }
            break;
        case kDeviceStateSpeaking:
            display->SetStatus(Lang::Strings::SPEAKING);

            if (listening_mode_ != kListeningModeRealtime) {
                audio_service_.EnableVoiceProcessing(false);
                audio_service_.EnableWakeWordDetection(audio_service_.CanDetectWakeWordWhileSpeaking());
            }
            if (!tts_start_pending_) {
                audio_service_.ResetDecoder();
            }
            break;
        case kDeviceStateGameMode:
            // protocol_->CloseAudioChannel();
            break;
        default:
            // Do nothing
            break;
    }
}

void Application::Reboot() {
    ESP_LOGI(TAG, "Rebooting...");
    // Disconnect the audio channel
    if (protocol_ && protocol_->IsAudioChannelOpened()) {
        protocol_->CloseAudioChannel();
    }
    {
        std::lock_guard<std::mutex> protocol_lock(protocol_send_mutex_);
        protocol_.reset();
    }
    audio_service_.Stop();
    xTaskCreate(
        [](void *arg) {
          vTaskDelay(pdMS_TO_TICKS(500));
          esp_restart();
          vTaskDelete(NULL);
        },
        "esp_restart", 1024 * 2, NULL, 1, NULL);
}

bool Application::UpgradeFirmware(Ota& ota, const std::string& url) {
    auto& board = Board::GetInstance();
    auto display = board.GetDisplay();
    
    // Use provided URL or get from OTA object
    std::string upgrade_url = url.empty() ? ota.GetFirmwareUrl() : url;
    std::string version_info = url.empty() ? ota.GetFirmwareVersion() : "(Manual upgrade)";
    
    // Close audio channel if it's open
    if (protocol_ && protocol_->IsAudioChannelOpened()) {
        ESP_LOGI(TAG, "Closing audio channel before firmware upgrade");
        protocol_->CloseAudioChannel();
    }
    ESP_LOGI(TAG, "Starting firmware upgrade from URL: %s", upgrade_url.c_str());
    
    Alert(Lang::Strings::OTA_UPGRADE, Lang::Strings::UPGRADING, "download", Lang::Sounds::OGG_UPGRADE);
    vTaskDelay(pdMS_TO_TICKS(3000));

    SetDeviceState(kDeviceStateUpgrading);
    
    std::string message = std::string(Lang::Strings::NEW_VERSION) + version_info;
    display->SetChatMessage("system", message.c_str());

    board.SetPowerSaveMode(false);
    audio_service_.Stop();
    is_upgrading = true;
    vTaskDelay(pdMS_TO_TICKS(1000));
    if (Display::LockLvgl()) {
      if (strcmp(page_get_current_name(), "ota_upgrade") != 0) {
        page_start("ota_upgrade");
      }
      Display::UnlockLvgl();
    }
    bool upgrade_success = ota.StartUpgradeFromUrl(upgrade_url, [display, this](int progress, size_t speed) {
        // std::thread([display, progress, speed]() {
        //     char buffer[32];
        //     snprintf(buffer, sizeof(buffer), "%d%% %uKB/s", progress, speed / 1024);
        //     display->SetChatMessage("system", buffer);
        // }).detach();
        xTaskCreate(
            [](void *arg) {
              auto tuple = (std::tuple<int, size_t> *)arg;
              if (Display::LockLvgl()) {
                // toast_open(20000,
                //            "正在升级系统:%u%%\n"
                //            "%uB/s\n请等待升级完成!",
                //            std::get<0>(*tuple), std::get<1>(*tuple));
                if (strcmp(page_get_current_name(), "ota_upgrade") == 0) {
                  ota_upgrade_set_msg_fmt(Lang::Strings::UPGRADING_SPEED_FORMAT,std::get<1>(*tuple)/1024.0f);
                  ota_upgrade_update_progress(std::get<0>(*tuple));
                }
                Display::UnlockLvgl();
              }
              delete tuple;
              vTaskDelete(NULL);
            },
            "toast_update", 1024 * 2,
            new std::tuple<int, size_t>(progress, speed), 1, NULL);
    });

    is_upgrading = false;
    if (!upgrade_success) {
        // Upgrade failed, restart audio service and continue running
        ESP_LOGE(TAG, "Firmware upgrade failed, restarting audio service and continuing operation...");
        audio_service_.Start(); // Restart audio service
        board.SetPowerSaveMode(true); // Restore power save mode
        Alert(Lang::Strings::ERROR, Lang::Strings::UPGRADE_FAILED, "circle_xmark", Lang::Sounds::OGG_EXCLAMATION);
        vTaskDelay(pdMS_TO_TICKS(3000));
        if (Display::LockLvgl()) {
          if (strcmp(page_get_current_name(), "ota_upgrade") == 0) {
                  ota_upgrade_set_msg_fmt(Lang::Strings::SYSTEM_UPGRADE_FAILED_REBOOT_HINT);
          }
          Display::UnlockLvgl();
        }
        return false;
    } else {
        // Upgrade success, reboot immediately
        ESP_LOGI(TAG, "Firmware upgrade successful, rebooting...");
        display->SetChatMessage("system", "Upgrade successful, rebooting...");
        vTaskDelay(pdMS_TO_TICKS(1000)); // Brief pause to show message
        Reboot();
        return true;
    }
}

void Application::PlayHere(void) {
    Schedule([this]() {
        audio_service_.PlaySound(Lang::Sounds::OGG_POPUP);
    });
}

void Application::StartListeningAndPlayHere(void) {
    if (device_state_ == kDeviceStateIdle) {
        ToggleChatState();
        PlayHere();
    } else if (device_state_ == kDeviceStateSpeaking) {
        aborted_ = true;
        PlayHere();
        Schedule([this]() {
            AbortSpeaking(kAbortReasonNone);
        });
    } else if (device_state_ == kDeviceStateListening) {   
        PlayHere();
    }
}

void Application::WakeWordInvoke(const std::string& wake_word) {
    if (device_state_ == kDeviceStateIdle) {
        Schedule([this, wake_word]() {
            if (EnsureAudioChannelReady(true)) {
                ESP_LOGI(TAG, "Wake word detected: %s", wake_word.c_str());
                protocol_->SendWakeWordDetected(wake_word);
                SetListeningMode(aec_mode_ == kAecOff ? kListeningModeAutoStop : kListeningModeRealtime);
            }
        });
    } else if (device_state_ == kDeviceStateSpeaking) {
        Schedule([this]() {
            AbortSpeaking(kAbortReasonNone);
        });
    } else if (device_state_ == kDeviceStateListening) {   
        // Schedule([this]() {
        //     if (protocol_) {
        //         protocol_->CloseAudioChannel();
        //     }
        // });
    }

    // // 使用OnWakeWordDetected()的逻辑
    // if (!protocol_) {
    //     return;
    // }

    // if (device_state_ == kDeviceStateIdle) {
    //     if (!protocol_->IsAudioChannelOpened()) {
    //         SetDeviceState(kDeviceStateConnecting);
    //         if (!protocol_->OpenAudioChannel()) {
    //             return;
    //         }
    //     }
    //     // 防止服务器还没拿到设备的UDP fd导致没有声音回复
    //     auto packet = audio_service_.GetMutePacket();
    //     protocol_->SendAudio(std::move(packet));
    //     // 发送唤醒词
    //     ESP_LOGI(TAG, "Wake word detected: %s", wake_word.c_str());
    //     protocol_->SendWakeWordDetected(wake_word);
    //     SetListeningMode(aec_mode_ == kAecOff ? kListeningModeAutoStop : kListeningModeRealtime);
    //     // audio_service_.PlaySound(Lang::Sounds::OGG_POPUP);
    // } else if (device_state_ == kDeviceStateSpeaking) {
    //     AbortSpeaking(kAbortReasonWakeWordDetected);
    // } else if (device_state_ == kDeviceStateActivating) {
    //     SetDeviceState(kDeviceStateIdle);
    // }
}

bool Application::CanEnterSleepMode() {

#ifdef CONFIG_SLEEP_MODE_IGNORE_WIFI_STATUS 
    // Do not enter sleep mode if the device is in starting or wifi configuring state
    if (device_state_ == kDeviceStateStarting || device_state_ == kDeviceStateWifiConfiguring) {
        return true;
    }
#endif

    if (device_state_ != kDeviceStateIdle) {
        return false;
    }

    if (protocol_ && protocol_->IsAudioChannelOpened()) {
        return false;
    }

    if (!audio_service_.IsIdle()) {
        return false;
    }

    // Now it is safe to enter sleep mode
    return true;
}

void Application::SendMcpMessage(const std::string& payload) {
    if (protocol_ == nullptr) {
        return;
    }

    // Make sure you are using main thread to send MCP message
    if (xTaskGetCurrentTaskHandle() == main_event_loop_task_handle_) {
        protocol_->SendMcpMessage(payload);
    } else {
        Schedule([this, payload = std::move(payload)]() {
            protocol_->SendMcpMessage(payload);
        });
    }
}

void Application::SetAecMode(AecMode mode, bool notification) {
    aec_mode_ = mode;
    Schedule([this, notification]() {
        auto& board = Board::GetInstance();
        auto display = board.GetDisplay();
        switch (aec_mode_) {
        case kAecOff:
            audio_service_.EnableDeviceAec(false);
            if (notification) {
                display->ShowNotification(Lang::Strings::RTC_MODE_OFF);
            }
            break;
        case kAecOnServerSide:
            audio_service_.EnableDeviceAec(false);
            if (notification) {
                display->ShowNotification(Lang::Strings::RTC_MODE_ON);
            }
            break;
        case kAecOnDeviceSide:
            audio_service_.EnableDeviceAec(true);
            if (notification) {
                display->ShowNotification(Lang::Strings::RTC_MODE_ON);
            }
            break;
        }

        // If the AEC mode is changed, close the audio channel
        if (protocol_ && protocol_->IsAudioChannelOpened()) {
            protocol_->CloseAudioChannel();
        }
    });
}

void Application::PlaySound(const std::string_view& ogg) {
    audio_service_.PlaySound(ogg);
}

void Application::DeInitAudioService() {
    audio_service_.DeInitialize();
}

void Application::InitAudioService() {
    audio_service_.DeInitialize();
}

bool Application::AudioServiceIsInit() {
    return audio_service_.IsInitialize();
}


#if defined(CONFIG_VB6824_OTA_SUPPORT) && CONFIG_VB6824_OTA_SUPPORT == 1
void Application::ShowOtaInfo(const std::string& code,const std::string& ip) {
    Schedule([this]() {
        if(device_state_ != kDeviceStateActivating && device_state_ != kDeviceStateIdle && protocol_ != nullptr) {
            protocol_->CloseAudioChannel();
        }
    });
    vTaskDelay(pdMS_TO_TICKS(600));
    if (device_state_ != kDeviceStateIdle) {
        ESP_LOGW(TAG, "ShowOtaInfo, device_state_:%s != kDeviceStateIdle", STATE_STRINGS[device_state_]);
        Schedule([this, code, ip](){
            this->ShowOtaInfo(code, ip);
        });
        return;
    }
    if(protocol_ != nullptr) {    
        Schedule([this]() {
            std::lock_guard<std::mutex> protocol_lock(protocol_send_mutex_);
            protocol_.reset();
            protocol_ = nullptr;
            
        });
        vTaskDelay(pdMS_TO_TICKS(100));
        Schedule([this, code, ip](){
            this->ShowOtaInfo(code, ip);
        });
        return;
    }
    
    audio_service_.ResetDecoder();
    ESP_LOGW(TAG,"DEV CODE:%s ip:%s", code.c_str(), ip.c_str());
    struct digit_sound {
        char digit;
        const std::string_view& sound;
    };
    static const std::array<digit_sound, 10> digit_sounds{{
        digit_sound{'0', Lang::Sounds::OGG_0},
        digit_sound{'1', Lang::Sounds::OGG_1}, 
        digit_sound{'2', Lang::Sounds::OGG_2},
        digit_sound{'3', Lang::Sounds::OGG_3},
        digit_sound{'4', Lang::Sounds::OGG_4},
        digit_sound{'5', Lang::Sounds::OGG_5},
        digit_sound{'6', Lang::Sounds::OGG_6},
        digit_sound{'7', Lang::Sounds::OGG_7},
        digit_sound{'8', Lang::Sounds::OGG_8},
        digit_sound{'9', Lang::Sounds::OGG_9}
    }};

    Schedule([this,code,ip](){
        auto display = Board::GetInstance().GetDisplay();
        std::string message;
        if (ip.empty()) {
            message = std::string(Lang::Strings::BROWSER_ACCESS) + "\nhttp://vbota.esp32.cn/vbota\n" + Lang::Strings::DEVICE_CODE + ":" + code;
        } else {
            message = std::string(Lang::Strings::BROWSER_ACCESS) + "\nhttp://vbota.esp32.cn/vbota\n" + Lang::Strings::OR + "\nhttp://" + ip + "\n" + Lang::Strings::DEVICE_CODE + ":" + code;
        }
        
        display->SetStatus(Lang::Strings::UPGRADE_MODE);
        display->SetChatMessage("system", message.c_str());
        PlaySound(Lang::Sounds::OGG_START_OTA);
        for (const auto& digit : code) {
            auto it = std::find_if(digit_sounds.begin(), digit_sounds.end(),
                [digit](const digit_sound& ds) { return ds.digit == digit; });
            if (it != digit_sounds.end()) {
                PlaySound(it->sound);
            }
        }
    });
}
#endif
