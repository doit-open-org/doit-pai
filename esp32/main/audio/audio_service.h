#ifndef AUDIO_SERVICE_H
#define AUDIO_SERVICE_H

#include <memory>
#include <deque>
#include <condition_variable>
#include <chrono>
#include <mutex>
#include <vector>
#include <atomic>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/event_groups.h>
#include <esp_timer.h>
#include <model_path.h>

#include <opus_encoder.h>
#include <opus_decoder.h>
#include <simple_resampler.h>

#include "audio_codec.h"
#include "audio_processor.h"
#include "processors/audio_debugger.h"
#include "wake_word.h"
#include "protocol.h"


/*
 * There are two types of audio data flow:
 * 1. (MIC) -> [Processors] -> {Encode Queue} -> [Opus Encoder] -> {Send Queue} -> (Server)
 * 2. (Server) -> {Decode Queue} -> [Opus Decoder] -> {Playback Queue} -> (Speaker)
 *
 * We use one task for MIC / Speaker / Processors, and one task for Opus Encoder / Opus Decoder.
 * 
 * Decode Queue and Send Queue are the main queues, because Opus packets are quite smaller than PCM packets.
 * 
 */

#define OPUS_FRAME_DURATION_MS 60
#define MAX_ENCODE_TASKS_IN_QUEUE 2
#define MAX_PLAYBACK_TASKS_IN_QUEUE 2
#define MAX_DECODE_PACKETS_IN_QUEUE (2400 / OPUS_FRAME_DURATION_MS)
#define MAX_SEND_PACKETS_IN_QUEUE (2400 / OPUS_FRAME_DURATION_MS)
#define AUDIO_TESTING_MAX_DURATION_MS 10000
#define MAX_TIMESTAMPS_IN_QUEUE 3

#define AUDIO_POWER_TIMEOUT_MS 15000
#define AUDIO_POWER_CHECK_INTERVAL_MS 1000


#define AS_EVENT_AUDIO_TESTING_RUNNING      (1 << 0)
#define AS_EVENT_WAKE_WORD_RUNNING          (1 << 1)
#define AS_EVENT_AUDIO_PROCESSOR_RUNNING    (1 << 2)
#define AS_EVENT_PLAYBACK_NOT_EMPTY         (1 << 3)

struct AudioServiceCallbacks {
    std::function<void(void)> on_send_queue_available;
    std::function<void(const std::string&)> on_wake_word_detected;
    std::function<void(bool)> on_vad_change;
    std::function<void(void)> on_audio_testing_queue_full;
};


enum AudioTaskType {
    kAudioTaskTypeEncodeToSendQueue,
    kAudioTaskTypeEncodeToTestingQueue,
    kAudioTaskTypeDecodeToPlaybackQueue,
};

struct AudioTask {
    AudioTaskType type;
    std::vector<int16_t> pcm;
    std::vector<uint8_t> opus;
    uint32_t timestamp;
};

struct DebugStatistics {
    uint32_t input_count = 0;
    uint32_t decode_count = 0;
    uint32_t encode_count = 0;
    uint32_t playback_count = 0;
};

class AudioService {
public:
    AudioService();
    ~AudioService();

    void Initialize(AudioCodec* codec);
    void DeInitialize();
    bool IsInitialize() { return audio_processor_ != nullptr; };
    void Start();
    void Stop();
    void EncodeWakeWord();
    std::unique_ptr<AudioStreamPacket> PopWakeWordPacket();
    const std::string& GetLastWakeWord() const;
    bool IsVoiceDetected() const { return voice_detected_; }
    bool IsIdle();
    bool IsWakeWordRunning() const;
    bool IsAudioProcessorRunning() const;
    bool IsAfeWakeWord();
    bool CanDetectWakeWordWhileSpeaking() const;

    void EnableWakeWordDetection(bool enable);
    void EnableVoiceProcessing(bool enable);
    void ResetSendQueue();
    void EnableAudioTesting(bool enable);
    void EnableDeviceAec(bool enable);
    
    bool IsDualWakeWordEnabled() const;
    enum WakeWordSource { VB6824_DETECTED, ESP32_DETECTED };
    WakeWordSource GetLastWakeWordSource() const;

    bool WaitForPlayCompletion(int timeout_ms);

    void SetCallbacks(AudioServiceCallbacks& callbacks);

