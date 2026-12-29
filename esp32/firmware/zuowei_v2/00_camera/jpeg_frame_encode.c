// jpeg_frame_encode.c
#include "jpeg_frame_encode.h"
#include "esp_jpeg_common.h"
#include "esp_jpeg_enc.h"
#include "esp_log.h"
#include <stdlib.h>
#include <string.h>

#define TAG "jpeg_frame_encode"

#define FB_PIXEL_FORMAT                                                        \
  JPEG_PIXEL_FORMAT_RGB565_BE // 传过来的fb好像是大端的rgb565，所以用BE
#define OUT_FILE_BUFFER_SIZE                                                   \
  (200 * 1024) // 输出缓冲区大小，必须足够大，能容纳编码出的整个jpeg文件
#define TASK_PRIORITY 5

// 内部上下文结构体，用于桥接回调函数
typedef struct {
  esp_jpeg_encode_out_cb_t cb; // 用户回调函数
  void *arg;                   // 用户参数
  size_t index;                // 当前数据索引
} esp_jpeg_encode_callback_context_t;

// 内部队列回调函数，用于适配ESP-JPEG库的输出格式
static size_t internal_callback(void *arg, size_t index, const void *data,
                                size_t len) {
  esp_jpeg_encode_callback_context_t *ctx =
      (esp_jpeg_encode_callback_context_t *)arg;
  ctx->index += ctx->cb(ctx->arg, ctx->index, data, len);
  return len;
}

bool esp_jpeg_encode_frame2jpg_cb_stream(camera_fb_t *fb, uint8_t quality,
                                         esp_jpeg_encode_out_cb_t cb,
                                         void *arg) {
  // 参数检查
  if (!fb || !cb) {
    return false;
  }

  // 配置JPEG编码器参数
  jpeg_enc_config_t jpeg_enc_cfg = DEFAULT_JPEG_ENC_CONFIG();
  jpeg_enc_cfg.width = fb->width;
  jpeg_enc_cfg.height = fb->height;
  jpeg_enc_cfg.quality = quality;
  jpeg_enc_cfg.task_enable = false;
  jpeg_enc_cfg.hfm_task_priority = TASK_PRIORITY;
  jpeg_enc_cfg.hfm_task_core = 1;

  // 根据摄像头帧格式设置编码器源格式
  switch (fb->format) {
  case PIXFORMAT_GRAYSCALE:
    jpeg_enc_cfg.src_type = JPEG_PIXEL_FORMAT_GRAY;
    break;
  case PIXFORMAT_RGB565:
    jpeg_enc_cfg.src_type = FB_PIXEL_FORMAT;
    break;
  case PIXFORMAT_RGB888:
    jpeg_enc_cfg.src_type = JPEG_PIXEL_FORMAT_RGB888;
    break;
  case PIXFORMAT_YUV422:
    jpeg_enc_cfg.src_type = JPEG_PIXEL_FORMAT_YCbYCr;
    break;
  default:
    return false; // 不支持的格式
  }

  // 设置其他编码参数
  jpeg_enc_cfg.subsampling = JPEG_SUBSAMPLE_420;
  jpeg_enc_cfg.rotate = JPEG_ROTATE_0D;

  // 声明变量
  jpeg_enc_handle_t jpeg_enc = NULL;
  uint8_t *inbuf = NULL;
  uint8_t *outbuf = NULL;
  int outbuf_size = OUT_FILE_BUFFER_SIZE;
  int out_len = 0;
  jpeg_error_t ret = JPEG_ERR_OK;

  // 创建回调上下文
  esp_jpeg_encode_callback_context_t ctx = {.cb = cb, .arg = arg, .index = 0};

  // 打开JPEG编码器
  ret = jpeg_enc_open(&jpeg_enc_cfg, &jpeg_enc);
  if (ret != JPEG_ERR_OK) {
    return false;
  }

  // 获取块大小
  int block_size = jpeg_enc_get_block_size(jpeg_enc);
  if (block_size <= 0) {
    jpeg_enc_close(jpeg_enc);
    return false;
  }
  //   ESP_LOGW(TAG, "block_size:%d", block_size);

  // 分配输入缓冲区（对齐到16字节边界）
  inbuf = (uint8_t *)jpeg_calloc_align(block_size, 16);
  if (inbuf == NULL) {
    jpeg_enc_close(jpeg_enc);
    return false;
  }

  // 分配输出缓冲区
  outbuf = (uint8_t *)calloc(1, outbuf_size);
  if (outbuf == NULL) {
    jpeg_free_align(inbuf);
    jpeg_enc_close(jpeg_enc);
    return false;
  }

  // 计算总图像数据大小和处理次数
  int image_size = fb->len;
  int num_times = (image_size + block_size - 1) / block_size; // 向上取整

  // 流式处理
  int in_offset = 0;
  for (int i = 0; i < num_times; i++) {
    // 计算当前块的实际大小
    int current_block_size = block_size;
    if (in_offset + block_size > image_size) {
      current_block_size = image_size - in_offset;
    }

    // 复制数据到输入缓冲区
    memcpy(inbuf, fb->buf + in_offset, current_block_size);
    in_offset += current_block_size;

    // 处理当前块
    ret = jpeg_enc_process_with_block(jpeg_enc, inbuf, current_block_size,
                                      outbuf, outbuf_size, &out_len);
    // ESP_LOGW(TAG, "current_block_size:%d, outbuf_size:%d, out_len:%d, ret:
    // %d",
    //          current_block_size, outbuf_size, out_len, ret);
    if (ret < JPEG_ERR_OK) {
      jpeg_free_align(inbuf);
      free(outbuf);
      jpeg_enc_close(jpeg_enc);
      return false;
    }
  }

  // 如果有输出数据，则调用回调函数
  if (out_len > 0) {
    internal_callback(&ctx, ctx.index, outbuf, out_len);
  }

  // 清理资源
  jpeg_free_align(inbuf);
  free(outbuf);
  jpeg_enc_close(jpeg_enc);

  return true;
}