#include "FreeRTOSConfig.h"
#include "assets/lang_config.h"
#include "display.h"
#include "esp_log.h"
// #include "hal/usb_serial_jtag_ll.h"
// #include "nvs.h"
// #include "nvs_flash.h"
#include "tinyusb.h"
#include "tinyusb_cdc_acm.h"
#include "tinyusb_console.h"
#include "tinyusb_default_config.h"
#include "tinyusb_msc.h"
#include "zw_sdcard.h"

#define TAG "ZwUsbMscController"
// #define NVS_NAMESPACE "usb_mode"
// #define NVS_KEY_MODE "usb_mode"

class ZwUsbMscController {
private:
  bool is_initialized_;
  bool is_usb_mounted_;
  // bool is_device_mode_;
  bool is_msc_driver_installed_;
  tinyusb_msc_storage_handle_t storage_handle_;

  // bool IsUsbConnectedViaPhy() const;

  static void UsbEventCallbackStatic(tinyusb_event_t *event, void *arg) {
    auto controller = static_cast<ZwUsbMscController *>(arg);
    if (controller == nullptr) {
      return;
    }

    switch (event->id) {
    case TINYUSB_EVENT_ATTACHED:
      ESP_LOGI(TAG, "USB attached");
      break;
    case TINYUSB_EVENT_DETACHED:
      ESP_LOGI(TAG, "USB detached");
      // if (controller->is_device_mode_) {
      // controller->SwitchToJtagMode(false, true);
      controller->Deinitialize();
      if (Display::LockLvgl()) {
        Display::OpenToast(3000, Lang::Strings::USB_MSC_DETACHED_REBOOTING);
        Display::UnlockLvgl();
      }
      vTaskDelay(pdMS_TO_TICKS(3000));
      esp_restart();
      // }
      break;
    default:
      break;
    }
  }
  static void StorageEventCallbackStatic(tinyusb_msc_storage_handle_t handle,
                                         tinyusb_msc_event_t *event,
                                         void *arg) {
    (void)handle;
    auto controller = static_cast<ZwUsbMscController *>(arg);

    if (event == nullptr || controller == nullptr) {
      return;
    }

    ESP_LOGI(TAG, "***************MSC event id=%d mount_point=%d", event->id,
             event->mount_point);

    if (event->id == TINYUSB_MSC_EVENT_MOUNT_COMPLETE &&
        event->mount_point == TINYUSB_MSC_STORAGE_MOUNT_APP) {
      // if (controller->is_device_mode_) {
      // ESP_LOGI(
      //     TAG,
      //     "MSC unmounted from USB, switching to JTAG mode without
      //     restart...");
      // controller->SwitchToJtagMode(false, true);
      controller->Deinitialize();
      if (Display::LockLvgl()) {
        Display::OpenToast(3000,
                           Lang::Strings::USB_MSC_SD_CARD_EJECTED_REBOOTING);
        Display::UnlockLvgl();
      }
      vTaskDelay(pdMS_TO_TICKS(3000));
      esp_restart();
      // }
    }
  }

public:
  ZwUsbMscController()
      : is_initialized_(false), is_usb_mounted_(false),
        is_msc_driver_installed_(false), storage_handle_(NULL) {}

  ~ZwUsbMscController() {
    if (is_initialized_) {
      Deinitialize();
    }
  }

  static ZwUsbMscController &GetInstance() {
    static ZwUsbMscController instance;
    return instance;
  }

  // bool IsDeviceMode() const { return is_device_mode_; }

  // bool IsUsbAttached() const { return IsUsbConnectedViaPhy(); }

  // bool Initialize() {
  // uint8_t mode_value;
  // nvs_handle_t nvs_handle;
  // esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &nvs_handle);
  // if (err == ESP_OK) {
  //   err = nvs_get_u8(nvs_handle, NVS_KEY_MODE, &mode_value);
  //   nvs_close(nvs_handle);
  // }

