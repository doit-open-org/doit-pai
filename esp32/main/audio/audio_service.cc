#include "audio_service.h"
#include "freertos/projdefs.h"
#include <esp_log.h>
#include <cstring>
#include <utility>

#if CONFIG_USE_AUDIO_PROCESSOR
#include "processors/afe_audio_processor.h"
#else
#include "processors/no_audio_processor.h"
#endif

#if CONFIG_IDF_TARGET_ESP32S3 || CONFIG_IDF_TARGET_ESP32P4
#include "wake_words/afe_wake_word.h"
#include "wake_words/custom_wake_word.h"
#include "wake_words/dual_wake_word.h"
#else
#include "wake_words/esp_wake_word.h"
#endif

#define TAG "AudioService"

#if defined(CONFIG_USE_AUDIO_CODEC_ENCODE_OPUS) && (CONFIG_USE_AUDIO_PROCESSOR)
#error "audio_processor或wake_word_detect需要额外的opus编码器, 但是解码器传过来的已经是opus编码的音频数据了, 所以不能同时使用"
#endif

#ifndef CONFIG_OPUS_CODEC_TASK_STACK_SIZE
#define CONFIG_OPUS_CODEC_TASK_STACK_SIZE       (4096*7)
#endif

#ifndef CONFIG_AUDIO_INPUT_TASK_STACK_SIZE
#define CONFIG_AUDIO_INPUT_TASK_STACK_SIZE      (2048*3)
#endif

#ifndef CONFIG_AUDIO_OUTPUT_TASK_STACK_SIZE
#define CONFIG_AUDIO_OUTPUT_TASK_STACK_SIZE     (4096)
#endif

namespace {
template <typename... Args>
void MergeCallback(std::function<void(Args...)>& target,
                   const std::function<void(Args...)>& incoming) {
    if (!incoming) {
        return;
    }
    if (!target) {
        target = incoming;
        return;
    }

    auto existing = target;
    target = [existing, incoming](Args... args) {
        existing(args...);
        incoming(args...);
    };
}
}  // namespace

AudioService::AudioService() {
    event_group_ = xEventGroupCreate();
    
    decoder_cache_.resize(MAX_CACHED_DECODERS);
}

AudioService::~AudioService() {
    if (event_group_ != nullptr) {
        vEventGroupDelete(event_group_);
    }
}

bool AudioService::IsAudioInputTaskRunning() const {
    std::lock_guard<std::mutex> lock(task_mutex_);
    return audio_input_task_handle_ != nullptr;
}

bool AudioService::IsWakeWordRunning() const {
    return IsAudioInputTaskRunning() &&
        (xEventGroupGetBits(event_group_) & AS_EVENT_WAKE_WORD_RUNNING);
}

bool AudioService::IsAudioProcessorRunning() const {
    return IsAudioInputTaskRunning() &&
        (xEventGroupGetBits(event_group_) & AS_EVENT_AUDIO_PROCESSOR_RUNNING);
}

bool AudioService::StartAudioInputTaskLocked() {
#if CONFIG_USE_AUDIO_PROCESSOR
    BaseType_t result = xTaskCreatePinnedToCore([](void* arg) {
        AudioService* audio_service = (AudioService*)arg;
        audio_service->AudioInputTask();
        vTaskDelete(NULL);
    }, "audio_input", CONFIG_AUDIO_INPUT_TASK_STACK_SIZE, this, 8,
        &audio_input_task_handle_, 1);
#else
    BaseType_t result = xTaskCreate([](void* arg) {
        AudioService* audio_service = (AudioService*)arg;
        audio_service->AudioInputTask();
        vTaskDelete(NULL);
    }, "audio_input", CONFIG_AUDIO_INPUT_TASK_STACK_SIZE + 2048, this, 8,
        &audio_input_task_handle_);
#endif

    if (result != pdPASS) {
        audio_input_task_handle_ = nullptr;
        ESP_LOGE(TAG, "Failed to create audio input task");
        return false;
    }
    return true;
}

bool AudioService::EnsureAudioInputTaskRunning() {
    std::lock_guard<std::mutex> lock(task_mutex_);
    if (audio_input_task_handle_ != nullptr) {
        return true;
    }

    ESP_LOGW(TAG, "Audio input task not running, restarting");
    return StartAudioInputTaskLocked();
}

void AudioService::Initialize(AudioCodec* codec) {
    codec_ = codec;
    codec_->Start();

    /* Setup the audio codec */
#ifdef CONFIG_USE_AUDIO_CODEC_DECODE_OPUS
#else
    opus_decoder_ = std::make_unique<OpusDecoderWrapper>(codec->output_sample_rate(), 1, OPUS_FRAME_DURATION_MS);
#endif

#ifdef CONFIG_USE_AUDIO_CODEC_ENCODE_OPUS
#else
    opus_encoder_ = std::make_unique<OpusEncoderWrapper>(16000, 1, OPUS_FRAME_DURATION_MS);
    opus_encoder_->SetComplexity(0);
#endif

    if (codec->input_sample_rate() != 16000) {
        input_resampler_.Configure(codec->input_sample_rate(), 16000);
        reference_resampler_.Configure(codec->input_sample_rate(), 16000);
    }

#if CONFIG_USE_AUDIO_PROCESSOR
    audio_processor_ = std::make_unique<AfeAudioProcessor>();
#else
    audio_processor_ = std::make_unique<NoAudioProcessor>();
#endif

    audio_processor_->OnOutput([this](std::vector<int16_t>&& data) {
        PushTaskToEncodeQueue(kAudioTaskTypeEncodeToSendQueue, std::move(data));
    });

    audio_processor_->OnVadStateChange([this](bool speaking) {
        voice_detected_ = speaking;
        if (callbacks_.on_vad_change) {
            callbacks_.on_vad_change(speaking);
        }
    });

    esp_timer_create_args_t audio_power_timer_args = {
        .callback = [](void* arg) {
            AudioService* audio_service = (AudioService*)arg;
            audio_service->CheckAndUpdateAudioPowerState();
        },
        .arg = this,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "audio_power_timer",
        .skip_unhandled_events = true,
    };
    esp_timer_create(&audio_power_timer_args, &audio_power_timer_);
}

