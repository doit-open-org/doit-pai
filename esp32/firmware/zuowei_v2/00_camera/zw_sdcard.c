#include "zw_sdcard.h"
#include "app/page/toast/toast.h"
#include "driver/gpio.h"
#include "driver/sdmmc_host.h"
#include "esp_err.h"
#include "esp_vfs_fat.h"
#include "ff.h"
#include "freertos/idf_additions.h"
#include "freertos/projdefs.h"
#include "hal/gpio_types.h"
#include "lvgl.h" // 添加LVGL头文件
#include "misc/lv_types.h"
#include "portmacro.h"
#include "sd_protocol_types.h"
#include "sdmmc_cmd.h"
#include "sys/dirent.h"
#include "vfs_fat_internal.h"
#include <stdbool.h>

#define TAG "zw_sdcard"
static sdmmc_card_t *card = NULL;
static QueueHandle_t xQueue;
static TaskHandle_t card_detect_task_handle = NULL;
static void (*sd_detect_callback)(bool inserted);
static void (*sd_on_mount_failed_callback)();
static bool inserted = false;
static bool mounted = false;

esp_err_t zw_sdcard_mount(bool format_if_mount_failed) {
  esp_err_t ret;

  esp_vfs_fat_sdmmc_mount_config_t mount_config = {
      .format_if_mount_failed = format_if_mount_failed,
      .max_files = ZW_SDCARD_MAX_OPEN_FILES,
      .allocation_unit_size = ZW_SDCARD_ALLOCATE_UNIT_SIZE,
      .disk_status_check_enable = ZW_SDCARD_DISK_CHECK,
  };

  sdmmc_host_t host = SDMMC_HOST_DEFAULT();
  host.slot = ZW_SDCARD_SDMMC_HOST;
  host.max_freq_khz = ZW_SDCARD_SDMMC_HOST_MAX_FREQ;

  sdmmc_slot_config_t slot_config = SDMMC_SLOT_CONFIG_DEFAULT();
  slot_config.width = 1;
  slot_config.clk = ZW_SDCARD_PIN_NUM_CLK;
  slot_config.cmd = ZW_SDCARD_PIN_NUM_CMD;
  slot_config.d0 = ZW_SDCARD_PIN_NUM_D0;

  slot_config.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;

  ESP_LOGI(TAG, "Mounting filesystem");
  ret = esp_vfs_fat_sdmmc_mount(ZW_SDCARD_MOUNTPOINT, &host, &slot_config,
                                &mount_config, &card);

  if (ret != ESP_OK) {
    if (ret == ESP_FAIL) {
      ESP_LOGE(TAG, "Failed to mount filesystem. "
                    "If you want the card to be formatted, set the "
                    "CONFIG_EXAMPLE_FORMAT_IF_MOUNT_FAILED menuconfig option.");
    } else {
      ESP_LOGE(TAG,
               "Failed to initialize the card (%s). "
               "Make sure SD card lines have pull-up resistors in place.",
               esp_err_to_name(ret));
    }
    return ret;
  }
  mounted = true;
  ESP_LOGI(TAG, "Filesystem mounted");

  // Card has been initialized, print its properties
  sdmmc_card_print_info(stdout, card);

  return ret;
}

esp_err_t zw_sdcard_unmount() {
  esp_err_t err = esp_vfs_fat_sdcard_unmount(ZW_SDCARD_MOUNTPOINT, card);
  if (err == ESP_OK) {
    // card = NULL;
    mounted = false;
  }
  return err;
}

esp_err_t zw_sdcard_init() {
  if (zw_sdcard_is_inserted() == false) {
    return ESP_FAIL;
  } else {
    inserted = true;
  }
  esp_err_t ret;
  vTaskDelay(pdMS_TO_TICKS(20));
  if (zw_sdcard_is_inserted()) {
    ret = zw_sdcard_mount(false);
    if (ret == ESP_FAIL && sd_on_mount_failed_callback != NULL) {
      sd_on_mount_failed_callback();
    }
  } else {
    ret = ESP_FAIL;
  }
  if (ret != ESP_OK) {
    ESP_LOGE(TAG, "sdcard mount failed.");
    return ret;
  }
  return ret;
}

void zw_sdcard_deinit() {
  zw_sdcard_unmount();
  ESP_LOGI(TAG, "Card unmounted");
}