  //   if (err == ESP_OK && mode_value == 1) {
  //     ESP_LOGI(TAG, "Device mode requested from NVS");
  //     return InitializeDeviceMode();
  //   } else {
  //     ESP_LOGI(TAG, "JTAG mode (default), no action");
  //     return true;
  //   }
  // }

  bool InitializeDeviceMode() {
    // if (is_device_mode_) {
    //   ESP_LOGW(TAG, "Already in device mode");
    //   return true;
    // }

    esp_err_t ret;
    // nvs_handle_t nvs_handle;

    sdmmc_card_t *card = zw_sdcard_get_card();
    int retry_count = 0;
    const int max_retries = 20;

    while (retry_count < max_retries && card == NULL) {
      ESP_LOGW(TAG, "SD card not available, retrying... (%d/%d)",
               retry_count + 1, max_retries);
      vTaskDelay(pdMS_TO_TICKS(100));
      card = zw_sdcard_get_card();
      retry_count++;
    }

    // if(zw_sdcard_is_mounted()){
    //   zw_sdcard_unmount();
    // }

    if (card == NULL) {
      ESP_LOGE(TAG, "SD card not available, cannot initialize MSC");
      return false;
    }
    ESP_LOGI(TAG, "SD card available for MSC");

    tinyusb_msc_storage_config_t storage_cfg;
    storage_cfg.medium.card = card;
    storage_cfg.fat_fs.base_path = ZW_SDCARD_MOUNTPOINT;
    storage_cfg.fat_fs.do_not_format = true;
    storage_cfg.fat_fs.config.max_files = ZW_SDCARD_MAX_OPEN_FILES;
    storage_cfg.fat_fs.config.disk_status_check_enable = ZW_SDCARD_DISK_CHECK;
    storage_cfg.fat_fs.config.allocation_unit_size = ZW_SDCARD_ALLOCATE_UNIT_SIZE;
    storage_cfg.fat_fs.config.format_if_mount_failed = false;
    storage_cfg.mount_point = TINYUSB_MSC_STORAGE_MOUNT_USB;

    tinyusb_msc_driver_config_t msc_cfg = {};
    msc_cfg.user_flags.auto_mount_off = 1;
    msc_cfg.callback = StorageEventCallbackStatic;
    msc_cfg.callback_arg = this;
    ret = tinyusb_msc_install_driver(&msc_cfg);
    if (ret != ESP_OK && ret != ESP_ERR_INVALID_STATE) {
      ESP_LOGE(TAG, "Failed to install MSC driver: %s", esp_err_to_name(ret));
      return false;
    }
    is_msc_driver_installed_ = (ret == ESP_OK);

    ret = tinyusb_msc_new_storage_sdmmc(&storage_cfg, &storage_handle_);
    if (ret != ESP_OK || storage_handle_ == NULL) {
      ESP_LOGE(TAG, "Failed to create MSC storage: %s", esp_err_to_name(ret));
      if (is_msc_driver_installed_) {
        tinyusb_msc_uninstall_driver();
        is_msc_driver_installed_ = false;
      }
      return false;
    }
    ESP_LOGI(TAG, "MSC storage created successfully");

    ret = tinyusb_msc_set_storage_mount_point(storage_handle_,
                                              TINYUSB_MSC_STORAGE_MOUNT_APP);
    if (ret != ESP_OK) {
      ESP_LOGE(TAG, "Failed to set storage mount point: %s",
               esp_err_to_name(ret));
    } else {
      ESP_LOGI(TAG, "Storage mounted to APP");
    }

    tinyusb_config_t tusb_cfg = TINYUSB_DEFAULT_CONFIG();
    tusb_cfg.port = TINYUSB_PORT_FULL_SPEED_0;
    tusb_cfg.event_cb = UsbEventCallbackStatic;
    tusb_cfg.event_arg = this;
    tusb_cfg.task.size = 1024 * 8;
    tusb_cfg.task.priority = configMAX_PRIORITIES - 1;
    tusb_cfg.task.xCoreID = 1;

    ret = tinyusb_driver_install(&tusb_cfg);
    if (ret != ESP_OK) {
      ESP_LOGE(TAG, "Failed to install tinyusb driver: %s",
               esp_err_to_name(ret));
      tinyusb_msc_delete_storage(storage_handle_);
      storage_handle_ = NULL;
      return false;
    }
    ESP_LOGI(TAG, "TinyUSB driver installed successfully");

    const tinyusb_config_cdcacm_t acm_cfg = {
        .cdc_port = TINYUSB_CDC_ACM_0,
        .callback_rx = NULL,
        .callback_rx_wanted_char = NULL,
        .callback_line_state_changed = NULL,
        .callback_line_coding_changed = NULL,
    };
    ret = tinyusb_cdcacm_init(&acm_cfg);
    if (ret != ESP_OK) {
      ESP_LOGE(TAG, "Failed to initialize CDC ACM: %s", esp_err_to_name(ret));
      tinyusb_msc_delete_storage(storage_handle_);
      storage_handle_ = NULL;
      tinyusb_driver_uninstall();
      return false;
    }
    ESP_LOGI(TAG, "USB CDC ACM initialized successfully");

    ret = tinyusb_console_init(0);
    if (ret != ESP_OK) {
      ESP_LOGW(TAG, "Failed to initialize USB CDC console: %s",
               esp_err_to_name(ret));
    } else {
      ESP_LOGI(TAG, "USB CDC console initialized");
    }

    is_initialized_ = true;
    is_usb_mounted_ = false;
    // is_device_mode_ = true;

    // ret = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs_handle);
    // if (ret == ESP_OK) {
    //   uint8_t mode = 1;
    //   nvs_set_u8(nvs_handle, NVS_KEY_MODE, mode);
    //   nvs_close(nvs_handle);
    //   ESP_LOGI(TAG, "Saved device mode to NVS");
    // }

    ESP_LOGI(TAG, "USB MSC initialized successfully");
    return true;
  }

