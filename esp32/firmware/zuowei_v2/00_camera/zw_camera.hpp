#ifndef __ZW_CAMERA_HPP_
#define __ZW_CAMERA_HPP_

#include "assets/lang_config.h"
#include "esp32_camera.h"
#include "esp_camera.h"
#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/idf_additions.h"
#include "freertos/projdefs.h"
#include "img_converters.h"
#include "jpeg_frame_encode.h"
#include "lvgl.h"
#include "misc/lv_color.h"
#include "portmacro.h"
#include "power_manager.h"
#include "esp_vfs_fat.h"
#include "sensor.h"
#include "system_info.h"
#include <cstdint>
#include <cstring>
#include <string>
#include <sys/unistd.h>
#include <thread>
#include <vector>

extern "C" {
#include "app/page/toast/toast.h"
}

#define TAG "ZwCamera"

typedef enum {
  ZwCameraCaptureSizePreview,
  ZwCameraCaptureSizeHighQuality,
} zw_camera_capture_size_t;

extern "C" void cam_stop(void);
extern "C" void cam_start(void);

class ZwCamera {
private:
  camera_config_t config_;
  lv_image_dsc_t preview_image_;
  lv_image_dsc_t high_quality_image_;
  camera_fb_t *fb_ = nullptr;
  camera_fb_t fb_freez_ = {};
  framesize_t preview_image_framesize_;
  framesize_t high_quality_framesize_;
  zw_camera_capture_size_t current_capture_size_ = ZwCameraCaptureSizePreview;
  bool is_start_ = false;
  SemaphoreHandle_t update_semaphore_ = NULL;
  std::thread encoder_thread_;
  std::string explain_url_;
  std::string explain_token_;
  bool is_explaining = false;
  bool is_uploading = false;

  // uint8_t *bmp_buf = NULL;

  class SemaphoreGuard {
  public:
    SemaphoreGuard(SemaphoreHandle_t semaphore, TickType_t timeout)
        : semaphore_(semaphore) {
      if (semaphore_) {
        locked_ = xSemaphoreTake(semaphore_, timeout) == pdTRUE;
      }
    }
    ~SemaphoreGuard() {
      if (locked_) {
        xSemaphoreGive(semaphore_);
      }
    }
    bool Locked() const { return locked_; }
    void Unlock() {
      if (locked_) {
        xSemaphoreGive(semaphore_);
        locked_ = false;
      }
    }

  private:
    SemaphoreHandle_t semaphore_ = nullptr;
    bool locked_ = false;
  };

  class FlagGuard {
  public:
    explicit FlagGuard(bool &flag) : flag_(flag) { flag_ = true; }
    ~FlagGuard() { flag_ = false; }

  private:
    bool &flag_;
  };

  class QueueGuard {
  public:
    QueueGuard(QueueHandle_t queue, ZwCamera *owner)
        : queue_(queue), owner_(owner) {}
    ~QueueGuard() {
      if (queue_) {
        if (owner_) {
          owner_->DrainJpegQueue(queue_);
        }
        vQueueDelete(queue_);
      }
    }
    QueueHandle_t Get() const { return queue_; }
    QueueHandle_t Release() {
      QueueHandle_t tmp = queue_;
      queue_ = nullptr;
      return tmp;
    }

  private:
    QueueHandle_t queue_ = nullptr;
    ZwCamera *owner_ = nullptr;
  };

  void ShowToast(const char *message, uint32_t duration_ms) const {
    if (esp_lv_adapter_lock(100) == ESP_OK) {
      toast_open(duration_ms, message);
      esp_lv_adapter_unlock();
    }
  }

  void DrainJpegQueue(QueueHandle_t queue) {
    if (!queue) {
      return;
    }
    JpegChunk chunk;
    while (xQueueReceive(queue, &chunk, 0) == pdPASS) {
      if (chunk.data) {
        heap_caps_free(chunk.data);
      } else {
        break;
      }
    }
  }

