/*
 * SPDX-FileCopyrightText: 2025
 * SPDX-License-Identifier: MIT
 *
 * Simple Resampler using ESP Audio Effects rate conversion API
 */

#include "simple_resampler.h"
#include "esp_ae_rate_cvt.h"
#include "esp_log.h"
#include <cstring>

static const char* TAG = "SimpleResampler";

SimpleResampler::SimpleResampler()
    : rate_cvt_handle_(nullptr),
      input_sample_rate_(0),
      output_sample_rate_(0),
      channel_(1),
      bits_per_sample_(16),
      complexity_(2) {
}

SimpleResampler::~SimpleResampler() {
    Reset();
}

void SimpleResampler::Configure(int input_sample_rate, int output_sample_rate) {
    if (input_sample_rate <= 0 || output_sample_rate <= 0) {
        ESP_LOGE(TAG, "Invalid sample rates: input=%d, output=%d", input_sample_rate, output_sample_rate);
        return;
    }

    // Check if parameters truly changed
    const bool params_changed = (input_sample_rate_ != input_sample_rate ||
                                 output_sample_rate_ != output_sample_rate);

    if (!params_changed && rate_cvt_handle_ != nullptr) {
        // Parameters unchanged, resampler already configured
        return;
    }

    // Close existing handle if open
    if (rate_cvt_handle_ != nullptr) {
        esp_ae_rate_cvt_close(rate_cvt_handle_);
        rate_cvt_handle_ = nullptr;
    }

    input_sample_rate_ = input_sample_rate;
    output_sample_rate_ = output_sample_rate;

    // Open new rate converter handle
    esp_ae_rate_cvt_cfg_t config = {
        .src_rate = (uint32_t)input_sample_rate_,
        .dest_rate = (uint32_t)output_sample_rate_,
        .channel = channel_,
        .bits_per_sample = bits_per_sample_,
        .complexity = complexity_,
        .perf_type = ESP_AE_RATE_CVT_PERF_TYPE_SPEED
    };

    esp_ae_err_t ret = esp_ae_rate_cvt_open(&config, &rate_cvt_handle_);
    if (ret != ESP_AE_ERR_OK || rate_cvt_handle_ == nullptr) {
        ESP_LOGE(TAG, "Failed to open rate converter: %d", ret);
        rate_cvt_handle_ = nullptr;
        return;
    }

    ESP_LOGI(TAG, "Configured: %d Hz -> %d Hz (channel=%d, bits=%d, complexity=%d)",
             input_sample_rate_, output_sample_rate_, channel_, bits_per_sample_, complexity_);
}

int SimpleResampler::Process(const int16_t* input, int input_samples, int16_t* output) {
    if (!input || input_samples <= 0 || !output) {
        return 0;
    }

    if (rate_cvt_handle_ == nullptr) {
        ESP_LOGE(TAG, "Resampler not configured");
        return 0;
    }

    // Equal rate passthrough
    if (input_sample_rate_ == output_sample_rate_) {
        memcpy(output, input, input_samples * sizeof(int16_t));
        return input_samples;
    }

    // Get maximum output samples needed
    uint32_t out_sample_num = 0;
    esp_ae_err_t ret = esp_ae_rate_cvt_get_max_out_sample_num(rate_cvt_handle_, input_samples, &out_sample_num);
    if (ret != ESP_AE_ERR_OK) {
        ESP_LOGE(TAG, "Failed to get max output sample count: %d", ret);
        return 0;
    }

    // Perform rate conversion
    uint32_t actual_out_samples = out_sample_num;
    ret = esp_ae_rate_cvt_process(rate_cvt_handle_,
                                  (unsigned char*)input,
                                  input_samples,
                                  (unsigned char*)output,
                                  &actual_out_samples);

    if (ret != ESP_AE_ERR_OK) {
        ESP_LOGE(TAG, "Rate conversion failed: %d", ret);
        return 0;
    }

    return (int)actual_out_samples;
}

int SimpleResampler::GetOutputSamples(int input_samples) const {
    if (rate_cvt_handle_ == nullptr) {
        return input_samples;
    }

    uint32_t out_sample_num = 0;
    esp_ae_err_t ret = esp_ae_rate_cvt_get_max_out_sample_num(rate_cvt_handle_, input_samples, &out_sample_num);
    if (ret != ESP_AE_ERR_OK) {
        // Fallback to ratio-based estimation
        if (input_sample_rate_ > 0 && output_sample_rate_ > 0) {
            return input_samples * output_sample_rate_ / input_sample_rate_ + 2;
        }
        return input_samples;
    }

    return (int)out_sample_num;
}

void SimpleResampler::Reset() {
    if (rate_cvt_handle_ != nullptr) {
        esp_ae_rate_cvt_close(rate_cvt_handle_);
        rate_cvt_handle_ = nullptr;
    }

    input_sample_rate_ = 0;
    output_sample_rate_ = 0;
}
