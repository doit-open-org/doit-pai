#ifndef ZUOWEI_S3_BOARD_H
#define ZUOWEI_S3_BOARD_H

#include "application.h"
#include "audio/codecs/vb6824_audio_codec.h"
#include "backlight.h"
#include "button.h"
#include "cJSON.h"
#include "core/lv_obj.h"
#include "device_state.h"
#include "display/lv_display.h"
#include "driver/gpio.h"
#include "dual_network_board.h"
#include "esp_camera.h"
#include "esp_lcd_panel_st7789_fix.h"
#include "esp_log_level.h"
#include "esp_lv_adapter.h"
#include "esp_system.h"
#include "freertos/idf_additions.h"
#include "hal/adc_types.h"
#include "hal/gpio_types.h"
#include "hal/i2c_types.h"
#include "mcp_server.h"
#include "misc/lv_color.h"
#include "portmacro.h"
#include "power_save_timer_new.h"
#include "sensor.h"
#include "soc/gpio_num.h"
#include "sys/dirent.h"
#include "vb6824.h"
#include "widgets/image/lv_image.h"

#include "display.h"
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <driver/spi_common.h>
#include <esp_log.h>
#include <wifi_station.h>

#include "esp32_camera.h"
#include <ssid_manager.h>
#include <wifi_configuration_ap.h>
#include <wifi_station.h>

#include "assets/lang_config.h"
#include "settings.h"
#include "audio/audio_service.h"

#include "driver/gpio.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lcd_display.h"
#include "mp3_player.h"
#include "power_manager.h"
#include "xj_lcd_display.hpp"
#include "zw_adc_button.h"
#include "zw_camera.hpp"
#include "zw_music_player.h"
#include "zw_sdcard.h"

#include <functional>

#ifdef CONFIG_ENABLE_PULL_UP_TX_RX
class PullUp4GPin {
public:
  PullUp4GPin() {
    gpio_set_direction((gpio_num_t)CONFIG_TX_4G_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_direction((gpio_num_t)CONFIG_RX_4G_GPIO, GPIO_MODE_INPUT);
    gpio_set_level((gpio_num_t)CONFIG_TX_4G_GPIO, 1);
    gpio_set_level((gpio_num_t)CONFIG_RX_4G_GPIO, 1);
    gpio_set_pull_mode((gpio_num_t)CONFIG_TX_4G_GPIO, GPIO_PULLUP_ONLY);
    gpio_set_pull_mode((gpio_num_t)CONFIG_RX_4G_GPIO, GPIO_PULLUP_ONLY);
  }
};
#endif

class CustomBoard : public DualNetworkBoard {
private:
#ifdef CONFIG_ENABLE_PULL_UP_TX_RX
  PullUp4GPin pullup_4g_pin;
#endif
  VbAduioCodec audio_codec;
  adc_oneshot_unit_handle_t adc_handle_;
  ZwAdcButton *adc_button_[6];
  LcdDisplay *display;
  PwmBacklight *backlight;
  ZwCamera *zw_camera_ = NULL;
  bool is_capturing_mode = false;
  lv_obj_t *image_widget = NULL;
  uint8_t *image_buffer = NULL;
  PowerManagerNew *power_manager_ = NULL;
  PowerSaveTimerNew *power_save_timer_ = NULL;
  SemaphoreHandle_t take_photo_mutex_ = NULL;
  bool is_wake_up_trigger_by_wake_word_ =
      false; // 判断当前的唤醒是不是由唤醒词出发的

  // Onoff button long press timer
  esp_timer_handle_t onoff_button_timer_;
  bool onoff_button_pressed_;
  bool onoff_button_warned_; // 是否已经显示过警告提示

  void PowerOff();
  void InitializeMcp();
  void ToggleRealtimeChatMode();
  void InitializePowerSaveTimer();
  void InitializeButtons();
  void InitializeSpi();
  void InitializeLcdDisplay();
  void InitializeBacklight();
  void InitializeCamera();
  void InitBattery();
  void InitializeSdcard();
  void InitializeMusic();

 public:
  CustomBoard();
  SemaphoreHandle_t GetTakePhotoMutex();
  virtual AudioCodec *GetAudioCodec() override;
  virtual Display *GetDisplay() override;
  virtual Backlight *GetBacklight() override;
  ZwCamera *GetZwCamera();
  virtual void OnStateChanged() override;
  virtual bool GetBatteryLevel(int &level, bool &charging,
                               bool &discharging) override;
  void UpdatePowerSaveSettings();
  virtual void StartNetwork() override;
  void OnOffButtonTimerCallback();
};

#endif // ZUOWEI_S3_BOARD_H
