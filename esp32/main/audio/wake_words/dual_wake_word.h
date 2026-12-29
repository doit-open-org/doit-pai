#ifndef DUAL_WAKE_WORD_H
#define DUAL_WAKE_WORD_H

#include <memory>
#include <string>
#include <vector>
#include <functional>
#include <atomic>
#include <mutex>
#include <deque>

#include "audio_codec.h"
#include "wake_word.h"
#include "esp_wake_word.h"
#include "custom_wake_word.h"

// Forward declarations
class OpusDecoderWrapper;

// OPUS 解码函数类型：用于解码 VB6824 的 OPUS 数据
using OpusDecodeCallback = std::function<bool(const std::vector<uint8_t>&, std::vector<int16_t>&)>;

/**
 * @brief 双唤醒词引擎，整合VB6824和ESP32 本地唤醒模型
 *
 * 工作模式：
 * 1. VB6824主唤醒词（"你好小智"）优先响应
 * 2. ESP32 本地模型作为备用检测（优先 Multinet，其次 WakeNet）
 * 3. 两个引擎并行工作，降低误触发率
 */
class DualWakeWord : public WakeWord {
public:
    enum WakeWordSource {
        VB6824_DETECTED = 0,     // VB6824内置唤醒词
        ESP32_DETECTED = 1       // ESP32 WakeNet
    };

    DualWakeWord();
    ~DualWakeWord();

    bool Initialize(AudioCodec* codec, srmodel_list_t* models_list) override;
    void Feed(const std::vector<int16_t>& data) override;
    void FeedOpus(const std::vector<uint8_t>& opus_data) override;
    void OnWakeWordDetected(std::function<void(const std::string& wake_word)> callback) override;

    /**
     * @brief 设置 OPUS 解码回调函数
     *
     * 在 VB6824 OPUS 模式下，需要从外部传入解码函数以避免重复创建 OpusDecoder
     * 通常由 AudioService 提供，共享其 OpusDecoder 实例
     *
     * @param callback OPUS 解码函数，接收 OPUS 数据，输出 PCM 数据
     */
    void SetOpusDecodeCallback(OpusDecodeCallback callback) {
        opus_decode_callback_ = std::move(callback);
    }
    void Start() override;
    void Stop() override;
    size_t GetFeedSize() override;
    void EncodeWakeWordData() override;
    bool GetWakeWordOpus(std::vector<uint8_t>& opus) override;
    bool CanDetectWhileSpeaking() const override { return true; }
    const std::string& GetLastDetectedWakeWord() const override {
        return last_detected_wake_word_;
    }

    /**
     * @brief 获取最后检测到唤醒词的来源
     */
    WakeWordSource GetLastDetectedSource() const { return last_detected_source_; }

    /**
     * @brief 设置是否启用ESP32 WakeNet
     * @param enable true=启用ESP32 WakeNet作为备用，false=仅使用VB6824
     *
     * 注意：在OPUS模式下，ESP32 WakeNet会自动禁用（需要PCM数据）
     */
    void EnableEspWakeNet(bool enable);

    /**
     * @brief 检查ESP32 WakeNet是否已启用
     */
    bool IsEspWakeNetEnabled() const { return esp_wake_net_enabled_; }

    /**
     * @brief 检查当前是否支持ESP32 WakeNet
     *
     * 在OPUS模式下：
     * - 如果启用了解码功能，返回true
     * - 如果未启用解码，返回false
     * 在PCM模式下总是返回true
     */
    bool IsEspWakeNetSupported() const { return esp_wake_net_supported_; }

    /**
     * @brief 设置OPUS解码模式
     * @param enable true=启用OPUS解码（OPUS模式），false=禁用
     *
     * 在OPUS模式下启用后，ESP32 WakeNet可以工作
     */
    void SetOpusDecoding(bool enable) { opus_decoding_enabled_ = enable; }

    /**
     * @brief 检查OPUS解码是否已启用
     */
    bool IsOpusDecodingEnabled() const { return opus_decoding_enabled_; }

private:
    // VB6824回调函数
    static void Vb6824WakeWordCallback(char* command, uint16_t len, void* arg);

    // ESP32 本地模型回调函数
    void OnLocalWakeWordDetected(const std::string& wake_word);

    // 处理VB6824检测到的唤醒词
    void HandleVb6824WakeWord(const std::string& command);

    std::unique_ptr<WakeWord> CreateLocalWakeWord(srmodel_list_t* models_list);

    AudioCodec* codec_;
    std::unique_ptr<WakeWord> local_wake_word_;
    std::unique_ptr<OpusDecoderWrapper> opus_decoder_;  // 独立的 OpusDecoder（使用 PSRAM）
    OpusDecodeCallback opus_decode_callback_;  // 可选的外部回调（如需要）

    std::atomic<bool> running_;
    std::atomic<bool> esp_wake_net_enabled_;
    std::atomic<bool> esp_wake_net_supported_;
    std::atomic<bool> opus_decoding_enabled_;
    std::atomic<bool> is_opus_mode_;
    std::atomic<bool> vb6824_wakeup_triggered_;

    WakeWordSource last_detected_source_;
    std::string last_detected_wake_word_;

    std::function<void(const std::string& wake_word)> wake_word_detected_callback_;

    // OPUS解码相关
    std::mutex opus_decode_mutex_;
    std::deque<std::vector<int16_t>> pcm_buffer_;
    std::vector<int16_t> pcm_accumulator_;  // PCM accumulation for WakeNet chunk alignment

    // 防止重复触发的互斥锁和时间戳
    std::mutex callback_mutex_;
    int64_t last_trigger_time_us_;
    static constexpr int64_t COOLDOWN_TIME_US = 500000; // 500ms冷却时间
};

#endif // DUAL_WAKE_WORD_H