  void SwapRgb565(uint16_t *dst, const uint16_t *src, size_t pixel_count) {
    size_t i = 0;
    for (; i + 15 < pixel_count; i += 16) {
      dst[i] = __builtin_bswap16(src[i]);
      dst[i + 1] = __builtin_bswap16(src[i + 1]);
      dst[i + 2] = __builtin_bswap16(src[i + 2]);
      dst[i + 3] = __builtin_bswap16(src[i + 3]);
      dst[i + 4] = __builtin_bswap16(src[i + 4]);
      dst[i + 5] = __builtin_bswap16(src[i + 5]);
      dst[i + 6] = __builtin_bswap16(src[i + 6]);
      dst[i + 7] = __builtin_bswap16(src[i + 7]);
      dst[i + 8] = __builtin_bswap16(src[i + 8]);
      dst[i + 9] = __builtin_bswap16(src[i + 9]);
      dst[i + 10] = __builtin_bswap16(src[i + 10]);
      dst[i + 11] = __builtin_bswap16(src[i + 11]);
      dst[i + 12] = __builtin_bswap16(src[i + 12]);
      dst[i + 13] = __builtin_bswap16(src[i + 13]);
      dst[i + 14] = __builtin_bswap16(src[i + 14]);
      dst[i + 15] = __builtin_bswap16(src[i + 15]);
    }
    for (; i < pixel_count; ++i) {
      dst[i] = __builtin_bswap16(src[i]);
    }
  }

public:
  ZwCamera(const camera_config_t &config,
           const framesize_t high_quality_framesize,
           bool open_defualt = false) {
    config_ = config;
    preview_image_framesize_ = config_.frame_size;
    high_quality_framesize_ = high_quality_framesize;
    // 初始化预览图片的内存
    memset(&preview_image_, 0, sizeof(preview_image_));
    preview_image_.header.magic = LV_IMAGE_HEADER_MAGIC;
    preview_image_.header.cf = LV_COLOR_FORMAT_RGB565;
    preview_image_.header.flags = LV_IMAGE_FLAGS_MODIFIABLE;
    preview_image_.header.w = resolution[config_.frame_size].width;
    preview_image_.header.h = resolution[config_.frame_size].height;
    preview_image_.header.stride = preview_image_.header.w * 2;
    preview_image_.data_size =
        preview_image_.header.w * preview_image_.header.h * 2;
    preview_image_.data = (uint8_t *)heap_caps_malloc(preview_image_.data_size,
                                                      MALLOC_CAP_SPIRAM);
    memset((void *)preview_image_.data, 0x00, preview_image_.data_size);
    if (preview_image_.data == nullptr) {
      ESP_LOGE(TAG, "Failed to allocate memory for preview image");
      return;
    }
    if (preview_image_framesize_ != high_quality_framesize_) {
      // 初始化高清图片的内存
      memset(&high_quality_image_, 0, sizeof(high_quality_image_));
      high_quality_image_.header.magic = LV_IMAGE_HEADER_MAGIC;
      high_quality_image_.header.cf = LV_COLOR_FORMAT_RGB565;
      high_quality_image_.header.flags =
          LV_IMAGE_FLAGS_ALLOCATED | LV_IMAGE_FLAGS_MODIFIABLE;
      high_quality_image_.header.w =
      resolution[high_quality_framesize].width; high_quality_image_.header.h
      = resolution[high_quality_framesize].height;
      high_quality_image_.header.stride = high_quality_image_.header.w * 2;
      high_quality_image_.data_size =
          high_quality_image_.header.w * high_quality_image_.header.h * 2;
      high_quality_image_.data = (uint8_t *)heap_caps_malloc(
          high_quality_image_.data_size, MALLOC_CAP_SPIRAM);
      if (high_quality_image_.data == nullptr) {
        ESP_LOGE(TAG, "Failed to allocate memory for high quality image");
        return;
      }
    }

    // 是否默认打开
    if (open_defualt == true) {
      esp_err_t err = esp_camera_init(&config_);
      is_start_ = true;
      if (err != ESP_OK) {
        ESP_LOGE(TAG, "camera can not initialized");
        is_start_ = false;
      }
    }
    update_semaphore_ = xSemaphoreCreateMutex();
    if (update_semaphore_ == NULL) {
      ESP_LOGE(TAG, "update_semaphore_ create error");
    }
  }