void AudioService::DeInitialize() {
    Stop();

    audio_debugger_.reset();
    audio_processor_.reset();
    audio_processor_initialized_ = false;
    wake_word_.reset();
    wake_word_initialized_ = false;

#ifdef CONFIG_USE_AUDIO_CODEC_DECODE_OPUS
#else
    opus_decoder_.reset();
#endif

#ifdef CONFIG_USE_AUDIO_CODEC_ENCODE_OPUS
#else
    opus_encoder_.reset();
#endif

    esp_timer_delete(audio_power_timer_);
    audio_power_timer_ = NULL;
}

void AudioService::Start() {
    service_stopped_ = false;
    xEventGroupClearBits(event_group_, AS_EVENT_AUDIO_TESTING_RUNNING | AS_EVENT_WAKE_WORD_RUNNING | AS_EVENT_AUDIO_PROCESSOR_RUNNING);

    esp_timer_start_periodic(audio_power_timer_, 1000000);

    EnsureAudioInputTaskRunning();

    /* Start the audio output task */
    xTaskCreate([](void* arg) {
        AudioService* audio_service = (AudioService*)arg;
        audio_service->AudioOutputTask();
        vTaskDelete(NULL);
    }, "audio_output", CONFIG_AUDIO_OUTPUT_TASK_STACK_SIZE, this, 3, &audio_output_task_handle_);

    /* Start the opus codec task */
    xTaskCreate([](void* arg) {
        AudioService* audio_service = (AudioService*)arg;
        audio_service->OpusCodecTask();
        vTaskDelete(NULL);
    }, "opus_codec", CONFIG_OPUS_CODEC_TASK_STACK_SIZE, this, 2, &opus_codec_task_handle_);
}

void AudioService::Stop() {
    esp_timer_stop(audio_power_timer_);
    service_stopped_ = true;
    xEventGroupSetBits(event_group_, AS_EVENT_AUDIO_TESTING_RUNNING |
        AS_EVENT_WAKE_WORD_RUNNING |
        AS_EVENT_AUDIO_PROCESSOR_RUNNING);

    std::lock_guard<std::mutex> lock(audio_queue_mutex_);
    audio_encode_queue_.clear();
    audio_decode_queue_.clear();
    audio_playback_queue_.clear();
    audio_testing_queue_.clear();
    audio_queue_cv_.notify_all();
    
    curr_play_sound_ = nullptr;
}

bool AudioService::ReadAudioData(std::vector<int16_t>& data, int sample_rate, int samples) {
    if (!codec_->input_enabled()) {
        esp_timer_stop(audio_power_timer_);
        esp_timer_start_periodic(audio_power_timer_, AUDIO_POWER_CHECK_INTERVAL_MS * 1000);
        codec_->EnableInput(true);
    }

    if (codec_->input_sample_rate() != sample_rate) {
        const int input_channels = codec_->input_channels();
        const size_t raw_samples = static_cast<size_t>(samples) * codec_->input_sample_rate() / sample_rate * input_channels;
        input_raw_buffer_.resize(raw_samples);
        if (!codec_->InputData(input_raw_buffer_)) {
            return false;
        }

        if (input_channels == 2) {
            const size_t channel_samples = input_raw_buffer_.size() / 2;
            input_mic_buffer_.resize(channel_samples);
            input_reference_buffer_.resize(channel_samples);
            for (size_t i = 0, j = 0; i < channel_samples; ++i, j += 2) {
                input_mic_buffer_[i] = input_raw_buffer_[j];
                input_reference_buffer_[i] = input_raw_buffer_[j + 1];
            }

            input_resampled_mic_buffer_.resize(input_resampler_.GetOutputSamples(channel_samples));
            input_resampled_reference_buffer_.resize(reference_resampler_.GetOutputSamples(channel_samples));
            int mic_out = input_resampler_.Process(input_mic_buffer_.data(), input_mic_buffer_.size(), input_resampled_mic_buffer_.data());
            int ref_out = reference_resampler_.Process(input_reference_buffer_.data(), input_reference_buffer_.size(), input_resampled_reference_buffer_.data());
            if (mic_out < 0) {
                mic_out = 0;
            }
            if (ref_out < 0) {
                ref_out = 0;
            }
            const size_t output_frames = std::min(static_cast<size_t>(mic_out), static_cast<size_t>(ref_out));
            data.resize(output_frames * 2);
            for (size_t i = 0, j = 0; i < output_frames; ++i, j += 2) {
                data[j] = input_resampled_mic_buffer_[i];
                data[j + 1] = input_resampled_reference_buffer_[i];
            }
        } else {
            input_resampled_buffer_.resize(input_resampler_.GetOutputSamples(input_raw_buffer_.size()));
            int produced = input_resampler_.Process(input_raw_buffer_.data(), input_raw_buffer_.size(), input_resampled_buffer_.data());
            if (produced < 0) {
                produced = 0;
            }
            data.resize(static_cast<size_t>(produced));
            if (produced > 0) {
                memcpy(data.data(), input_resampled_buffer_.data(), static_cast<size_t>(produced) * sizeof(int16_t));
            }
        }
    } else {
        data.resize(samples * codec_->input_channels());
        if (!codec_->InputData(data)) {
            return false;
        }
    }

    /* Update the last input time */
    last_input_time_ = std::chrono::steady_clock::now();
    debug_statistics_.input_count++;

#if CONFIG_USE_AUDIO_DEBUGGER
    // 音频调试：发送原始音频数据
    if (audio_debugger_ == nullptr) {
        audio_debugger_ = std::make_unique<AudioDebugger>();
    }
    audio_debugger_->Feed(data);
#endif

    return true;
}

#ifdef CONFIG_USE_AUDIO_CODEC_ENCODE_OPUS
bool AudioService::ReadAudioData(std::vector<uint8_t>& data, int sample_rate, int samples) {
    auto codec = Board::GetInstance().GetAudioCodec();
    if (!codec->input_enabled()) {
        esp_timer_stop(audio_power_timer_);
        esp_timer_start_periodic(audio_power_timer_, AUDIO_POWER_CHECK_INTERVAL_MS * 1000);
        codec_->EnableInput(true);
    }

    data.resize(samples);
    if (!codec->InputData(data)) {
        return false;
    }

    /* Update the last input time */
    last_input_time_ = std::chrono::steady_clock::now();
    debug_statistics_.input_count++;

    return true;
}
#endif