    bool PushPacketToDecodeQueue(std::unique_ptr<AudioStreamPacket> packet, bool wait = false);
    std::unique_ptr<AudioStreamPacket> PopPacketFromSendQueue();
    void PlaySound(const std::string_view& ogg);
    bool ReadAudioData(std::vector<int16_t>& data, int sample_rate, int samples);
#ifdef CONFIG_USE_AUDIO_CODEC_ENCODE_OPUS
    bool ReadAudioData(std::vector<uint8_t>& data, int sample_rate, int samples);
#endif
    void ResetDecoder();
    void SetModelsList(srmodel_list_t* models_list);
    srmodel_list_t* GetModelsList() { return models_list_; }

    std::unique_ptr<AudioStreamPacket> GetMutePacket();
    void PushMuteAudio(int mute_time);
    AudioCodec* GetCodec() { return codec_; }

private:
    AudioCodec* codec_ = nullptr;
    AudioServiceCallbacks callbacks_;
    std::unique_ptr<AudioProcessor> audio_processor_;
    std::unique_ptr<WakeWord> wake_word_;
    std::unique_ptr<AudioDebugger> audio_debugger_;
    std::unique_ptr<OpusEncoderWrapper> opus_encoder_;
    std::unique_ptr<OpusDecoderWrapper> opus_decoder_;
    std::mutex opus_decoder_mutex_;
    
    struct DecoderCache {
        int sample_rate;
        int frame_duration;
        std::unique_ptr<OpusDecoderWrapper> decoder;
    };
    std::vector<DecoderCache> decoder_cache_;
    static constexpr int MAX_CACHED_DECODERS = 3;
    
    SimpleResampler input_resampler_;
    SimpleResampler reference_resampler_;
    SimpleResampler output_resampler_;
    DebugStatistics debug_statistics_;
    srmodel_list_t* models_list_ = nullptr;

    EventGroupHandle_t event_group_;

    // Audio encode / decode
    mutable std::mutex task_mutex_;
    TaskHandle_t audio_input_task_handle_ = nullptr;
    TaskHandle_t audio_output_task_handle_ = nullptr;
    TaskHandle_t opus_codec_task_handle_ = nullptr;
    std::mutex audio_queue_mutex_;
    std::atomic<uint32_t> send_generation_{0};
    std::condition_variable audio_queue_cv_;
    std::deque<std::unique_ptr<AudioStreamPacket>> audio_decode_queue_;
    std::deque<std::unique_ptr<AudioStreamPacket>> audio_send_queue_;
    std::deque<std::unique_ptr<AudioStreamPacket>> audio_testing_queue_;
    std::deque<std::unique_ptr<AudioTask>> audio_encode_queue_;
    std::deque<std::unique_ptr<AudioTask>> audio_playback_queue_;
    // For server AEC
    std::deque<uint32_t> timestamp_queue_;

    // Reusable buffers to avoid per-frame heap churn in realtime paths.
    std::vector<int16_t> input_raw_buffer_;
    std::vector<int16_t> input_mic_buffer_;
    std::vector<int16_t> input_reference_buffer_;
    std::vector<int16_t> input_resampled_buffer_;
    std::vector<int16_t> input_resampled_mic_buffer_;
    std::vector<int16_t> input_resampled_reference_buffer_;
    std::vector<int16_t> output_resampled_buffer_;

    bool wake_word_initialized_ = false;
    bool audio_processor_initialized_ = false;
    bool voice_detected_ = false;
    bool service_stopped_ = true;
    bool audio_input_need_warmup_ = false;

    esp_timer_handle_t audio_power_timer_ = nullptr;
    std::chrono::steady_clock::time_point last_input_time_;
    std::chrono::steady_clock::time_point last_output_time_;

    const std::string_view *curr_play_sound_ = nullptr;

    void AudioInputTask();
    void AudioOutputTask();
    void OpusCodecTask();
    bool IsAudioInputTaskRunning() const;
    bool StartAudioInputTaskLocked();
    bool EnsureAudioInputTaskRunning();
    void PushTaskToEncodeQueue(AudioTaskType type, std::vector<int16_t>&& pcm);
    void SetDecodeSampleRate(int sample_rate, int frame_duration);
    void CheckAndUpdateAudioPowerState();
};

#endif
