#include "dual_wake_word.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "vb6824.h"
#include "opus_decoder.h"

static const char* TAG = "DualWakeWord";

DualWakeWord::DualWakeWord()
    : codec_(nullptr),
      running_(false),
      esp_wake_net_enabled_(true),
      esp_wake_net_supported_(true),
      opus_decoding_enabled_(false),
      is_opus_mode_(false),
      vb6824_wakeup_triggered_(false),
      last_detected_source_(VB6824_DETECTED),
      last_trigger_time_us_(0) {
}

DualWakeWord::~DualWakeWord() {
    Stop();
}

std::unique_ptr<WakeWord> DualWakeWord::CreateLocalWakeWord(srmodel_list_t* models_list) {
    if (models_list != nullptr && esp_srmodel_filter(models_list, ESP_MN_PREFIX, NULL) != nullptr) {
        ESP_LOGI(TAG, "Using Multinet as ESP32 local wake-word backend");
        return std::make_unique<CustomWakeWord>();
    }

    ESP_LOGI(TAG, "Using WakeNet as ESP32 local wake-word backend");
    return std::make_unique<EspWakeWord>();
}

bool DualWakeWord::Initialize(AudioCodec* codec, srmodel_list_t* models_list) {
    codec_ = codec;

#if defined(CONFIG_VB6824_TYPE_PCM_16K)
    is_opus_mode_ = false;
    esp_wake_net_supported_ = true;
    opus_decoding_enabled_ = false;
    ESP_LOGI(TAG, "VB6824 in PCM mode - ESP32 WakeNet directly supported");
#elif defined(CONFIG_VB6824_TYPE_OPUS_16K_20MS_PCM_16K)
    is_opus_mode_ = true;
    ESP_LOGW(TAG, "VB6824 in OPUS mode - initializing dedicated OpusDecoder");

    #if defined(CONFIG_VB6824_OPUS_DECODE_SW) || defined(CONFIG_VB6824_OPUS_DECODE_HW)
        int free_psram = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
        int free_sram = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
        ESP_LOGI(TAG, "Memory before decoder: PSRAM=%d, SRAM=%d", free_psram, free_sram);

        // 使用 PSRAM 分配 OpusDecoder，节省宝贵的内部 SRAM
        opus_decoder_.reset(new (std::nothrow) OpusDecoderWrapper(16000, 1, 20));
        if (opus_decoder_) {
            esp_wake_net_supported_ = true;
            opus_decoding_enabled_ = true;
            
            free_psram = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
            free_sram = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
            ESP_LOGI(TAG, "OPUS decoder initialized successfully (PSRAM=%d, SRAM=%d)", free_psram, free_sram);
        } else {
            esp_wake_net_supported_ = false;
            opus_decoding_enabled_ = false;
            ESP_LOGE(TAG, "Failed to initialize OPUS decoder (out of memory)");
        }
    #else
        esp_wake_net_supported_ = false;
        opus_decoding_enabled_ = false;
        ESP_LOGW(TAG, "OPUS decoding not enabled in menuconfig");
        ESP_LOGW(TAG, "Enable: Component config → VB6824 → OPUS Decode Mode");
    #endif
#else
    is_opus_mode_ = false;
    esp_wake_net_supported_ = false;
    opus_decoding_enabled_ = false;
    ESP_LOGW(TAG, "Unknown VB6824 mode - ESP32 WakeNet disabled");
#endif

    if (esp_wake_net_supported_) {
        local_wake_word_ = CreateLocalWakeWord(models_list);
        if (!local_wake_word_ || !local_wake_word_->Initialize(codec, models_list)) {
            ESP_LOGW(TAG, "Failed to initialize ESP32 local wake-word backend, will only use VB6824 wake word");
            esp_wake_net_enabled_ = false;
        } else {
            local_wake_word_->OnWakeWordDetected(
                [this](const std::string& wake_word) {
                    OnLocalWakeWordDetected(wake_word);
                }
            );
            ESP_LOGI(TAG, "ESP32 local wake-word backend initialized successfully");
        }
    } else {
        esp_wake_net_enabled_ = false;
        ESP_LOGI(TAG, "ESP32 local wake-word backend disabled in current configuration");
    }

    vb6824_register_voice_command_cb(Vb6824WakeWordCallback, this);

    std::string mode_str = is_opus_mode_ ? "OPUS" : "PCM";
    std::string esp_status = esp_wake_net_enabled_ ? "enabled" : "disabled";
    
    ESP_LOGI(TAG, "Dual wake word engine initialized");
    ESP_LOGI(TAG, "  Mode: %s", mode_str.c_str());
    ESP_LOGI(TAG, "  ESP32 local wake word: %s", esp_status.c_str());
    if (is_opus_mode_ && esp_wake_net_enabled_) {
        ESP_LOGI(TAG, "  OPUS decoding: enabled (CPU overhead ~10%%)");
    }

    return true;
}

void DualWakeWord::Vb6824WakeWordCallback(char* command, uint16_t len, void* arg) {
    auto* this_ptr = static_cast<DualWakeWord*>(arg);
    if (this_ptr && command && len > 0) {
        std::string cmd(command, len);
        this_ptr->HandleVb6824WakeWord(cmd);
    }
}