static void card_detect_task(void *arg) {
  while (true) {
    bool current_state = false;
    if (xQueueReceive(xQueue, &current_state, portMAX_DELAY)) {
      while (xQueueReceive(xQueue, &current_state, pdMS_TO_TICKS(30))) {
        // 如果在30ms内又收到一次中断，忽略前一次，以最后一次为准
      }
      ESP_LOGI(TAG, "Card detect task received: %s",
               current_state ? "inserted" : "removed");
      sd_detect_callback(current_state);
      inserted = current_state;
      card_detect_task_handle = NULL;
      vTaskDelete(NULL);
    }
  }
}

IRAM_ATTR static void card_detect_isr_handler(void *arg) {
  if (sd_detect_callback) {
    bool item = !gpio_get_level(ZW_SDCARD_PIN_NUM_CD);
    xQueueSendFromISR(xQueue, &item, NULL);
  }
  if (card_detect_task_handle == NULL) {
    xTaskCreate(card_detect_task, "CardDetectTask", 1024 * 3, NULL, 6,
                &card_detect_task_handle);
  }
}

void zw_sdcard_set_detect_callback(void (*callback)(bool inserted)) {
  if (callback == NULL) {
    ESP_LOGE(TAG, "Callback function is null");
    return;
  }
  sd_detect_callback = callback;

  xQueue = xQueueCreate(10, 1); // Create a queue to handle card detect events
  if (xQueue == NULL) {
    ESP_LOGE(TAG, "Failed to create queue for card detect events");
    return;
  }

  ESP_LOGI(TAG, "Card detect callback registered");
  gpio_config_t io_conf = {
      .pin_bit_mask = 1ull << ZW_SDCARD_PIN_NUM_CD,
      .mode = GPIO_MODE_INPUT,
      .pull_up_en = true,
      .pull_down_en = true,
      .intr_type = GPIO_INTR_ANYEDGE, // Trigger on both edges
  };
  gpio_config(&io_conf);
  gpio_install_isr_service(ESP_INTR_FLAG_EDGE);
  gpio_isr_handler_add(ZW_SDCARD_PIN_NUM_CD, card_detect_isr_handler, NULL);
  gpio_set_intr_type(ZW_SDCARD_PIN_NUM_CD, GPIO_INTR_ANYEDGE);
  gpio_intr_enable(ZW_SDCARD_PIN_NUM_CD);
}

bool zw_sdcard_is_inserted() { return !gpio_get_level(ZW_SDCARD_PIN_NUM_CD); }

void zw_sdcard_set_on_mount_failed_callback(void (*callback)()) {
  sd_on_mount_failed_callback = callback;
  mounted = false;
}

// /**
//  * 快速格式化 SD 卡（仅初始化 FAT 表，不擦除数据区），这个需要事先mount好SD卡
//  * @param pdrv FatFs 驱动路径，NULL为默认
//  * @return ESP_OK 成功
//  */
// static esp_err_t sdcard_fast_format(const char *drv) {
//   FRESULT res;
//   esp_err_t err;
//   uint8_t *s_work_buf = NULL;
//   s_work_buf = malloc(32 * 1024); // 分配工作缓冲区
//   if (!s_work_buf) {
//     ESP_LOGE(TAG, "无法分配工作缓冲区");
//     return ESP_ERR_NO_MEM;
//   }
//   MKFS_PARM opt = {
//       .fmt = FM_FAT32 | FM_SFD, // FAT32 + 无分区表（快速格式化）
//       .n_fat = 1,               // FAT 表数量
//       .align = 0,               // 自动对齐
//       .n_root = 512,            // 根目录项数
//       .au_size = 0              // 自动选择簇大小
//   };
//   res = f_mkfs(drv == NULL ? "" : drv, &opt, s_work_buf, 32 * 1024);
//   if (res != FR_OK) {
//     free(s_work_buf);
//     ESP_LOGE(TAG, "快速格式化失败: %d", res);
//     return ESP_FAIL;
//   }
//   free(s_work_buf);
//   ESP_LOGI(TAG, "SD卡快速格式化成功！");
//   return ESP_OK;
// }

esp_err_t zw_sdcard_format_and_remount() {
  esp_vfs_fat_sdcard_format(ZW_SDCARD_MOUNTPOINT, card);
  return zw_sdcard_mount(true);
}

