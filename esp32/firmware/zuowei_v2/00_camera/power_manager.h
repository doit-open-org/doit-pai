#pragma once
#include <vector>
#include <functional>

#include <esp_timer.h>
#include <driver/gpio.h>
// #include <esp_adc/adc_oneshot.h>
#include "adc_battery_estimation.h"


static battery_point_t s_battery_points[] = {
    {4.177454, 100},
    {4.129486, 95},
    {4.085934, 90},
    {4.045427, 85},
    {4.008118, 80},
    {3.974769, 75},
    {3.945074, 70},
    {3.917968, 65},
    {3.884009, 60},
    {3.841219, 55},
    {3.820965, 50},
    {3.805737, 45},
    {3.79325, 40},
    {3.783504, 35},
    {3.775129, 30},
    {3.762185, 25},
    {3.741018, 20},
    {3.7098, 15},
    {3.686654, 10},
    {3.674776, 5},
    {3.305545, 0},
};

#define TAG "power_manager_new"
class PowerManagerNew {
private:
    adc_battery_estimation_handle_t adc_battery_estimation_handle_;

    esp_timer_handle_t timer_handle_;
    std::function<void(bool)> on_charging_status_changed_;
    std::function<void(bool)> on_low_battery_status_changed_;
    std::function<void(bool)> on_extreme_low_battery_status_changed_;

    gpio_num_t charging_pin_ = GPIO_NUM_NC;
    float battery_level_ = 100;
    bool is_charging_ = false;
    bool is_low_battery_ = false;
    bool is_extreme_low_battery_ = false;
    // int ticks_ = 0;
    const int kLowBatteryLevel = 10;
    const int kExtremeLowBatteryLevel = 5;
    int battery_update_ticks_ = 0;

// #ifdef CONFIG_OCV_SOC_MODEL_2
//     int remap_max_level = 79; // 最高电压3.97V
//     int remap_min_level = 0; // 最低电压3.3V
// #elif defined(CONFIG_OCV_SOC_MODEL_1) 
//     int remap_max_level = 79; // 最高电压3.99V
//     int remap_min_level = 5; //最低电压3.2V
// #endif

    float voltage_bias = -0.20; // 电池电压偏移量

    int remap_max_level = 100;
    int remap_min_level = 0;

    bool AdcGpio2channel(gpio_num_t adc_gpio, adc_unit_t &unit_id, adc_channel_t &channel){
#if (defined(CONFIG_IDF_TARGET_ESP32C3) || defined(CONFIG_IDF_TARGET_ESP32C2))
        if(adc_gpio > GPIO_NUM_4){
            return false;
        }
        unit_id = ADC_UNIT_1;
        channel = (adc_channel_t)adc_gpio;
        return true;
#elif (defined(CONFIG_IDF_TARGET_ESP32S3))
        if(adc_gpio == 0 || adc_gpio > 20){
            return false;
        }
        if(adc_gpio <= GPIO_NUM_10){
            unit_id = ADC_UNIT_1;
            channel = (adc_channel_t)(adc_gpio - 1);
        }else{
            unit_id = ADC_UNIT_2;
            channel = (adc_channel_t)(adc_gpio - 11);
        }
        return true;
#else
        return false;
#endif

    }

    void CheckBatteryStatus() {
        // Get charging status
        bool new_charging_status = gpio_get_level(charging_pin_) == 1;
        if (new_charging_status != is_charging_) {
            is_charging_ = new_charging_status;
            if (on_charging_status_changed_) {
                on_charging_status_changed_(is_charging_);
            }
            UpdateBatteryLevel();
            if(is_charging_){
                is_low_battery_ = false;
                is_extreme_low_battery_ = false;
                if (on_low_battery_status_changed_) {
                    on_low_battery_status_changed_(is_low_battery_);
                }
                if (on_extreme_low_battery_status_changed_) {
                    on_extreme_low_battery_status_changed_(is_extreme_low_battery_);
                }
            }
            return;
        }
        if (battery_update_ticks_++ >= 6) {
          UpdateBatteryLevel();
          battery_update_ticks_ = 0;
        }
    }