void AudioService::AudioInputTask() {
    TickType_t last_read_fail_log_tick = xTaskGetTickCount();
    uint32_t read_fail_count = 0;
    TickType_t last_input_state_log_tick = xTaskGetTickCount();
    uint32_t input_state_warn_count = 0;

    while (true) {
        EventBits_t bits = xEventGroupWaitBits(event_group_, AS_EVENT_AUDIO_TESTING_RUNNING |
            AS_EVENT_WAKE_WORD_RUNNING | AS_EVENT_AUDIO_PROCESSOR_RUNNING,
            pdFALSE, pdFALSE, portMAX_DELAY);

        if (service_stopped_) {
            break;
        }
        if (audio_input_need_warmup_) {
            audio_input_need_warmup_ = false;
            vTaskDelay(pdMS_TO_TICKS(120));
            continue;
        }
#if (defined(CONFIG_USE_AUDIO_CODEC_ENCODE_OPUS) || defined(CONFIG_USE_AUDIO_CODEC_DECODE_OPUS))
#else
        /* Used for audio testing in NetworkConfiguring mode by clicking the BOOT button */
        if (bits & AS_EVENT_AUDIO_TESTING_RUNNING) {
            if (audio_testing_queue_.size() >= AUDIO_TESTING_MAX_DURATION_MS / OPUS_FRAME_DURATION_MS) {
                ESP_LOGW(TAG, "Audio testing queue is full, stopping audio testing");
                EnableAudioTesting(false);
                continue;
            }
            std::vector<int16_t> data;
            int samples = OPUS_FRAME_DURATION_MS * 16000 / 1000;
            if (ReadAudioData(data, 16000, samples)) {
                // If input channels is 2, we need to fetch the left channel data
                if (codec_->input_channels() == 2) {
                    auto mono_data = std::vector<int16_t>(data.size() / 2);
                    for (size_t i = 0, j = 0; i < mono_data.size(); ++i, j += 2) {
                        mono_data[i] = data[j];
                    }
                    data = std::move(mono_data);
                }
                PushTaskToEncodeQueue(kAudioTaskTypeEncodeToTestingQueue, std::move(data));
                continue;
            }
        }
#endif

        /* Feed the wake word */
        if (bits & AS_EVENT_WAKE_WORD_RUNNING) {
#ifdef CONFIG_USE_AUDIO_CODEC_ENCODE_OPUS
            int samples = wake_word_->GetFeedSize();
            if (samples <= 0) {
                input_state_warn_count++;
                TickType_t now_tick = xTaskGetTickCount();
                if ((now_tick - last_input_state_log_tick) >= pdMS_TO_TICKS(1000)) {
                    ESP_LOGW(TAG, "Wake word is running but feed size is 0 x%u", (unsigned)input_state_warn_count);
                    input_state_warn_count = 0;
                    last_input_state_log_tick = now_tick;
                }
                vTaskDelay(pdMS_TO_TICKS(20));
                continue;
            }
            std::vector<uint8_t> opus_data;
            if (ReadAudioData(opus_data, 16000, samples)) {
                read_fail_count = 0;
                ESP_LOGD(TAG, "Feeding OPUS data to wake word, samples:%d", samples);
                wake_word_->FeedOpus(opus_data);
                continue;
            }

            read_fail_count++;
            TickType_t now_tick = xTaskGetTickCount();
            if ((now_tick - last_read_fail_log_tick) >= pdMS_TO_TICKS(1000)) {
                ESP_LOGW(TAG, "Read wake word audio failed x%u, samples:%d", (unsigned)read_fail_count, samples);
                read_fail_count = 0;
                last_read_fail_log_tick = now_tick;
            }
            continue;
#else
            std::vector<int16_t> data;
            int samples = wake_word_->GetFeedSize();
            if (samples <= 0) {
                input_state_warn_count++;
                TickType_t now_tick = xTaskGetTickCount();
                if ((now_tick - last_input_state_log_tick) >= pdMS_TO_TICKS(1000)) {
                    ESP_LOGW(TAG, "Wake word is running but feed size is 0 x%u", (unsigned)input_state_warn_count);
                    input_state_warn_count = 0;
                    last_input_state_log_tick = now_tick;
                }
                vTaskDelay(pdMS_TO_TICKS(20));
                continue;
            }
            if (ReadAudioData(data, 16000, samples)) {
                read_fail_count = 0;
                wake_word_->Feed(data);
                continue;
            }

            read_fail_count++;
            TickType_t now_tick = xTaskGetTickCount();
            if ((now_tick - last_read_fail_log_tick) >= pdMS_TO_TICKS(1000)) {
                ESP_LOGW(TAG, "Read wake word audio failed x%u, samples:%d", (unsigned)read_fail_count, samples);
                read_fail_count = 0;
                last_read_fail_log_tick = now_tick;
            }
            continue;
#endif
        }

        /* Feed the audio processor */
        if (bits & AS_EVENT_AUDIO_PROCESSOR_RUNNING) {
#ifdef CONFIG_USE_AUDIO_CODEC_ENCODE_OPUS
            const auto send_generation = send_generation_.load();
            std::vector<uint8_t> data;
            int samples = OPUS_FRAME_DURATION_MS * 16000 / 1000;
            if (samples > 0) {
                if (ReadAudioData(data, 16000, samples)) {
                    if(curr_play_sound_ != nullptr){
                        continue;
                    }
                    read_fail_count = 0;
                    {
                        auto packet = std::make_unique<AudioStreamPacket>();
                        packet->payload = std::move(data);
                        packet->frame_duration = OPUS_FRAME_DURATION_MS;
                        packet->sample_rate = 16000;
                        {
                            std::lock_guard<std::mutex> lock(audio_queue_mutex_);
                            if (send_generation != send_generation_.load() ||
                                !IsAudioProcessorRunning() ||
                                audio_send_queue_.size() >= MAX_SEND_PACKETS_IN_QUEUE) continue;
                            audio_send_queue_.push_back(std::move(packet));
                        }
                        if (callbacks_.on_send_queue_available) {
                            callbacks_.on_send_queue_available();
                        }
                    }
                    continue;
                }else{
                    read_fail_count++;
                    TickType_t now_tick = xTaskGetTickCount();
                    if ((now_tick - last_read_fail_log_tick) >= pdMS_TO_TICKS(1000)) {
                        ESP_LOGW(TAG, "Read audio data failed x%u, samples:%d", (unsigned)read_fail_count, samples);
                        read_fail_count = 0;
                        last_read_fail_log_tick = now_tick;
                    }
                    continue;
                }
            }
#else
            std::vector<int16_t> data;
            int samples = audio_processor_->GetFeedSize();
            if (samples > 0) {
                if (ReadAudioData(data, 16000, samples)) {
                    if(curr_play_sound_ != nullptr){
                        continue;
                    }
                    audio_processor_->Feed(std::move(data));
                    continue;
                }
            }
#endif
        }

        input_state_warn_count++;
        TickType_t now_tick = xTaskGetTickCount();
        if ((now_tick - last_input_state_log_tick) >= pdMS_TO_TICKS(1000)) {
            ESP_LOGW(TAG, "Unexpected audio input state x%u, bits:%lx", (unsigned)input_state_warn_count, bits);
            input_state_warn_count = 0;
            last_input_state_log_tick = now_tick;
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }

    bool should_restart = false;
    {
        std::lock_guard<std::mutex> lock(task_mutex_);
        if (audio_input_task_handle_ == xTaskGetCurrentTaskHandle()) {
            audio_input_task_handle_ = nullptr;
        }
        should_restart = !service_stopped_;
    }

    if (should_restart) {
        ESP_LOGW(TAG, "Audio input task exited unexpectedly, restarting");
        EnsureAudioInputTaskRunning();
    }

    ESP_LOGW(TAG, "Audio input task stopped");
}

void AudioService::AudioOutputTask() {
    while (true) {
        std::unique_lock<std::mutex> lock(audio_queue_mutex_);
        audio_queue_cv_.wait(lock, [this]() { return !audio_playback_queue_.empty() || service_stopped_; });
        if (service_stopped_) {
            break;
        }

        auto task = std::move(audio_playback_queue_.front());
        audio_playback_queue_.pop_front();
        audio_queue_cv_.notify_all();
        lock.unlock();

        if (task->timestamp == 0xFFFFFFFE) {
            curr_play_sound_ = nullptr;
            continue;
        }

        if (!codec_->output_enabled()) {
            esp_timer_stop(audio_power_timer_);
            esp_timer_start_periodic(audio_power_timer_, AUDIO_POWER_CHECK_INTERVAL_MS * 1000);
            codec_->EnableOutput(true);
        }
#ifdef CONFIG_USE_AUDIO_CODEC_DECODE_OPUS
        codec_->OutputData(task->opus);
#else
        codec_->OutputData(task->pcm);
#endif
        /* Update the last output time */
        last_output_time_ = std::chrono::steady_clock::now();
        debug_statistics_.playback_count++;

#if CONFIG_USE_SERVER_AEC
        /* Record the timestamp for server AEC */
        if (task->timestamp > 0) {
            lock.lock();
            timestamp_queue_.push_back(task->timestamp);
        }
#endif

        if(curr_play_sound_ != nullptr && audio_playback_queue_.empty() && audio_decode_queue_.empty()){
            curr_play_sound_ = nullptr;
        }
    }

    ESP_LOGW(TAG, "Audio output task stopped");
}

void AudioService::OpusCodecTask() {
    while (true) {
        std::unique_lock<std::mutex> lock(audio_queue_mutex_);
        audio_queue_cv_.wait_for(lock, std::chrono::milliseconds(100), [this]() {
            return service_stopped_ ||
                (!audio_decode_queue_.empty() && audio_playback_queue_.size() < MAX_PLAYBACK_TASKS_IN_QUEUE) ||
                (!audio_encode_queue_.empty() && audio_send_queue_.size() < MAX_SEND_PACKETS_IN_QUEUE);
        });
        if (service_stopped_) {
            break;
        }

        /* Decode first, but keep playback queue bounded to avoid memory growth. */
        if (!audio_decode_queue_.empty() && audio_playback_queue_.size() < MAX_PLAYBACK_TASKS_IN_QUEUE) {
            auto packet = std::move(audio_decode_queue_.front());
            audio_decode_queue_.pop_front();
            audio_queue_cv_.notify_all();
            lock.unlock();

            if(packet->timestamp == 0xFFFFFFFE){
                auto task = std::make_unique<AudioTask>();
                task->timestamp = 0xFFFFFFFE;
                {
                    lock.lock();
                    audio_playback_queue_.push_back(std::move(task));
                    audio_queue_cv_.notify_all();
                }
                continue;
            }

            int free_sram = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
            if (free_sram < 10000) {
				ESP_LOGE(TAG, "Opus codec task is out of memory, free_sram: %d", free_sram);
                continue;
            }

            auto task = std::make_unique<AudioTask>();
            task->type = kAudioTaskTypeDecodeToPlaybackQueue;
            task->timestamp = packet->timestamp;

            SetDecodeSampleRate(packet->sample_rate, packet->frame_duration);

            bool decode_success = false;
            {
                std::lock_guard<std::mutex> decoder_lock(opus_decoder_mutex_);
                if (!opus_decoder_) {
                    ESP_LOGE(TAG, "OpusDecoder not available");
                    decode_success = false;
                } else {
                    decode_success = opus_decoder_->Decode(std::move(packet->payload), task->pcm);
                }
            }

            if (!decode_success) {
                ESP_LOGE(TAG, "Failed to decode audio");
                lock.lock();
                continue;
            }

            // 重采样时也需要读取 sample_rate
            int decoder_sample_rate = 0;
            {
                std::lock_guard<std::mutex> decoder_lock(opus_decoder_mutex_);
                if (opus_decoder_) {
                    decoder_sample_rate = opus_decoder_->sample_rate();
                }
            }

            if (decoder_sample_rate != codec_->output_sample_rate()) {
                int target_size = output_resampler_.GetOutputSamples(task->pcm.size());
                if (target_size < 0) {
                    target_size = 0;
                }
                output_resampled_buffer_.resize(static_cast<size_t>(target_size));
                int produced = output_resampler_.Process(task->pcm.data(), task->pcm.size(), output_resampled_buffer_.data());
                if (produced < 0) {
                    produced = 0;
                }
                task->pcm.resize(static_cast<size_t>(produced));
                if (produced > 0) {
                    memcpy(task->pcm.data(), output_resampled_buffer_.data(), static_cast<size_t>(produced) * sizeof(int16_t));
                }
            }

            lock.lock();
            audio_playback_queue_.push_back(std::move(task));
            audio_queue_cv_.notify_all();
            debug_statistics_.decode_count++;
        }
        
        /* Encode the audio to send queue */
        if (!audio_encode_queue_.empty() && audio_send_queue_.size() < MAX_SEND_PACKETS_IN_QUEUE) {
            const auto send_generation = send_generation_.load();
            auto task = std::move(audio_encode_queue_.front());
            audio_encode_queue_.pop_front();
            audio_queue_cv_.notify_all();
            lock.unlock();

            auto packet = std::make_unique<AudioStreamPacket>();
            packet->frame_duration = OPUS_FRAME_DURATION_MS;
            packet->sample_rate = 16000;
            packet->timestamp = task->timestamp;
            if (!opus_encoder_->Encode(std::move(task->pcm), packet->payload)) {
                ESP_LOGE(TAG, "Failed to encode audio");
                continue;
            }

            if (task->type == kAudioTaskTypeEncodeToSendQueue) {
                {
                    std::lock_guard<std::mutex> lock(audio_queue_mutex_);
                    if (send_generation != send_generation_.load()) continue;
                    audio_send_queue_.push_back(std::move(packet));
                }
                if (callbacks_.on_send_queue_available) {
                    callbacks_.on_send_queue_available();
                }
            } else if (task->type == kAudioTaskTypeEncodeToTestingQueue) {
                std::lock_guard<std::mutex> lock(audio_queue_mutex_);
                audio_testing_queue_.push_back(std::move(packet));
            }
            debug_statistics_.encode_count++;
            lock.lock();
        }
    }

    ESP_LOGW(TAG, "Opus codec task stopped");
}

void AudioService::SetDecodeSampleRate(int sample_rate, int frame_duration) {
#ifdef CONFIG_USE_AUDIO_CODEC_DECODE_OPUS
    auto codec = Board::GetInstance().GetAudioCodec();
    codec->ConfigDecode(sample_rate, 1, frame_duration);
#else
    std::lock_guard<std::mutex> lock(opus_decoder_mutex_);

    // 1. 检查当前 decoder 是否已经匹配
    if (opus_decoder_ && 
        opus_decoder_->sample_rate() == sample_rate && 
        opus_decoder_->duration_ms() == frame_duration) {
        return;  // 已经匹配，无需切换
    }

    // 2. 检查缓存中是否有匹配的 decoder
    for (auto& cached : decoder_cache_) {
        if (cached.decoder && 
            cached.sample_rate == sample_rate && 
            cached.frame_duration == frame_duration) {
            ESP_LOGI(TAG, "Reusing cached OpusDecoder: %dHz/%dms", sample_rate, frame_duration);
            opus_decoder_ = std::move(cached.decoder);
            return;
        }
    }

    // 3. 缓存未命中，创建新 decoder
    int free_sram_before = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    ESP_LOGI(TAG, "Creating new OpusDecoder: %dHz/%dms (free SRAM: %d)", sample_rate, frame_duration, free_sram_before);

    auto old_decoder = std::move(opus_decoder_);

    try {
        opus_decoder_ = std::make_unique<OpusDecoderWrapper>(sample_rate, 1, frame_duration);

        if (!opus_decoder_) {
            ESP_LOGE(TAG, "Failed to allocate OpusDecoder, restoring old decoder");
            opus_decoder_ = std::move(old_decoder);
            return;
        }

        // 4. 将旧 decoder 放入缓存（如果空间允许）
        if (old_decoder && decoder_cache_.size() < MAX_CACHED_DECODERS) {
            bool found = false;
            for (auto& cached : decoder_cache_) {
                if (!cached.decoder) {
                    cached.sample_rate = old_decoder->sample_rate();
                    cached.frame_duration = old_decoder->duration_ms();
                    cached.decoder = std::move(old_decoder);
                    found = true;
                    ESP_LOGI(TAG, "Cached old decoder: %dHz/%dms", cached.sample_rate, cached.frame_duration);
                    break;
                }
            }
            if (!found) {
                old_decoder.reset();  // 缓存满了，销毁
            }
        } else {
            old_decoder.reset();
        }

        int free_sram_after = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
        ESP_LOGI(TAG, "OpusDecoder created successfully (SRAM: %d -> %d)", free_sram_before, free_sram_after);

    } catch (const std::bad_alloc& e) {
        ESP_LOGE(TAG, "bad_alloc when creating OpusDecoder: %s, restoring old decoder", e.what());
        opus_decoder_ = std::move(old_decoder);
        return;
    }

    auto codec = Board::GetInstance().GetAudioCodec();
    if (opus_decoder_->sample_rate() != codec->output_sample_rate()) {
        ESP_LOGI(TAG, "Resampling audio from %d to %d", opus_decoder_->sample_rate(), codec->output_sample_rate());
        output_resampler_.Configure(opus_decoder_->sample_rate(), codec->output_sample_rate());
    }
#endif
}

void AudioService::PushTaskToEncodeQueue(AudioTaskType type, std::vector<int16_t>&& pcm) {
    const auto send_generation = send_generation_.load();
    auto task = std::make_unique<AudioTask>();
    task->type = type;
    task->pcm = std::move(pcm);
    
    /* Push the task to the encode queue */
    std::unique_lock<std::mutex> lock(audio_queue_mutex_);

    /* If the task is to send queue, we need to set the timestamp */
    if (type == kAudioTaskTypeEncodeToSendQueue && !timestamp_queue_.empty()) {
        if (timestamp_queue_.size() <= MAX_TIMESTAMPS_IN_QUEUE) {
            task->timestamp = timestamp_queue_.front();
        } else {
            ESP_LOGW(TAG, "Timestamp queue (%u) is full, dropping timestamp", timestamp_queue_.size());
        }
        timestamp_queue_.pop_front();
    }

    audio_queue_cv_.wait(lock, [this]() { return service_stopped_ || audio_encode_queue_.size() < MAX_ENCODE_TASKS_IN_QUEUE; });
    if (service_stopped_ || send_generation != send_generation_.load()) {
        return;
    }
    audio_encode_queue_.push_back(std::move(task));
    audio_queue_cv_.notify_all();
}

bool AudioService::PushPacketToDecodeQueue(std::unique_ptr<AudioStreamPacket> packet, bool wait) {
    std::unique_lock<std::mutex> lock(audio_queue_mutex_);
    if (audio_decode_queue_.size() >= MAX_DECODE_PACKETS_IN_QUEUE) {
        if (wait) {
            audio_queue_cv_.wait(lock, [this]() { return audio_decode_queue_.size() < MAX_DECODE_PACKETS_IN_QUEUE; });
        } else {
            return false;
        }
    }
    audio_decode_queue_.push_back(std::move(packet));
    audio_queue_cv_.notify_all();
    return true;
}

std::unique_ptr<AudioStreamPacket> AudioService::PopPacketFromSendQueue() {
    std::lock_guard<std::mutex> lock(audio_queue_mutex_);
    if (audio_send_queue_.empty()) {
        return nullptr;
    }
    auto packet = std::move(audio_send_queue_.front());
    audio_send_queue_.pop_front();
    audio_queue_cv_.notify_all();
    return packet;
}

void AudioService::EncodeWakeWord() {
    if (wake_word_) {
        wake_word_->EncodeWakeWordData();
    }
}

const std::string& AudioService::GetLastWakeWord() const {
    return wake_word_->GetLastDetectedWakeWord();
}

std::unique_ptr<AudioStreamPacket> AudioService::PopWakeWordPacket() {
    auto packet = std::make_unique<AudioStreamPacket>();
    if (wake_word_->GetWakeWordOpus(packet->payload)) {
        return packet;
    }
    return nullptr;
}

void AudioService::EnableWakeWordDetection(bool enable) {
    if (!wake_word_) {
        return;
    }

    ESP_LOGD(TAG, "%s wake word detection", enable ? "Enabling" : "Disabling");
    if (enable) {
        if (!EnsureAudioInputTaskRunning()) {
            ESP_LOGE(TAG, "Cannot enable wake word detection without audio input task");
            return;
        }
        if (!wake_word_initialized_) {
            if (!wake_word_->Initialize(codec_, models_list_)) {
                ESP_LOGE(TAG, "Failed to initialize wake word");
                return;
            }
            wake_word_initialized_ = true;
        }
        wake_word_->Start();
        xEventGroupSetBits(event_group_, AS_EVENT_WAKE_WORD_RUNNING);
    } else {
        wake_word_->Stop();
        xEventGroupClearBits(event_group_, AS_EVENT_WAKE_WORD_RUNNING);
    }
}

void AudioService::ResetSendQueue() {
    std::lock_guard<std::mutex> lock(audio_queue_mutex_);
    ++send_generation_;
    audio_encode_queue_.clear();
    audio_send_queue_.clear();
    audio_queue_cv_.notify_all();
}

void AudioService::EnableVoiceProcessing(bool enable) {
    ESP_LOGD(TAG, "%s voice processing", enable ? "Enabling" : "Disabling");
    if (enable) {
        ResetSendQueue();
        if (!EnsureAudioInputTaskRunning()) {
            ESP_LOGE(TAG, "Cannot enable voice processing without audio input task");
            return;
        }
        if (!audio_processor_initialized_) {
            audio_processor_->Initialize(codec_, OPUS_FRAME_DURATION_MS, models_list_);
            audio_processor_initialized_ = true;
        }

        if(curr_play_sound_ == nullptr){
            /* We should make sure no audio is playing */
            ResetDecoder();
        }
        audio_input_need_warmup_ = true;
        audio_processor_->Start();
        xEventGroupSetBits(event_group_, AS_EVENT_AUDIO_PROCESSOR_RUNNING);
    } else {
        audio_processor_->Stop();
        xEventGroupClearBits(event_group_, AS_EVENT_AUDIO_PROCESSOR_RUNNING);
        ResetSendQueue();
    }
}

void AudioService::EnableAudioTesting(bool enable) {
#if (defined(CONFIG_USE_AUDIO_CODEC_ENCODE_OPUS) || defined(CONFIG_USE_AUDIO_CODEC_DECODE_OPUS))
    ESP_LOGW(TAG, "Codec not support audio testing");
#else
    ESP_LOGI(TAG, "%s audio testing", enable ? "Enabling" : "Disabling");
    if (enable) {
        xEventGroupSetBits(event_group_, AS_EVENT_AUDIO_TESTING_RUNNING);
    } else {
        xEventGroupClearBits(event_group_, AS_EVENT_AUDIO_TESTING_RUNNING);
        /* Copy audio_testing_queue_ to audio_decode_queue_ */
        std::lock_guard<std::mutex> lock(audio_queue_mutex_);
        audio_decode_queue_ = std::move(audio_testing_queue_);
        audio_queue_cv_.notify_all();
    }
#endif
}

void AudioService::EnableDeviceAec(bool enable) {
    ESP_LOGI(TAG, "%s device AEC", enable ? "Enabling" : "Disabling");
    if (!audio_processor_initialized_) {
        audio_processor_->Initialize(codec_, OPUS_FRAME_DURATION_MS, models_list_);
        audio_processor_initialized_ = true;
    }

    audio_processor_->EnableDeviceAec(enable);
}

void AudioService::SetCallbacks(AudioServiceCallbacks& callbacks) {
    MergeCallback(callbacks_.on_send_queue_available, callbacks.on_send_queue_available);
    MergeCallback(callbacks_.on_wake_word_detected, callbacks.on_wake_word_detected);
    MergeCallback(callbacks_.on_vad_change, callbacks.on_vad_change);
    MergeCallback(callbacks_.on_audio_testing_queue_full, callbacks.on_audio_testing_queue_full);
}

void AudioService::PlaySound(const std::string_view& ogg) {
    if (!codec_->output_enabled()) {
        esp_timer_stop(audio_power_timer_);
        esp_timer_start_periodic(audio_power_timer_, AUDIO_POWER_CHECK_INTERVAL_MS * 1000);
        codec_->EnableOutput(true);
    }

#if (defined(CONFIG_SPEAKING_FIRST_MUTE_TIME) && CONFIG_SPEAKING_FIRST_MUTE_TIME > 0)
    PushMuteAudio(CONFIG_SPEAKING_FIRST_MUTE_TIME);
#endif

    const uint8_t* buf = reinterpret_cast<const uint8_t*>(ogg.data());
    size_t size = ogg.size();
    size_t offset = 0;

    auto find_page = [&](size_t start)->size_t {
        for (size_t i = start; i + 4 <= size; ++i) {
            if (buf[i] == 'O' && buf[i+1] == 'g' && buf[i+2] == 'g' && buf[i+3] == 'S') return i;
        }
        return static_cast<size_t>(-1);
    };

    bool seen_head = false;
    bool seen_tags = false;
    int sample_rate = 16000; // 默认值

    while (true) {
        size_t pos = find_page(offset);
        if (pos == static_cast<size_t>(-1)) break;
        offset = pos;
        if (offset + 27 > size) break;

        const uint8_t* page = buf + offset;
        uint8_t page_segments = page[26];
        size_t seg_table_off = offset + 27;
        if (seg_table_off + page_segments > size) break;

        size_t body_size = 0;
        for (size_t i = 0; i < page_segments; ++i) body_size += page[27 + i];

        size_t body_off = seg_table_off + page_segments;
        if (body_off + body_size > size) break;

        // Parse packets using lacing
        size_t cur = body_off;
        size_t seg_idx = 0;
        while (seg_idx < page_segments) {
            size_t pkt_len = 0;
            size_t pkt_start = cur;
            bool continued = false;
            do {
                uint8_t l = page[27 + seg_idx++];
                pkt_len += l;
                cur += l;
                continued = (l == 255);
            } while (continued && seg_idx < page_segments);

            if (pkt_len == 0) continue;
            const uint8_t* pkt_ptr = buf + pkt_start;

            if (!seen_head) {
                // 解析OpusHead包
                if (pkt_len >= 19 && std::memcmp(pkt_ptr, "OpusHead", 8) == 0) {
                    seen_head = true;
                    
                    // OpusHead结构：[0-7] "OpusHead", [8] version, [9] channel_count, [10-11] pre_skip
                    // [12-15] input_sample_rate, [16-17] output_gain, [18] mapping_family
                    if (pkt_len >= 12) {
                        uint8_t version = pkt_ptr[8];
                        uint8_t channel_count = pkt_ptr[9];
                        
                        if (pkt_len >= 16) {
                            // 读取输入采样率 (little-endian)
                            sample_rate = pkt_ptr[12] | (pkt_ptr[13] << 8) | 
                                        (pkt_ptr[14] << 16) | (pkt_ptr[15] << 24);
                            ESP_LOGI(TAG, "OpusHead: version=%d, channels=%d, sample_rate=%d", 
                                   version, channel_count, sample_rate);
                        }
                    }
                }
                continue;
            }
            if (!seen_tags) {
                // Expect OpusTags in second packet
                if (pkt_len >= 8 && std::memcmp(pkt_ptr, "OpusTags", 8) == 0) {
                    seen_tags = true;
                }
                continue;
            }

#ifdef CONFIG_USE_AUDIO_CODEC_DECODE_OPUS
        auto task = std::make_unique<AudioTask>();
        task->type = kAudioTaskTypeDecodeToPlaybackQueue;
        task->oups.resize(payload_size);
        memcpy(task->oups.data(), p3->payload, payload_size);
        {
            lock.lock();
            audio_playback_queue_.push_back(std::move(task));
            audio_queue_cv_.notify_all();
        }
#else
        // Audio packet (Opus)
        auto packet = std::make_unique<AudioStreamPacket>();
        packet->sample_rate = sample_rate;
        packet->frame_duration = 60;
        packet->payload.resize(pkt_len);
        std::memcpy(packet->payload.data(), pkt_ptr, pkt_len);
        PushPacketToDecodeQueue(std::move(packet), true);
#endif
        }

        offset = body_off + body_size;
    }
#ifdef CONFIG_USE_AUDIO_CODEC_DECODE_OPUS
    auto task = std::make_unique<AudioTask>();
    task->timestamp = 0xFFFFFFFE;
    {
        lock.lock();
        audio_playback_queue_.push_back(std::move(task));
        audio_queue_cv_.notify_all();
    }
#endif
}

bool AudioService::IsIdle() {
    std::lock_guard<std::mutex> lock(audio_queue_mutex_);
    return audio_encode_queue_.empty() && audio_decode_queue_.empty() && audio_playback_queue_.empty() && audio_testing_queue_.empty();
}

bool AudioService::WaitForPlayCompletion(int timeout_ms) {
    std::unique_lock<std::mutex> lock(audio_queue_mutex_);
    bool status = true; 
    if(timeout_ms == -1){
        audio_queue_cv_.wait(lock, [this]{
            return audio_decode_queue_.empty() && audio_playback_queue_.empty();
        });
    }else{
        status = audio_queue_cv_.wait_for(lock, std::chrono::milliseconds(timeout_ms), [this]{
            return audio_decode_queue_.empty() && audio_playback_queue_.empty();
        });
    }
    return status;
}

void AudioService::ResetDecoder() {
    std::lock_guard<std::mutex> lock(audio_queue_mutex_);
    opus_decoder_->ResetState();
    timestamp_queue_.clear();
    audio_decode_queue_.clear();
    audio_playback_queue_.clear();
    audio_testing_queue_.clear();
    audio_queue_cv_.notify_all();

    curr_play_sound_ = nullptr;
}

void AudioService::CheckAndUpdateAudioPowerState() {
    auto now = std::chrono::steady_clock::now();
    auto input_elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - last_input_time_).count();
    auto output_elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - last_output_time_).count();
    if (input_elapsed > AUDIO_POWER_TIMEOUT_MS && codec_->input_enabled()) {
        // codec_->EnableInput(false);
        // ESP_LOGW(TAG, "Audio power timeout, input disabled");
    }
    if (output_elapsed > AUDIO_POWER_TIMEOUT_MS && codec_->output_enabled()) {
        // codec_->EnableOutput(false);
        // ESP_LOGW(TAG, "Audio power timeout, output disabled");
    }
    if (!codec_->input_enabled() && !codec_->output_enabled()) {
        esp_timer_stop(audio_power_timer_);
        // ESP_LOGW(TAG, "Audio power timeout, timer stopped");
    }
}