  camera_config_t &GetCameraConfig() { return config_; }

  lv_image_dsc_t *GetPreviewImage() { return &preview_image_; }

  lv_image_dsc_t *GetHighQualiltyImage() {
    if (preview_image_framesize_ == high_quality_framesize_) {
      return &preview_image_;
    } else {
      return &high_quality_image_;
    }
  }

  bool Open() {
    SemaphoreGuard guard(update_semaphore_, pdMS_TO_TICKS(2000));
    if (!guard.Locked()) {
      ESP_LOGW(TAG, "can not take update_semaphore_");
      return false;
    }
    if (is_start_ == true) {
      return true;
    }
    // memset((void *)preview_image_.data, 0x00,
    //        preview_image_.data_size); // 将图片数据清空（黑色）
    esp_err_t err = esp_camera_init(&config_);
    is_start_ = true;
    if (err != ESP_OK) {
      ESP_LOGE(TAG, "camera can not initialized");
      is_start_ = false;
      return false;
    }
    return true;
  }
  bool Stop() {
    if (is_start_ == false) {
      return true;
    }
    SemaphoreGuard guard(update_semaphore_, pdMS_TO_TICKS(10000));
    if (!guard.Locked()) {
      ESP_LOGW(TAG, "cam stop: can not take update_semaphore_");
      return false;
    }
    esp_err_t err = esp_camera_deinit();
    is_start_ = false;
    if (err != ESP_OK) {
      ESP_LOGE(TAG, "camera can not close");
      is_start_ = true;
      return false;
    }
    ESP_LOGI(TAG, "camera stopped");
    return true;
  }

  bool GetIsStart() { return is_start_; }

  framesize_t GetPreviewFramesize() { return preview_image_framesize_; }
  framesize_t GetHighQualityFramesize() { return high_quality_framesize_; }

  // 切换捕获模式（捕获预览画面还是高质量画面）
  bool SwitchCaptureSize(zw_camera_capture_size_t capture_size) {
    SemaphoreGuard guard(update_semaphore_, pdMS_TO_TICKS(2000));
    if (!guard.Locked()) {
      ESP_LOGW(TAG, "can not take update_semaphore_");
      return false;
    }
    if (is_start_ == false) {
      ESP_LOGE(TAG, "switch capture size err: camera not open");
      return false;
    }
    int free_psram = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    ESP_LOGI(TAG, "free_psram:%d", free_psram);

    esp_err_t err;
    if (capture_size == ZwCameraCaptureSizePreview) {
      esp_camera_deinit();
      config_.frame_size = preview_image_framesize_;
      config_.fb_count = 2;
      err = esp_camera_init(&config_);
      current_capture_size_ = ZwCameraCaptureSizePreview;
    } else {
      esp_camera_deinit();
      vTaskDelay(pdMS_TO_TICKS(50));
      config_.frame_size = high_quality_framesize_;
      config_.fb_count = 1; // 防止内存不够
      err = esp_camera_init(&config_);
      current_capture_size_ = ZwCameraCaptureSizeHighQuality;
    }
    return err == ESP_OK;
  }
  zw_camera_capture_size_t GetCaptureSize() { return current_capture_size_; }