    void RemapBatteryLevel(float raw_level, float &new_level){
        new_level = (raw_level - remap_min_level) / (remap_max_level - remap_min_level) * 100;
        if(new_level >= 99.99f){
            new_level = 100;
        }else if(new_level <=0.01f){
            new_level = 0;
        }
    }

    void UpdateBatteryLevel() {
      float raw_level = 0;
      esp_err_t err = adc_battery_estimation_get_capacity(adc_battery_estimation_handle_,
                                          &raw_level);
      if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to get battery level: %s", esp_err_to_name(err));
        return;
      }

      RemapBatteryLevel(raw_level, battery_level_);

      bool new_low_battery_status = battery_level_ <= kLowBatteryLevel;
      if (new_low_battery_status != is_low_battery_) {
        is_low_battery_ = new_low_battery_status;
        if (on_low_battery_status_changed_) {
          on_low_battery_status_changed_(is_low_battery_);
        }
      }
      bool new_extreme_low_battery_status =
          battery_level_ <= kExtremeLowBatteryLevel;
      if (new_extreme_low_battery_status != is_extreme_low_battery_) {
        is_extreme_low_battery_ = new_extreme_low_battery_status;
        if (on_extreme_low_battery_status_changed_) {
          on_extreme_low_battery_status_changed_(is_extreme_low_battery_);
        }
      }
      ESP_LOGI("PowerManagerNew", "battery level: %.2f", battery_level_);
    }

