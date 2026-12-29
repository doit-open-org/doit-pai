#include "esp_wake_word.h"
#include <esp_log.h>


#define TAG "EspWakeWord"

EspWakeWord::EspWakeWord() {
}

EspWakeWord::~EspWakeWord() {
    std::lock_guard<std::mutex> lock(mutex_);
    running_ = false;
    DestroyWakeNetLocked();
    if (wakenet_model_ != nullptr) {
        esp_srmodel_deinit(wakenet_model_);
        wakenet_model_ = nullptr;
    }
}

bool EspWakeWord::CreateWakeNetLocked() {
    if (wakenet_iface_ == nullptr || model_name_.empty()) {
        ESP_LOGE(TAG, "WakeNet interface or model name not initialized");
        return false;
    }

    wakenet_data_ = wakenet_iface_->create(model_name_.c_str(), DET_MODE_95);
    if (wakenet_data_ == nullptr) {
        ESP_LOGE(TAG, "Failed to create wakenet data for model: %s", model_name_.c_str());
        return false;
    }

    return true;
}

void EspWakeWord::DestroyWakeNetLocked() {
    if (wakenet_data_ != nullptr && wakenet_iface_ != nullptr) {
        wakenet_iface_->destroy(wakenet_data_);
        wakenet_data_ = nullptr;
    }
}

bool EspWakeWord::Initialize(AudioCodec* codec, srmodel_list_t* models_list) {
    std::lock_guard<std::mutex> lock(mutex_);
    codec_ = codec;

    if (models_list == nullptr) {
        wakenet_model_ = esp_srmodel_init("model");
    } else {
        wakenet_model_ = models_list;
    }

    if (wakenet_model_ == nullptr || wakenet_model_->num == -1) {
        ESP_LOGE(TAG, "Failed to initialize wakenet model");
        return false;
    }
    if(wakenet_model_->num > 1) {
        ESP_LOGW(TAG, "More than one model found, using the first one");
    } else if (wakenet_model_->num == 0) {
        ESP_LOGE(TAG, "No model found");
        return false;
    }
    model_name_ = wakenet_model_->model_name[0];
    wakenet_iface_ = (esp_wn_iface_t*)esp_wn_handle_from_name(model_name_.c_str());
    if (wakenet_iface_ == nullptr) {
        ESP_LOGE(TAG, "Failed to get wakenet interface for model: %s", model_name_.c_str());
        return false;
    }
    if (!CreateWakeNetLocked()) {
        return false;
    }

    int frequency = wakenet_iface_->get_samp_rate(wakenet_data_);
    int audio_chunksize = wakenet_iface_->get_samp_chunksize(wakenet_data_);
    ESP_LOGI(TAG, "Wake word(%s),freq: %d, chunksize: %d", model_name_.c_str(), frequency, audio_chunksize);

    return true;
}

void EspWakeWord::OnWakeWordDetected(std::function<void(const std::string& wake_word)> callback) {
    wake_word_detected_callback_ = callback;
}

void EspWakeWord::Start() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (needs_recreate_) {
        DestroyWakeNetLocked();
        if (!CreateWakeNetLocked()) {
            running_ = false;
            needs_recreate_ = true;
            ESP_LOGE(TAG, "Failed to recreate WakeNet state");
            return;
        }
        needs_recreate_ = false;
    }
    running_ = (wakenet_data_ != nullptr);
}

void EspWakeWord::Stop() {
    running_ = false;
}

void EspWakeWord::Feed(const std::vector<int16_t>& data) {
    std::function<void(const std::string& wake_word)> callback;
    std::string detected_wake_word;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (wakenet_data_ == nullptr || !running_) {
            return;
        }

        int res = wakenet_iface_->detect(wakenet_data_, (int16_t *)data.data());
        if (res <= 0) {
            return;
        }

        detected_wake_word = wakenet_iface_->get_word_name(wakenet_data_, res);
        last_detected_wake_word_ = detected_wake_word;
        running_ = false;
        needs_recreate_ = true;
        callback = wake_word_detected_callback_;
    }

    if (callback) {
        callback(detected_wake_word);
    }
}

size_t EspWakeWord::GetFeedSize() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (wakenet_data_ == nullptr) {
        return 0;
    }
    return wakenet_iface_->get_samp_chunksize(wakenet_data_);
}

void EspWakeWord::EncodeWakeWordData() {
}

bool EspWakeWord::GetWakeWordOpus(std::vector<uint8_t>& opus) {
    return false;
}