  void Deinitialize() {
    if (!is_initialized_) {
      return;
    }

    ESP_LOGI(TAG, "Deinitializing USB MSC...");

    // esp_err_t ret = tinyusb_msc_set_storage_mount_point(storage_handle_,
    //                                           TINYUSB_MSC_STORAGE_MOUNT_APP);
    // if (ret != ESP_OK) {
    //   ESP_LOGE(TAG, "Failed to set storage mount point: %s",
    //            esp_err_to_name(ret));
    // } else {
    //   ESP_LOGI(TAG, "Storage mounted to APP");
    // }

    if (storage_handle_ != NULL) {
      tinyusb_msc_delete_storage(storage_handle_);
      storage_handle_ = NULL;
    }
    if (is_msc_driver_installed_) {
      tinyusb_msc_uninstall_driver();
      is_msc_driver_installed_ = false;
    }

    tinyusb_driver_uninstall();

    is_initialized_ = false;
    is_usb_mounted_ = false;
    // is_device_mode_ = false;
    ESP_LOGI(TAG, "USB MSC deinitialized");
  }

  // void SwitchToJtagMode(bool with_delay = false, bool no_restart = false) {
  //   if (!is_device_mode_) {
  //     ESP_LOGW(TAG, "Already in JTAG mode");
  //     return;
  //   }

  //   ESP_LOGI(TAG, "Switching to JTAG mode%s...",
  //            no_restart ? " without restart" : " and restarting...");

  //   Deinitialize();

  //   nvs_handle_t nvs_handle;
  //   esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs_handle);
  //   if (err == ESP_OK) {
  //     uint8_t mode = 0;
  //     nvs_set_u8(nvs_handle, NVS_KEY_MODE, mode);
  //     nvs_close(nvs_handle);
  //     ESP_LOGI(TAG, "Saved JTAG mode to NVS");
  //   }

  //   if (no_restart) {
  //     ESP_LOGI(TAG, "Reconfiguring USB PHY for USB Serial JTAG...");

  //     usb_serial_jtag_ll_phy_enable_external(false);

  //     ESP_LOGI(TAG, "USB PHY switched to USB Serial JTAG mode");

