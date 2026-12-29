/**
 * @file mp3_duration_cache.h
 * @brief MP3 时长缓存和优化获取模块（轻量版）
 *
 * 该模块提供了以下优化功能：
 * 1. ID3v2 标签解析（最快）：从 ID3v2 标签中直接读取时长信息
 * 2. 完整解码获取时长（精准）：当 ID3v2 无信息时使用
 * 3. 内存缓存（轻量）：缓存已计算的时长信息
 *
 * 优化特点：
 * - 不使用长期运行的异步任务
 * - 最小化内存占用
 * - 简化的缓存策略
 */

#ifndef __MP3_DURATION_CACHE_H__
#define __MP3_DURATION_CACHE_H__

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 时长获取方法类型
 */
typedef enum {
    MP3_DURATION_METHOD_UNKNOWN = 0,    ///< 未知方法
    MP3_DURATION_METHOD_ID3_TAG = 1,    ///< ID3v2 标签解析
    MP3_DURATION_METHOD_FULL_PARSE = 2,   ///< 完整解析
    MP3_DURATION_METHOD_CACHE = 3,        ///< 缓存命中
} mp3_duration_method_t;

/**
 * @brief 时长信息结构体（轻量）
 */
typedef struct {
    const char* file_path;           ///< 文件路径（不持有所有权）
    double duration_ms;              ///< 时长（毫秒）
    mp3_duration_method_t method;    ///< 获取方法
    bool is_valid;                  ///< 是否有效
} mp3_duration_info_t;

/**
 * @brief 初始化 MP3 时长缓存模块
 *
 * 该函数会初始化内存缓存结构。
 * 不创建任何任务或队列，内存占用极小。
 *
 * @return
 *   - 0: 成功
 *   - -1: 初始化失败
 */
int mp3_duration_cache_init(void);

/**
 * @brief 反初始化 MP3 时长缓存模块
 *
 * 清空缓存，释放互斥锁。
 */
void mp3_duration_cache_deinit(void);

/**
 * @brief 获取 MP3 时长（同步，优化版）
 *
 * 该函数会按以下优先级获取时长：
 * 1. 检查内存缓存（立即返回）
 * 2. 尝试从 ID3v2 标签读取（快速）
 * 3. 完整解码（如果需要精准值）
 *
 * @param file_path MP3 文件路径
 * @param info 输出时长信息
 * @return
 *   - 0: 成功
 *   - -1: 失败
 */
int mp3_duration_get(const char* file_path, mp3_duration_info_t* info);

/**
 * @brief 清空缓存
 *
 * 清空所有缓存的时长信息。
 */
void mp3_duration_cache_clear(void);

/**
 * @brief 获取缓存统计信息
 *
 * @param cache_count 输出：缓存数量
 * @return
 *   - 0: 成功
 *   - -1: 失败
 */
int mp3_duration_get_stats(int* cache_count);

#ifdef __cplusplus
}
#endif

#endif // __MP3_DURATION_CACHE_H__