  bool Update() {
    if (is_explaining == true) {
      return false;
    }

    if (is_start_ == false) {
      ESP_LOGE(TAG, "update frame err: camera not open");
      return false;
    }

    SemaphoreGuard guard(update_semaphore_, pdMS_TO_TICKS(100));
    if (!guard.Locked()) {
      ESP_LOGW(TAG, "can not take update_semaphore_");
      return false;
    }

    if (fb_ != NULL) {
      esp_camera_fb_return(fb_);
      fb_ = NULL;
    }
    fb_ = esp_camera_fb_get();
    if (fb_ == NULL) {
      ESP_LOGE(TAG, "frame get error, NULL");
      return false;
    }

    CopyToFbFreez(fb_);

    if (preview_image_.data_size == 0 || !preview_image_.data) {
      ESP_LOGE(TAG, "invalid preview image data");
      return false;
    }
    // 直接使用预览图像数据
    uint16_t *dst = (uint16_t *)(preview_image_.data);
    const uint16_t *src = (const uint16_t *)(fb_->buf);
    const size_t pixel_count = fb_->len / sizeof(uint16_t);
    SwapRgb565(dst, src, pixel_count);

    return true;
  }

  // 将图片数据复制到fb_freez_
  void CopyToFbFreez(camera_fb_t *fb_to_copy, bool swap_rgb565 = false) {
    if (!fb_to_copy) {
      ESP_LOGW(TAG, "Attempt to copy from null frame buffer");
      return;
    }

    // 检查是否需要重新分配内存（当缓冲区为空或大小不足时）
    if (!fb_freez_.buf || fb_freez_.len < fb_to_copy->len) {
      // 释放旧的内存（如果存在）
      if (fb_freez_.buf) {
        free(fb_freez_.buf);
      }

      // 分配新内存
      fb_freez_.buf = (uint8_t *)malloc(fb_to_copy->len);
      if (!fb_freez_.buf) {
        ESP_LOGE(TAG, "Failed to allocate memory for freeze buffer, size: %d",
                 (int)fb_to_copy->len);
        fb_freez_.len = 0;
        return;
      }
    }

    // 复制帧缓冲区元数据
    fb_freez_.format = fb_to_copy->format;
    fb_freez_.len = fb_to_copy->len;
    fb_freez_.width = fb_to_copy->width;
    fb_freez_.height = fb_to_copy->height;
    fb_freez_.timestamp = fb_to_copy->timestamp;

    // 复制实际图像数据
    memcpy(fb_freez_.buf, fb_to_copy->buf, fb_to_copy->len);

    // 如果需要，交换RGB565字节序
    if (swap_rgb565 && fb_freez_.buf) {
      const size_t pixel_count = fb_freez_.len / 2;
      uint16_t *pixels = reinterpret_cast<uint16_t *>(fb_freez_.buf);

      for (size_t i = 0; i < pixel_count; ++i) {
        pixels[i] = __builtin_bswap16(pixels[i]);
      }
    }

  }

  void SetExplainUrl(const std::string &url, const std::string &token) {
    ESP_LOGI(TAG, "set explain url:%s", url.c_str());
    explain_url_ = url;
    explain_token_ = token;
  }

