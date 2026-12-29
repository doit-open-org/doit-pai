#pragma once
#ifdef __cplusplus
extern "C" {
#endif

#include "sdkconfig.h"
#include "driver/sdmmc_host.h"
#include "esp_err.h"

#define ZW_SDCARD_MOUNTPOINT "/sdcard"
#define ZW_SDCARD_MAX_OPEN_FILES 3
#define ZW_SDCARD_ALLOCATE_UNIT_SIZE 1024 * 8
#define ZW_SDCARD_DISK_CHECK true

#define ZW_SDCARD_PIN_NUM_CMD CONFIG_TF_DI_GPIO
#define ZW_SDCARD_PIN_NUM_D0 CONFIG_TF_DO_GPIO
#define ZW_SDCARD_PIN_NUM_CLK CONFIG_TF_SCLK_GPIO
#define ZW_SDCARD_PIN_NUM_CS CONFIG_TF_CS_GPIO
#define ZW_SDCARD_PIN_NUM_CD CONFIG_TF_CD_GPIO
#define ZW_SDCARD_SDMMC_HOST SDMMC_HOST_SLOT_0
#define ZW_SDCARD_SDMMC_HOST_MAX_FREQ SDMMC_FREQ_HIGHSPEED
// #define ZW_SDCARD_SDMMC_HOST_MAX_FREQ SDMMC_FREQ_DEFAULT

esp_err_t zw_sdcard_init();
void zw_sdcard_deinit();
void zw_sdcard_set_detect_callback(void (*callback)(bool inserted));
bool zw_sdcard_is_inserted();
void zw_sdcard_set_on_mount_failed_callback(void (*callback)());
esp_err_t zw_sdcard_format_and_remount();
sdmmc_card_t *zw_sdcard_get_card();
esp_err_t zw_sdcard_mount(bool format_if_mount_failed);
esp_err_t zw_sdcard_unmount();
bool zw_sdcard_is_mounted();

bool zw_sdcard_format();

typedef enum {
  ZW_WIPE_MODE_QUICK = 0,    // 仅格式化FAT表（最快，数据可恢复）
  ZW_WIPE_MODE_STANDARD = 1, // 覆盖写入，不验证（平衡）
  ZW_WIPE_MODE_THOROUGH = 2, // 覆盖写入+验证（最慢，可修复错误）
} zw_sdcard_wipe_mode_t;

// 单线模式最好只用quick模式吧，太慢了
esp_err_t zw_sdcard_wipe_and_format(zw_sdcard_wipe_mode_t mode,
                                       uint8_t wipe_pattern,
                                       void (*progress_callback)(uint32_t current,
                                                                 uint32_t total));


#ifdef __cplusplus
}
#endif
