// jpeg_frame_encode.h
#ifndef JPEG_FRAME_ENCODE_H
#define JPEG_FRAME_ENCODE_H

#include <stdint.h>
#include <stdbool.h>
#include "esp_camera.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief JPEG编码输出回调函数类型
 *
 * @param arg 用户自定义参数
 * @param index 当前数据位置索引
 * @param data 数据指针
 * @param len 数据长度
 * @return 返回实际处理的数据长度
 */
typedef size_t (*esp_jpeg_encode_out_cb_t)(void * arg, size_t index, const void * data, size_t len);

/**
 * @brief 将camera framebuffer流式编码为JPEG并通过回调函数输出 (现在实际上还是编码成整个文件的，因为esp_new_jpeg的接口输出的out_buf是整个文件的大小)
 *
 * @param fb 摄像头帧缓冲区指针
 * @param quality JPEG压缩质量 (1-100)
 * @param cb 输出回调函数
 * @param arg 回调函数用户参数
 * @return true 成功
 * @return false 失败
 */
bool esp_jpeg_encode_frame2jpg_cb_stream(camera_fb_t * fb, uint8_t quality, esp_jpeg_encode_out_cb_t cb, void * arg);

#ifdef __cplusplus
}
#endif

#endif /* JPEG_FRAME_ENCODE_H */