  /**
   * @brief 将摄像头捕获的图像发送到远程服务器进行AI分析和解释
   *
   * 该函数将当前摄像头缓冲区中的图像编码为JPEG格式，并通过HTTP POST请求
   * 以multipart/form-data的形式发送到指定的解释服务器。服务器将根据提供的
   * 问题对图像进行AI分析并返回结果。
   *
   * 实现特点：
   * - 使用独立线程编码JPEG，与主线程分离
   * - 采用分块传输编码(chunked transfer encoding)优化内存使用
   * - 通过队列机制实现编码线程和发送线程的数据同步
   * - 支持设备ID、客户端ID和认证令牌的HTTP头部配置
   *
   * @param question 要向AI提出的关于图像的问题，将作为表单字段发送
   * @return std::string 服务器返回的JSON格式响应字符串
   *         成功时包含AI分析结果，失败时包含错误信息
   *         格式示例：{"success": true, "result": "分析结果"}
   *                  {"success": false, "message": "错误信息"}
   *
   * @note 调用此函数前必须先调用SetExplainUrl()设置服务器URL
   * @note 函数会等待之前的编码线程完成后再开始新的处理
   * @warning 如果摄像头缓冲区为空或网络连接失败，将返回错误信息
   */
  std::string Explain(const std::string &question) {
    FlagGuard explain_flag(is_explaining);
    if (explain_url_.empty()) {
      ShowToast("图片解释URL或token未设置", 1500);
      return "{\"success\": false, \"message\": \"Image explain URL or token "
             "is not set\"}";
    }
    SemaphoreGuard guard(update_semaphore_, pdMS_TO_TICKS(1000));
    if (!guard.Locked()) {
      ShowToast("相机繁忙", 1500);
      return "{\"success\": false, \"message\": \"camera is busy\"}";
    }
    camera_fb_t *frame_for_encode = fb_freez_.buf ? &fb_freez_ : fb_;
    if (frame_for_encode == nullptr || frame_for_encode->buf == nullptr ||
        frame_for_encode->len == 0) {
      ShowToast("暂无可用图片", 1500);
      return "{\"success\": false, \"message\": \"no frame available\"}";
    }

    QueueGuard jpeg_queue_guard(xQueueCreate(80, sizeof(JpegChunk)), this);
    QueueHandle_t jpeg_queue = jpeg_queue_guard.Get();
    if (jpeg_queue == nullptr) {
      ESP_LOGE(TAG, "Failed to create JPEG queue");
      ShowToast("Failed to create JPEG queue", 1500);
      return "{\"success\": false, \"message\": \"Failed to create JPEG "
             "queue\"}";
    }

    if (encoder_thread_.joinable()) {
      encoder_thread_.join();
    }
    // We spawn a thread to encode the image to JPEG
    try {
      encoder_thread_ = std::thread([frame_for_encode, jpeg_queue]() {
        frame2jpg_cb(frame_for_encode, 50,
                     [](void *arg, size_t index, const void *data,
                        size_t len) -> unsigned int {
                       auto jpeg_queue = (QueueHandle_t)arg;
                       JpegChunk chunk = {.data = (uint8_t *)heap_caps_aligned_alloc(
                                              16, len, MALLOC_CAP_SPIRAM),
                                          .len = len};
                       memcpy(chunk.data, data, len);
                       xQueueSend(jpeg_queue, &chunk, portMAX_DELAY);
                       return len;
                     },
                     jpeg_queue);
      });
    } catch (const std::exception &e) {
      ESP_LOGE(TAG, "Error creating encoder thread: %s", e.what());
      return "{\"is_success\":false,\"error\":\"" + std::string(e.what()) +
             "\"}";
    }

    auto network = Board::GetInstance().GetNetwork();
    auto http = network->CreateHttp(3);
    http->SetTimeout(12000);
    // 构造multipart/form-data请求体
    std::string boundary = "----ESP32_CAMERA_BOUNDARY";

    // 配置HTTP客户端，使用分块传输编码
    http->SetHeader("Device-Id", SystemInfo::GetMacAddress().c_str());
    http->SetHeader("Client-Id", Board::GetInstance().GetUuid().c_str());
    if (!explain_token_.empty()) {
      http->SetHeader("Authorization", "Bearer " + explain_token_);
    }
    http->SetHeader("Content-Type",
                    "multipart/form-data; boundary=" + boundary);
    http->SetHeader("Transfer-Encoding", "chunked");
    ESP_LOGI(TAG, "upload start");
    int try_count = 0;

    while (!http->Open("POST", explain_url_)) {
      try_count++;
      vTaskDelay(pdMS_TO_TICKS(300));
      ESP_LOGE(TAG, "Failed to connect to explain URL, retry");
      if (try_count >= 5) {
        ESP_LOGE(TAG, "Failed to connect to explain URL");
        // Clear the queue
        encoder_thread_.join();
        ShowToast(Lang::Strings::NETWORK_ERROR, 1500);
        return "{\"success\": false, \"message\": \"Failed to connect to "
               "explain "
               "URL\"}";
      }
    }

    {
      // 第一块：question字段
      std::string question_field;
      question_field += "--" + boundary + "\r\n";
      question_field += "Content-Disposition: form-data; name=\"question\"\r\n";
      question_field += "\r\n";
      question_field += question + "\r\n";
      http->Write(question_field.c_str(), question_field.size());
    }
    {
      // 第二块：文件字段头部
      std::string file_header;
      file_header += "--" + boundary + "\r\n";
      file_header += "Content-Disposition: form-data; name=\"file\"; "
                     "filename=\"camera.jpg\"\r\n";
      file_header += "Content-Type: image/jpeg\r\n";
      file_header += "\r\n";
      http->Write(file_header.c_str(), file_header.size());
    }
    // 第三块：JPEG数据
    size_t total_sent = 0;
    const size_t BATCH_SIZE = 4;
    std::vector<uint8_t> batch_buffer;
    batch_buffer.reserve(512 * BATCH_SIZE);

    while (true) {
      JpegChunk chunk;
      if (xQueueReceive(jpeg_queue, &chunk, pdMS_TO_TICKS(1000)) != pdTRUE) {
        ESP_LOGE(TAG, "Failed to receive JPEG chunk");
        break;
      }
      if (chunk.data == nullptr) {
        if (!batch_buffer.empty()) {
          http->Write((const char *)batch_buffer.data(), batch_buffer.size());
        }
        break;
      }

      batch_buffer.insert(batch_buffer.end(), chunk.data, chunk.data + chunk.len);
      heap_caps_free(chunk.data);

      if (batch_buffer.size() >= 512 * BATCH_SIZE) {
        http->Write((const char *)batch_buffer.data(), batch_buffer.size());
        total_sent += batch_buffer.size();
        ESP_LOGI(TAG, "sent batch: %d bytes, total: %d", (int)batch_buffer.size(), (int)total_sent);
        batch_buffer.clear();
      }
    }

    if (!batch_buffer.empty()) {
      http->Write((const char *)batch_buffer.data(), batch_buffer.size());
      total_sent += batch_buffer.size();
      ESP_LOGI(TAG, "sent final: %d bytes, total: %d", (int)batch_buffer.size(), (int)total_sent);
    }
    // Wait for the encoder thread to finish
    encoder_thread_.join();

    {
      // 第四块：multipart尾部
      std::string multipart_footer;
      multipart_footer += "\r\n--" + boundary + "--\r\n";
      http->Write(multipart_footer.c_str(), multipart_footer.size());
    }
    // 结束块
    http->Write("", 0);

    ESP_LOGI(TAG, "waiting for server response...");
    if (http->GetStatusCode() != 200) {
      ESP_LOGE(TAG, "Failed to upload photo, status code: %d",
               http->GetStatusCode());
      ShowToast(Lang::Strings::UPLOAD_FAILED, 1500);
      return "{\"success\": false, \"message\": \"Failed to upload photo\"}";
    }

    std::string result = http->ReadAll();
    ESP_LOGI(TAG, "response received, %zu bytes", result.length());
    http->Close();

    if (fb_ != NULL) {
      // Get remain task stack size
      size_t remain_stack_size = uxTaskGetStackHighWaterMark(nullptr);
      ESP_LOGI(TAG,
               "Explain image size=%dx%d, compressed size=%d, remain stack "
               "size=%d, question=%s\n%s",
               fb_->width, fb_->height, total_sent, remain_stack_size,
               question.c_str(), result.c_str());
    }

    return result;
  }