sdmmc_card_t *zw_sdcard_get_card() { return card; }

bool zw_sdcard_is_mounted() { return mounted; }

bool zw_sdcard_format() {
  // 格式化SD卡
  if (zw_sdcard_is_inserted()) {
    // esp_err_t err = sdcard_fast_format(NULL); // 快速格式化
    // if (err != ESP_OK) {
    //   ESP_LOGI(TAG, "快速格式化失败，尝试使用默认格式化方法");
    //   if (mounted) {
    //     zw_sdcard_unmount();
    //   }
    //   err = zw_sdcard_format_and_remount();
    //   if (err != ESP_OK) {
    //     ESP_LOGI(TAG, "默认格式化方法失败");
    //     return false;
    //   }
    // }

    // 单线模式最好只用quick模式吧，不要擦除，直接快速格式，否则速度太慢了
    esp_err_t err = zw_sdcard_wipe_and_format(ZW_WIPE_MODE_QUICK, 0x00, NULL);
    return err == ESP_OK;
  }
  return true;
}

/**
 * 擦除SD卡并格式化 V2（分级擦除，性能优化）
 * @param mode 擦除模式：QUICK/STANDARD/THOROUGH
 * @param wipe_pattern 擦除数据模式：0x00或0xFF
 * @param progress_callback 进度回调函数，可为NULL
 * @return ESP_OK 成功
 */