void AudioService::SetModelsList(srmodel_list_t* models_list) {
    models_list_ = models_list;

#if CONFIG_IDF_TARGET_ESP32S3 || CONFIG_IDF_TARGET_ESP32P4
    // 优先检查 VB6824 DualWakeWord 配置
#if defined(CONFIG_VB6824_TYPE_OPUS_16K_20MS_PCM_16K) && defined(CONFIG_VB6824_DUAL_WAKE_WORD)
    ESP_LOGI(TAG, "VB6824 DualWakeWord enabled - creating DualWakeWord instance");
    wake_word_ = std::make_unique<DualWakeWord>();
#else
    if (models_list_ == nullptr) {
#ifdef CONFIG_USE_AFE_WAKE_WORD
        ESP_LOGI(TAG, "Using built-in AFE WakeNet model");
        wake_word_ = std::make_unique<AfeWakeWord>();
#else
        wake_word_ = nullptr;
#endif
    } else if (esp_srmodel_filter(models_list_, ESP_MN_PREFIX, NULL) != nullptr) {
        wake_word_ = std::make_unique<CustomWakeWord>();
    } else if (esp_srmodel_filter(models_list_, ESP_WN_PREFIX, NULL) != nullptr) {
        wake_word_ = std::make_unique<AfeWakeWord>();
    } else {
        wake_word_ = nullptr;
    }
#endif
#else
    if (models_list_ == nullptr) {
#ifdef CONFIG_USE_ESP_WAKE_WORD
        ESP_LOGI(TAG, "Using built-in ESP WakeNet model");
        wake_word_ = std::make_unique<EspWakeWord>();
#else
        wake_word_ = nullptr;
#endif
    } else if (esp_srmodel_filter(models_list_, ESP_WN_PREFIX, NULL) != nullptr) {
        wake_word_ = std::make_unique<EspWakeWord>();
    } else {
        wake_word_ = nullptr;
    }
#endif

    if (wake_word_) {
        wake_word_->OnWakeWordDetected([this](const std::string& wake_word) {
            if (callbacks_.on_wake_word_detected) {
                callbacks_.on_wake_word_detected(wake_word);
            }
        });
    }
}