  bool SaveToSdCard() {
    SemaphoreGuard guard(update_semaphore_, pdMS_TO_TICKS(5000));
    if (!guard.Locked()) {
      ESP_LOGW(TAG, "can not take update_semaphore_");
      return false;
    }
    if (fb_ == nullptr || fb_->buf == nullptr || fb_->len == 0) {
      ShowToast(Lang::Strings::NO_IMAGE_AVAILABLE, 1500);
      return false;
    }
    size_t total_bytes = 0;
    size_t free_bytes = 0;
    if (esp_vfs_fat_info("/sdcard", (uint64_t*)&total_bytes, (uint64_t*)&free_bytes) == ESP_OK) {
      const uint64_t estimate = static_cast<uint64_t>(fb_->len) + 64 * 1024;
      if (free_bytes < estimate) {
        ESP_LOGW(TAG, "not enough sdcard space, free:%llu, need:%llu",
                 (unsigned long long)free_bytes,
                 (unsigned long long)estimate);
        ShowToast(Lang::Strings::SD_CARD_NO_SPACE, 2000);
        return false;
      }
    }
    if (encoder_thread_.joinable()) {
      encoder_thread_.join();
    }
    // 检查目录是否存在，不存在则创建
    struct stat st = {0};
    if (stat("/sdcard/DCIM", &st) == -1) {
      mkdir("/sdcard/DCIM", 0777);
    }
    if (stat("/sdcard/DCIM/Camera", &st) == -1) {
      mkdir("/sdcard/DCIM/Camera", 0777);
    }
    time_t now = time(nullptr);
    struct tm timeinfo;
    localtime_r(&now, &timeinfo);
    char filename[64];
    strftime(filename, sizeof(filename), "/sdcard/DCIM/Camera/%Y%m%d%H%M%S.jpg",
             &timeinfo);
    FILE *file = fopen(filename, "wb");
    if (!file) {
      ShowToast(Lang::Strings::CREATE_IMAGE_FAILED, 1500);
      ESP_LOGE(TAG, "Failed to open file: %s", filename);
      return false;
    }

    vTaskDelay(pdMS_TO_TICKS(10));
    ShowToast(Lang::Strings::SAVING_IMAGE, 6000);
    bool is_success = true;
    try {
      encoder_thread_ = std::thread([this, file, &is_success]() {
        ESP_LOGI(TAG, "photo write start");
        is_success = frame2jpg_cb(
            fb_, 80,
            [](void *arg, size_t index, const void *data,
               size_t len) -> unsigned int {
              // 将JPEG数据写入SD卡
              FILE *file = (FILE *)arg;
              if (file && len != 0) {
                ESP_LOGI(TAG, "data write, index:%d, len:%d", (int)index,
                         (int)len);
                fwrite(data, 1, len, file);
              }
              return len;
            },
            file);
      });
    } catch (const std::exception &e) {
      is_success = false;
      ESP_LOGE(TAG, "encoder thread error: %s", e.what());
      return false;
    }
    encoder_thread_.join();
    fflush(file);
    ESP_LOGI(TAG, "photo write complete");
    fclose(file);
    if (is_success == false) {
      ESP_LOGI(TAG, "save error, remove file");
      remove(filename);
    }
    return is_success;
  }

  ~ZwCamera() {
    if (encoder_thread_.joinable()) {
      encoder_thread_.join();
    }
    if (fb_) {
      esp_camera_fb_return(fb_);
      fb_ = nullptr;
    }
    if (fb_freez_.buf) {
      free(fb_freez_.buf);
      fb_freez_.buf = nullptr;
      fb_freez_.len = 0;
    }
    if (preview_image_.data) {
      heap_caps_free((void *)preview_image_.data);
      preview_image_.data = nullptr;
    }
    if (preview_image_framesize_ != high_quality_framesize_) {
      if (high_quality_image_.data) {
        heap_caps_free((void *)high_quality_image_.data);
        high_quality_image_.data = nullptr;
      }
    }
    esp_camera_deinit();
  }
};

#endif