  //     if (Display::LockLvgl()) {
  //       toast_open(3000, "已恢复为 JTAG 串口模式\n请重新插拔 USB 线");
  //       Display::UnlockLvgl();
  //     }
  //   } else {
  //     if (with_delay) {
  //       if (Display::LockLvgl()) {
  //         toast_open(2000, "已恢复为 JTAG 串口模式\n3秒后重启...");
  //         Display::UnlockLvgl();
  //       }
  //       ESP_LOGI(TAG, "Waiting 3s before restart...");
  //       vTaskDelay(pdMS_TO_TICKS(3000));
  //     } else {
  //       vTaskDelay(pdMS_TO_TICKS(100));
  //     }

  //     esp_restart();
  //   }
  // }

  // void RequestDeviceMode() {
  //   nvs_handle_t nvs_handle;
  //   esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs_handle);
  //   if (err == ESP_OK) {
  //     uint8_t mode = 1;
  //     nvs_set_u8(nvs_handle, NVS_KEY_MODE, mode);
  //     nvs_close(nvs_handle);
  //     ESP_LOGI(TAG, "Saved device mode to NVS");
  //   }

  //   ESP_LOGI(TAG, "Device mode requested, restarting...");
  //   vTaskDelay(pdMS_TO_TICKS(100));

  //   esp_restart();
  // }

  bool IsInitialized() const { return is_initialized_; }

  bool IsUsbMounted() const { return is_usb_mounted_; }

  bool ExposeToUsb() {
    if (!is_initialized_) {
      ESP_LOGE(TAG, "MSC not initialized");
      return false;
    }

    esp_err_t ret;
    tinyusb_msc_mount_point_t mount_point;
    ret = tinyusb_msc_get_storage_mount_point(storage_handle_, &mount_point);
    if (ret != ESP_OK) {
      ESP_LOGE(TAG, "Failed to get mount point: %s", esp_err_to_name(ret));
      return false;
    }

    if (mount_point == TINYUSB_MSC_STORAGE_MOUNT_USB) {
      ESP_LOGW(TAG, "Storage already exposed to USB");
      is_usb_mounted_ = true;
      return true;
    }

    ret = tinyusb_msc_set_storage_mount_point(storage_handle_,
                                              TINYUSB_MSC_STORAGE_MOUNT_USB);
    if (ret != ESP_OK) {
      ESP_LOGE(TAG, "Failed to expose storage to USB: %s",
               esp_err_to_name(ret));
      return false;
    }

    ESP_LOGI(TAG, "Storage exposed to USB host");
    is_usb_mounted_ = true;
    return true;
  }

  bool MountToApp() {
    if (!is_initialized_) {
      ESP_LOGE(TAG, "MSC not initialized");
      return false;
    }

    esp_err_t ret;
    tinyusb_msc_mount_point_t mount_point;
    ret = tinyusb_msc_get_storage_mount_point(storage_handle_, &mount_point);
    if (ret != ESP_OK) {
      ESP_LOGE(TAG, "Failed to get mount point: %s", esp_err_to_name(ret));
      return false;
    }

    if (mount_point == TINYUSB_MSC_STORAGE_MOUNT_APP) {
      ESP_LOGW(TAG, "Storage already mounted to APP");
      is_usb_mounted_ = false;
      return true;
    }

    ret = tinyusb_msc_set_storage_mount_point(storage_handle_,
                                              TINYUSB_MSC_STORAGE_MOUNT_APP);
    if (ret != ESP_OK) {
      ESP_LOGE(TAG, "Failed to mount storage to APP: %s", esp_err_to_name(ret));
      return false;
    }

    ESP_LOGI(TAG, "Storage mounted to application");
    is_usb_mounted_ = false;
    return true;
  }

  tinyusb_msc_storage_handle_t GetStorageHandle() const {
    return storage_handle_;
  }
};

// bool ZwUsbMscController::IsUsbConnectedViaPhy() const {
// #if CONFIG_IDF_TARGET_ESP32S3
//   return usb_serial_jtag_ll_phy_is_pad_enabled();
// #else
//   return false;
// #endif
// }