bool AudioService::IsAfeWakeWord() {
#if CONFIG_IDF_TARGET_ESP32S3 || CONFIG_IDF_TARGET_ESP32P4
    return wake_word_ != nullptr && (AfeWakeWord*)(wake_word_.get()) != nullptr;
#else
    return false;
#endif
}

bool AudioService::CanDetectWakeWordWhileSpeaking() const {
    return wake_word_ != nullptr && wake_word_->CanDetectWhileSpeaking();
}

bool AudioService::IsDualWakeWordEnabled() const {
#if defined(CONFIG_VB6824_TYPE_OPUS_16K_20MS_PCM_16K) && defined(CONFIG_VB6824_DUAL_WAKE_WORD)
    return wake_word_ != nullptr;
#else
    return false;
#endif
}

AudioService::WakeWordSource AudioService::GetLastWakeWordSource() const {
#if defined(CONFIG_VB6824_TYPE_OPUS_16K_20MS_PCM_16K) && defined(CONFIG_VB6824_DUAL_WAKE_WORD)
    if (wake_word_ != nullptr) {
        auto* dual_wake_word = static_cast<DualWakeWord*>(wake_word_.get());
        auto source = dual_wake_word->GetLastDetectedSource();
        return (source == DualWakeWord::VB6824_DETECTED) ? VB6824_DETECTED : ESP32_DETECTED;
    }
#endif
    return ESP32_DETECTED;
}