public:
    PowerManagerNew(gpio_num_t charging_pin, gpio_num_t adc_pin, float upper_resistor_ohms,float lower_resistor_ohms,adc_oneshot_unit_handle_t adc_handle ) : charging_pin_(charging_pin){
      adc_unit_t unit_id = ADC_UNIT_1;
      adc_channel_t adc_channel_ = ADC_CHANNEL_0;
      if (AdcGpio2channel(adc_pin, unit_id, adc_channel_)) {
        // 初始化充电引脚
        if (charging_pin_ != GPIO_NUM_NC) {
          gpio_config_t io_conf = {};
          io_conf.intr_type = GPIO_INTR_DISABLE;
          io_conf.mode = GPIO_MODE_INPUT;
          io_conf.pin_bit_mask = (1ULL << charging_pin_);
          io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
          io_conf.pull_up_en = GPIO_PULLUP_DISABLE;
          gpio_config(&io_conf);
        }

        if(adc_handle == NULL){
                // 初始化 ADC
                adc_oneshot_unit_init_cfg_t init_config = {
                    .ulp_mode = ADC_ULP_MODE_DISABLE,
                };
                init_config.unit_id = unit_id;
                ESP_ERROR_CHECK(
                    adc_oneshot_new_unit(&init_config, &adc_handle));
        }
        adc_oneshot_chan_cfg_t chan_config = {
            .atten = ADC_ATTEN_DB_12,
            .bitwidth = ADC_BITWIDTH_DEFAULT,
        };
        ESP_ERROR_CHECK(
            adc_oneshot_config_channel(adc_handle, adc_channel_, &chan_config));
        adc_cali_handle_t adc_cali_handle_;
        bool calibrated = example_adc_calibration_init(
            unit_id, adc_channel_, ADC_ATTEN_DB_12, &adc_cali_handle_);
        if (!calibrated) {
          ESP_LOGE(TAG, "Failed to calibrate ADC");
        }

        for(int i = 0; i < sizeof(s_battery_points) / sizeof(s_battery_points[0]); i++){
            s_battery_points[i].voltage = s_battery_points[i].voltage + voltage_bias;
        }

        adc_battery_estimation_t config = {
            .external =
                {
                    .adc_handle = adc_handle,
                    .adc_cali_handle = adc_cali_handle_,
                },
            // .internal =
            //     {
            //         .adc_unit = unit_id,
            //         .adc_bitwidth = ADC_BITWIDTH_DEFAULT,
            //         .adc_atten = ADC_ATTEN_DB_12,
            //     },
            .adc_channel = adc_channel_,
            .upper_resistor = upper_resistor_ohms,
            .lower_resistor = lower_resistor_ohms,
            .battery_points = s_battery_points,
            .battery_points_count = sizeof(s_battery_points) / sizeof(s_battery_points[0]),
            .charging_detect_cb =
                [](void *arg) {
                  PowerManagerNew *self = static_cast<PowerManagerNew *>(arg);
                  return gpio_get_level(self->charging_pin_) == 1;
                },
            .charging_detect_user_data = this,
        };

        adc_battery_estimation_handle_ = adc_battery_estimation_create(&config);

        if(adc_battery_estimation_handle_ == nullptr){
          ESP_LOGE(TAG, "Failed to create battery estimation handle");
        }

        float raw_level = 0;
        // 第一次获取电量
        adc_battery_estimation_get_capacity(adc_battery_estimation_handle_,
                                            &raw_level);
        RemapBatteryLevel(raw_level, battery_level_);

        // 创建电池电量检查定时器
        esp_timer_create_args_t timer_args = {
            .callback =
                [](void *arg) {
                  PowerManagerNew *self = static_cast<PowerManagerNew *>(arg);
                  self->CheckBatteryStatus();
                },
            .arg = this,
            .dispatch_method = ESP_TIMER_TASK,
            .name = "battery_check_timer",
            .skip_unhandled_events = true,
        };
        ESP_ERROR_CHECK(esp_timer_create(&timer_args, &timer_handle_));
        ESP_ERROR_CHECK(esp_timer_start_periodic(timer_handle_, 1000000));

      } else {
        ESP_LOGE(TAG, "ADC pin is not valid");
      }
    }

     bool example_adc_calibration_init(adc_unit_t unit, adc_channel_t channel, adc_atten_t atten, adc_cali_handle_t *out_handle)
    {
        adc_cali_handle_t handle = NULL;
        esp_err_t ret = ESP_FAIL;
        bool calibrated = false;

    #if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
        if (!calibrated) {
            ESP_LOGI(TAG, "calibration scheme version is %s", "Curve Fitting");
            adc_cali_curve_fitting_config_t cali_config = {
                .unit_id = unit,
                .chan = channel,
                .atten = atten,
                .bitwidth = ADC_BITWIDTH_DEFAULT,
            };
            ret = adc_cali_create_scheme_curve_fitting(&cali_config, &handle);
            if (ret == ESP_OK) {
                calibrated = true;
            }
        }
    #endif

    #if ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED
        if (!calibrated) {
            ESP_LOGI(TAG, "calibration scheme version is %s", "Line Fitting");
            adc_cali_line_fitting_config_t cali_config = {
                .unit_id = unit,
                .atten = atten,
                .bitwidth = ADC_BITWIDTH_DEFAULT,
            };
            ret = adc_cali_create_scheme_line_fitting(&cali_config, &handle);
            if (ret == ESP_OK) {
                calibrated = true;
            }
        }
    #endif

        *out_handle = handle;
        if (ret == ESP_OK) {
            ESP_LOGI(TAG, "Calibration Success");
        } else if (ret == ESP_ERR_NOT_SUPPORTED || !calibrated) {
            ESP_LOGW(TAG, "eFuse not burnt, skip software calibration");
        } else {
            ESP_LOGE(TAG, "Invalid arg or no memory");
        }

        return calibrated;
    }

    ~PowerManagerNew() {
        if (timer_handle_) {
            esp_timer_stop(timer_handle_);
            esp_timer_delete(timer_handle_);
        }
        adc_battery_estimation_destroy(adc_battery_estimation_handle_);
    }

    bool IsCharging() {
        // 如果电量已经满了，则不再显示充电中
        if (battery_level_ >= 99.99) {
            return false;
        }
        return is_charging_;
    }

    bool IsDischarging() {
        // 没有区分充电和放电，所以直接返回相反状态
        return !is_charging_;
    }

    uint8_t GetBatteryLevel() {
        if(battery_level_ >= 99.9){
            return 100;
        }
        return (uint8_t)battery_level_;
    }

    void OnLowBatteryStatusChanged(std::function<void(bool)> callback) {
        on_low_battery_status_changed_ = callback;
    }

    void OnExtremeLowBatteryStatusChanged(std::function<void(bool)> callback) {
        on_extreme_low_battery_status_changed_ = callback;
    }

    void OnChargingStatusChanged(std::function<void(bool)> callback) {
        on_charging_status_changed_ = callback;
    }
};