void DualWakeWord::HandleVb6824WakeWord(const std::string& command) {
    if (!running_) {
        return;
    }

    const char* vb6824_wakeup_word = vb6824_get_wakeup_word();
    if (vb6824_wakeup_word && command.compare(vb6824_wakeup_word) == 0) {
        ESP_LOGI(TAG, "VB6824 wake word detected: %s", command.c_str());

        std::lock_guard<std::mutex> lock(callback_mutex_);

        int64_t current_time = esp_timer_get_time();
        if (current_time - last_trigger_time_us_ < COOLDOWN_TIME_US) {
            ESP_LOGW(TAG, "VB6824 wake word ignored (cooldown period)");
            return;
        }

        last_detected_wake_word_ = command;
        last_detected_source_ = VB6824_DETECTED;
        last_trigger_time_us_ = current_time;
        vb6824_wakeup_triggered_ = true;

        if (wake_word_detected_callback_) {
            wake_word_detected_callback_(command);
        }

        running_ = false;
    } else {
        ESP_LOGD(TAG, "VB6824 command received: %s (not wake word)", command.c_str());
    }
}

void DualWakeWord::OnLocalWakeWordDetected(const std::string& wake_word) {
    ESP_LOGI(TAG, "ESP32 local wake word detected: %s", wake_word.c_str());

    std::lock_guard<std::mutex> lock(callback_mutex_);

    int64_t current_time = esp_timer_get_time();
    if (current_time - last_trigger_time_us_ < COOLDOWN_TIME_US) {
        ESP_LOGW(TAG, "ESP32 wake word ignored (cooldown period)");
        return;
    }

    last_detected_wake_word_ = wake_word;
    last_detected_source_ = ESP32_DETECTED;
    last_trigger_time_us_ = current_time;

    if (wake_word_detected_callback_) {
        wake_word_detected_callback_(wake_word);
    }

    running_ = false;
}

void DualWakeWord::Feed(const std::vector<int16_t>& data) {
    if (!running_ || !esp_wake_net_enabled_) {
        return;
    }

    if (local_wake_word_) {
        local_wake_word_->Feed(data);
    }
}

void DualWakeWord::FeedOpus(const std::vector<uint8_t>& opus_data) {
    if (!running_ || !esp_wake_net_enabled_ || !opus_decoding_enabled_) {
        return;
    }

    if (!opus_decoder_ || !local_wake_word_) {
        return;
    }

    std::vector<int16_t> pcm_data;
    {
        std::vector<uint8_t> opus_copy = opus_data;
        if (!opus_decoder_->Decode(std::move(opus_copy), pcm_data)) {
            return;
        }
    }

    if (pcm_data.empty()) {
        return;
    }

    pcm_accumulator_.insert(pcm_accumulator_.end(), pcm_data.begin(), pcm_data.end());

    size_t feed_size = local_wake_word_->GetFeedSize();
    while (pcm_accumulator_.size() >= feed_size) {
        std::vector<int16_t> chunk(pcm_accumulator_.begin(), pcm_accumulator_.begin() + feed_size);
        pcm_accumulator_.erase(pcm_accumulator_.begin(), pcm_accumulator_.begin() + feed_size);
        local_wake_word_->Feed(chunk);
    }
}

void DualWakeWord::OnWakeWordDetected(std::function<void(const std::string& wake_word)> callback) {
    wake_word_detected_callback_ = callback;
}

void DualWakeWord::Start() {
    running_ = true;
    vb6824_wakeup_triggered_ = false;
    pcm_accumulator_.clear();

    if (esp_wake_net_enabled_ && local_wake_word_) {
        local_wake_word_->Start();
    }

    ESP_LOGI(TAG, "Dual wake word engine started (mode: %s)", 
             is_opus_mode_ ? "OPUS" : "PCM");
}

void DualWakeWord::Stop() {
    running_ = false;

    if (local_wake_word_) {
        local_wake_word_->Stop();
    }

    ESP_LOGI(TAG, "Dual wake word engine stopped");
}

size_t DualWakeWord::GetFeedSize() {
    if (esp_wake_net_enabled_ && local_wake_word_) {
        return local_wake_word_->GetFeedSize();
    }
    return 0;
}

void DualWakeWord::EncodeWakeWordData() {
}

bool DualWakeWord::GetWakeWordOpus(std::vector<uint8_t>& opus) {
    return false;
}

void DualWakeWord::EnableEspWakeNet(bool enable) {
    if (!esp_wake_net_supported_) {
        ESP_LOGW(TAG, "Cannot enable ESP32 WakeNet - not supported in current VB6824 mode");
        if (is_opus_mode_ && !opus_decoding_enabled_) {
            ESP_LOGW(TAG, "Enable OPUS decoding: menuconfig → VB6824 → OPUS Decode Mode");
        }
        return;
    }

    esp_wake_net_enabled_ = enable;
    ESP_LOGI(TAG, "ESP32 WakeNet %s", enable ? "enabled" : "disabled");
}