std::unique_ptr<AudioStreamPacket> AudioService::GetMutePacket() {
    uint8_t opus[] = {0x5b, 0x41, 0x61, 0x01, 0xb8, 0xde, 0x72, 0x36, 0x92, 0x1f, 0x05, 0xfa, 0x47, 0x8d, 0x69, 0x2c, 0x8f, 0x20, 0x0a, 0xfb, 0xfb, 0x2b, 0x20, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    
    auto packet = std::make_unique<AudioStreamPacket>();
    packet->sample_rate = 16000;
    packet->frame_duration = 60;
    packet->payload.resize(sizeof(opus));
    memcpy(packet->payload.data(), (uint8_t *)opus, sizeof(opus));
    return packet;
}

void AudioService::PushMuteAudio(int mute_time) {
    for (size_t i = 0; i < (mute_time/60); i++) {
        auto packet = GetMutePacket();
#ifdef CONFIG_USE_AUDIO_CODEC_DECODE_OPUS
        auto task = std::make_unique<AudioTask>();
        task->type = kAudioTaskTypeDecodeToPlaybackQueue;
        task->oups.resize(packet->payload.size());
        memcpy(task->oups.data(), packet->payload.data(), packet->payload.size());
        {
            lock.lock();
            audio_playback_queue_.push_back(std::move(task));
            audio_queue_cv_.notify_all();
        }
#else
        PushPacketToDecodeQueue(std::move(packet), true);
#endif
    }
}