esp_err_t zw_sdcard_wipe_and_format(zw_sdcard_wipe_mode_t mode,
                                       uint8_t wipe_pattern,
                                       void (*progress_callback)(uint32_t current,
                                                                 uint32_t total)) {
  if (!zw_sdcard_is_inserted()) {
    ESP_LOGE(TAG, "SD卡未插入");
    return ESP_ERR_INVALID_STATE;
  }

  bool was_mounted = mounted && card != NULL;

  // 如果未挂载，先尝试挂载
  if (!was_mounted) {
    ESP_LOGI(TAG, "SD卡未挂载，尝试临时挂载");
    esp_err_t err = zw_sdcard_mount(false);
    if (err != ESP_OK) {
      ESP_LOGW(TAG, "挂载失败，尝试强制挂载并格式化");
      // 尝试强制挂载并格式化
      err = zw_sdcard_mount(true);
      if (err != ESP_OK) {
        ESP_LOGE(TAG, "强制挂载并格式化失败: %s", esp_err_to_name(err));
        return err;
      }
      ESP_LOGI(TAG, "强制格式化成功");
      // 模式改为QUICK，因为已经格式化过了
      mode = ZW_WIPE_MODE_QUICK;
    }
  }

  if (wipe_pattern != 0x00 && wipe_pattern != 0xFF) {
    wipe_pattern = 0xFF;
  }

  ESP_LOGI(TAG, "开始擦除SD卡 (模式=%d, 擦除数据=0x%02X)", mode, wipe_pattern);

  size_t sector_count = card->csd.capacity;
  size_t sector_size = card->csd.sector_size;
  uint32_t total_mb = (uint32_t)((uint64_t)sector_count * sector_size /
                                 (1024 * 1024));

  // QUICK模式：直接格式化
  if (mode == ZW_WIPE_MODE_QUICK) {
    ESP_LOGI(TAG, "使用快速擦除模式（仅格式化FAT表）");
    goto do_format;
  }

  // STANDARD和THOROUGH模式：覆盖写入
#define WIPE_BUFFER_SIZE (1024 * 1024)
  uint8_t *wipe_buffer = malloc(WIPE_BUFFER_SIZE);
  if (!wipe_buffer) {
    ESP_LOGE(TAG, "无法分配擦除缓冲区");
    return ESP_ERR_NO_MEM;
  }

  uint8_t *verify_buffer = NULL;
  if (mode == ZW_WIPE_MODE_THOROUGH) {
    verify_buffer = malloc(WIPE_BUFFER_SIZE);
    if (!verify_buffer) {
      free(wipe_buffer);
      ESP_LOGE(TAG, "无法分配验证缓冲区");
      return ESP_ERR_NO_MEM;
    }
  }

  memset(wipe_buffer, wipe_pattern, WIPE_BUFFER_SIZE);
  size_t sectors_per_buffer = WIPE_BUFFER_SIZE / sector_size;
#define MAX_RETRY 3
  uint32_t bad_sector_count = 0;

  ESP_LOGI(TAG, "开始擦除SD卡数据区 (缓冲区=%u KB)...",
           WIPE_BUFFER_SIZE / 1024);
  if (progress_callback) {
    progress_callback(0, sector_count);
  }

  for (size_t sector = 0; sector < sector_count; sector += sectors_per_buffer) {
    size_t sectors_to_write =
        (sector + sectors_per_buffer) > sector_count
            ? (sector_count - sector)
            : sectors_per_buffer;

    bool write_success = false;
    for (int retry = 0; retry < MAX_RETRY && !write_success; retry++) {
      esp_err_t ret =
          sdmmc_write_sectors(card, wipe_buffer, sector, sectors_to_write);
      if (ret == ESP_OK) {
        write_success = true;
      } else if (retry < MAX_RETRY - 1) {
        ESP_LOGW(TAG, "写入扇区 %u 失败，重试 %d/%d", sector, retry + 1,
                 MAX_RETRY - 1);
        vTaskDelay(pdMS_TO_TICKS(10));
      }
    }

    if (!write_success) {
      ESP_LOGE(TAG, "写入扇区 %u 失败", sector);
      bad_sector_count += sectors_to_write;
      free(wipe_buffer);
      if (verify_buffer) {
        free(verify_buffer);
      }
      return ESP_FAIL;
    }

    // THOROUGH模式：验证
    if (mode == ZW_WIPE_MODE_THOROUGH && verify_buffer) {
      bool verify_success = false;
      for (int retry = 0; retry < MAX_RETRY && !verify_success; retry++) {
        esp_err_t ret =
            sdmmc_read_sectors(card, verify_buffer, sector, sectors_to_write);
        if (ret == ESP_OK) {
          if (memcmp(wipe_buffer, verify_buffer,
                     sectors_to_write * sector_size) == 0) {
            verify_success = true;
          } else {
            ESP_LOGW(TAG, "扇区 %u 数据不匹配，重试 %d/%d", sector,
                     retry + 1, MAX_RETRY);
            if (retry < MAX_RETRY - 1) {
              vTaskDelay(pdMS_TO_TICKS(10));
            }
          }
        } else {
          ESP_LOGW(TAG, "读取扇区 %u 失败，重试 %d/%d", sector, retry + 1,
                   MAX_RETRY);
          if (retry < MAX_RETRY - 1) {
            vTaskDelay(pdMS_TO_TICKS(10));
          }
        }
      }

      if (!verify_success) {
        ESP_LOGW(TAG, "扇区 %u 验证失败", sector);
        bad_sector_count += sectors_to_write;
      }
    }

    static uint32_t last_reported_mb = 0;
    uint32_t current_mb = (uint32_t)((uint64_t)(sector + sectors_to_write) *
                                      sector_size / (1024 * 1024));
    if (current_mb > last_reported_mb ||
        (sector + sectors_to_write) >= sector_count) {
      ESP_LOGI(TAG, "擦除进度: %u / %u MB", current_mb, total_mb);
      last_reported_mb = current_mb;
    }

    if (progress_callback && (sector % (sectors_per_buffer * 64) == 0)) {
      progress_callback(sector, sector_count);
    }
  }

  free(wipe_buffer);
  if (verify_buffer) {
    free(verify_buffer);
  }

  ESP_LOGI(TAG, "SD卡擦除完成");
  if (bad_sector_count > 0) {
    ESP_LOGW(TAG, "检测到 %u 个问题扇区", bad_sector_count);
  }

do_format:
  if (progress_callback) {
    progress_callback(sector_count, sector_count);
  }

  ESP_LOGI(TAG, "开始格式化SD卡");

  // 如果之前已挂载，先卸载
  if (was_mounted) {
    ESP_LOGI(TAG, "卸载SD卡");
    esp_err_t err = zw_sdcard_unmount();
    if (err != ESP_OK) {
      ESP_LOGW(TAG, "卸载SD卡失败: %s", esp_err_to_name(err));
    }
  }

  // 使用ESP-IDF的格式化并重新挂载
  esp_err_t err = zw_sdcard_format_and_remount();
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "格式化失败: %s", esp_err_to_name(err));
    return err;
  }

  ESP_LOGI(TAG, "SD卡擦除并格式化成功完成");
  return ESP_OK;
}