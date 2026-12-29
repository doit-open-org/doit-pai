#include "linear_resampler.h"
#include <cmath>
#include <algorithm>
#include <esp_log.h>

#ifndef LINEAR_RESAMPLER_HIGH_PRECISION
#define LINEAR_RESAMPLER_HIGH_PRECISION 0
#endif

#if (LINEAR_RESAMPLER_HIGH_PRECISION != 0) && (LINEAR_RESAMPLER_HIGH_PRECISION != 1)
#error "LINEAR_RESAMPLER_HIGH_PRECISION must be 0 or 1"
#endif

static const char* TAG = "LinearResampler";

LinearResampler::LinearResampler()
    : resample_phase_q32_(0),
      resample_step_q32_(0),
      resample_input_rate_(0),
      resample_output_rate_(0),
      resample_last_sample_(0),
      resample_has_last_sample_(false),
      resample_prefilter_y_q15_{0, 0, 0},
      resample_prefilter_alpha_q15_(0),
      resample_prefilter_stages_(0),
      resample_prefilter_enabled_(false) {
}

LinearResampler::~LinearResampler() {
}

void LinearResampler::Configure(int input_sample_rate, int output_sample_rate) {
    if (input_sample_rate <= 0 || output_sample_rate <= 0) {
        ESP_LOGE(TAG, "Invalid sample rates: input=%d, output=%d", input_sample_rate, output_sample_rate);
        return;
    }

    // Check if parameters truly changed
    const bool params_changed = (resample_input_rate_ != input_sample_rate || 
                                 resample_output_rate_ != output_sample_rate);
    const bool already_configured = (resample_step_q32_ != 0);
    
    // Smart configuration: only reset state if parameters actually change
    if (!params_changed && already_configured) {
        // Parameters unchanged, resampler already configured
        // Keep current phase and filter state for smooth audio continuity
        return;
    }

    // Determine if prefilter is needed
    const bool need_prefilter = (output_sample_rate < input_sample_rate);
    const bool prefilter_changed = (resample_prefilter_enabled_ != need_prefilter);
    
    // Reset all state when parameters change or prefilter mode changes
    if (params_changed || prefilter_changed) {
        Reset();
    }

    resample_input_rate_ = input_sample_rate;
    resample_output_rate_ = output_sample_rate;

    if (input_sample_rate != output_sample_rate) {
        resample_step_q32_ = ((uint64_t)input_sample_rate << 32) / (uint64_t)output_sample_rate;
    }

    resample_prefilter_enabled_ = need_prefilter;

    if (need_prefilter) {
        // Tuning targets common voice paths:
        // 48k->16k : strongest anti-aliasing, 3 cascaded 1-pole stages.
        // 44.1k->16k : strong anti-aliasing, 3 stages.
        // 24k->16k : moderate anti-aliasing, 2 stages.
        const double ratio = (double)input_sample_rate / (double)output_sample_rate;
        double cutoff_scale = 0.42;
        uint8_t stages = 1;
        if (input_sample_rate == 48000 && output_sample_rate == 16000) {
            stages = 3;
            cutoff_scale = 0.36;
        } else if (input_sample_rate == 44100 && output_sample_rate == 16000) {
            stages = 3;
            cutoff_scale = 0.37;
        } else if (input_sample_rate == 24000 && output_sample_rate == 16000) {
            stages = 2;
            cutoff_scale = 0.40;
        } else if (ratio >= 2.4) {
            stages = 3;
            cutoff_scale = 0.37;
        } else if (ratio >= 1.6) {
            stages = 2;
            cutoff_scale = 0.40;
        }
        resample_prefilter_stages_ = stages;

        constexpr double kPi = 3.14159265358979323846;
        const double cutoff = cutoff_scale * (double)output_sample_rate;
        double alpha = 1.0 - std::exp((-2.0 * kPi * cutoff) / (double)input_sample_rate);
        alpha = std::max(0.01, std::min(0.95, alpha));
        resample_prefilter_alpha_q15_ = (int32_t)llround(alpha * 32768.0);
    } else {
        resample_prefilter_alpha_q15_ = 0;
        resample_prefilter_stages_ = 0;
    }

    ESP_LOGI(TAG, "Configured: %d Hz -> %d Hz (prefilter=%s)",
             input_sample_rate, output_sample_rate,
             resample_prefilter_enabled_ ? "enabled" : "disabled");
}

int LinearResampler::Process(const int16_t* input, int input_samples, int16_t* output) {
    if (!input || input_samples <= 0 || !output) {
        return 0;
    }

    if (resample_input_rate_ == 0 || resample_output_rate_ == 0) {
        ESP_LOGE(TAG, "Resampler not configured");
        return 0;
    }

    auto clamp_i16 = [](int32_t v) -> int16_t {
        if (v > 32767) return 32767;
        if (v < -32768) return -32768;
        return (int16_t)v;
    };
    auto interpolate = [&](int32_t s0, int32_t s1, uint32_t frac_q32) -> int16_t {
        const int32_t diff = s1 - s0;
#if LINEAR_RESAMPLER_HIGH_PRECISION
        const int64_t prod = (int64_t)diff * (int64_t)frac_q32;
        const int64_t round = (prod >= 0) ? (1LL << 31) : -(1LL << 31);
        const int32_t interp = (int32_t)((prod + round) >> 32);
        return clamp_i16(s0 + interp);
#else
        // Low precision mode: use Q1.15 fraction and 32-bit multiply/truncation.
        // For linear interpolation between two int16 samples, output stays in int16 range.
        const int32_t frac_q15 = (int32_t)(frac_q32 >> 17);
        const int32_t interp = (diff * frac_q15) >> 15;
        return (int16_t)(s0 + interp);
#endif
    };

    // Equal rate passthrough - reset ALL state to ensure clean transitions
    if (resample_input_rate_ == resample_output_rate_) {
        if (input_samples > 0) {
            resample_last_sample_ = input[input_samples - 1];
            resample_has_last_sample_ = true;
        }
        // Reset phase and filter state to prevent artifacts when resampling resumes
        resample_phase_q32_ = 0;
        resample_prefilter_y_q15_[0] = 0;
        resample_prefilter_y_q15_[1] = 0;
        resample_prefilter_y_q15_[2] = 0;
        memcpy(output, input, input_samples * sizeof(int16_t));
        return input_samples;
    }

    // Determine if prefilter should be active for this call
    const bool need_prefilter = (resample_output_rate_ < resample_input_rate_);
    
    // Reset prefilter state if prefilter mode changed
    if (need_prefilter != resample_prefilter_enabled_) {
        resample_prefilter_enabled_ = need_prefilter;
        resample_prefilter_y_q15_[0] = 0;
        resample_prefilter_y_q15_[1] = 0;
        resample_prefilter_y_q15_[2] = 0;
    }

    const int16_t* source = input;

    if (resample_prefilter_enabled_) {
        if (resample_prefilter_buffer_.size() < (size_t)input_samples) {
            resample_prefilter_buffer_.resize(input_samples);
        }

        const int32_t alpha_q15 = resample_prefilter_alpha_q15_;
        int32_t y0 = resample_prefilter_y_q15_[0];
        int32_t y1 = resample_prefilter_y_q15_[1];
        int32_t y2 = resample_prefilter_y_q15_[2];

        if (resample_prefilter_stages_ <= 1) {
            for (int i = 0; i < input_samples; ++i) {
                const int32_t x_q15 = ((int32_t)input[i]) << 15;
                y0 += (int32_t)(((int64_t)(x_q15 - y0) * alpha_q15 + (1LL << 14)) >> 15);
                resample_prefilter_buffer_[i] = clamp_i16((y0 + (1 << 14)) >> 15);
            }
        } else if (resample_prefilter_stages_ == 2) {
            for (int i = 0; i < input_samples; ++i) {
                const int32_t x_q15 = ((int32_t)input[i]) << 15;
                y0 += (int32_t)(((int64_t)(x_q15 - y0) * alpha_q15 + (1LL << 14)) >> 15);
                y1 += (int32_t)(((int64_t)(y0 - y1) * alpha_q15 + (1LL << 14)) >> 15);
                resample_prefilter_buffer_[i] = clamp_i16((y1 + (1 << 14)) >> 15);
            }
        } else {
            for (int i = 0; i < input_samples; ++i) {
                const int32_t x_q15 = ((int32_t)input[i]) << 15;
                y0 += (int32_t)(((int64_t)(x_q15 - y0) * alpha_q15 + (1LL << 14)) >> 15);
                y1 += (int32_t)(((int64_t)(y0 - y1) * alpha_q15 + (1LL << 14)) >> 15);
                y2 += (int32_t)(((int64_t)(y1 - y2) * alpha_q15 + (1LL << 14)) >> 15);
                resample_prefilter_buffer_[i] = clamp_i16((y2 + (1 << 14)) >> 15);
            }
        }

        resample_prefilter_y_q15_[0] = y0;
        resample_prefilter_y_q15_[1] = y1;
        resample_prefilter_y_q15_[2] = y2;
        source = resample_prefilter_buffer_.data();
    }

    const size_t history_size = resample_has_last_sample_ ? 1 : 0;
    const size_t total_src_samples = history_size + (size_t)input_samples;

    if (total_src_samples < 2) {
        if (total_src_samples == 1) {
            resample_last_sample_ = (history_size == 1) ? resample_last_sample_ : source[0];
            resample_has_last_sample_ = true;
        }
        return 0;
    }

    uint64_t work_phase_q32_ = resample_phase_q32_;
    int output_count = 0;

    const uint64_t frac_mask = 0xFFFFFFFFULL;
    const uint64_t step_48k_to_16k_q32 = 3ULL << 32;
    const uint64_t step_24k_to_16k_q32 = 3ULL << 31; // 1.5 in Q32.32

    const bool fast_48k_to_16k =
        (resample_input_rate_ == 48000 && resample_output_rate_ == 16000 &&
         resample_step_q32_ == step_48k_to_16k_q32 &&
         (work_phase_q32_ & frac_mask) == 0);
    const bool fast_24k_to_16k =
        (resample_input_rate_ == 24000 && resample_output_rate_ == 16000 &&
         resample_step_q32_ == step_24k_to_16k_q32);

    if (fast_48k_to_16k) {
        size_t idx = (size_t)(work_phase_q32_ >> 32);
        if (history_size == 0) {
            while ((idx + 1) < total_src_samples) {
                output[output_count++] = source[idx];
                idx += 3;
            }
        } else {
            while ((idx + 1) < total_src_samples) {
                output[output_count++] = (idx == 0) ? resample_last_sample_ : source[idx - 1];
                idx += 3;
            }
        }
        work_phase_q32_ = ((uint64_t)idx << 32);
    } else if (fast_24k_to_16k) {
        if (history_size == 0) {
            while (true) {
                const size_t idx = (size_t)(work_phase_q32_ >> 32);
                if ((idx + 1) >= total_src_samples) {
                    break;
                }
                const uint32_t frac = (uint32_t)(work_phase_q32_ & frac_mask);
                const int32_t s0 = (int32_t)source[idx];
                if (frac == 0) {
                    output[output_count++] = (int16_t)s0;
                } else {
                    const int32_t s1 = (int32_t)source[idx + 1];
                    const int32_t diff = s1 - s0;
                    const int32_t interp = (diff >= 0) ? ((diff + 1) >> 1) : ((diff - 1) >> 1);
                    output[output_count++] = clamp_i16(s0 + interp);
                }
                work_phase_q32_ += resample_step_q32_;
            }
        } else {
            while (true) {
                const size_t idx = (size_t)(work_phase_q32_ >> 32);
                if ((idx + 1) >= total_src_samples) {
                    break;
                }
                const uint32_t frac = (uint32_t)(work_phase_q32_ & frac_mask);
                const int32_t s0 = (idx == 0) ? (int32_t)resample_last_sample_
                                              : (int32_t)source[idx - 1];
                if (frac == 0) {
                    output[output_count++] = (int16_t)s0;
                } else {
                    const int32_t s1 = (int32_t)source[idx];
                    const int32_t diff = s1 - s0;
                    const int32_t interp = (diff >= 0) ? ((diff + 1) >> 1) : ((diff - 1) >> 1);
                    output[output_count++] = clamp_i16(s0 + interp);
                }
                work_phase_q32_ += resample_step_q32_;
            }
        }
    } else {
        if (history_size == 0) {
            while (true) {
                const size_t idx = (size_t)(work_phase_q32_ >> 32);
                if ((idx + 1) >= total_src_samples) {
                    break;
                }
                const uint32_t frac = (uint32_t)(work_phase_q32_ & frac_mask);
                const int32_t s0 = (int32_t)source[idx];
#if LINEAR_RESAMPLER_HIGH_PRECISION
                if (frac == 0) {
                    output[output_count++] = (int16_t)s0;
                } else {
                    const int32_t s1 = (int32_t)source[idx + 1];
                    output[output_count++] = interpolate(s0, s1, frac);
                }
#else
                const int32_t s1 = (int32_t)source[idx + 1];
                output[output_count++] = interpolate(s0, s1, frac);
#endif
                work_phase_q32_ += resample_step_q32_;
            }
        } else {
            while (true) {
                const size_t idx = (size_t)(work_phase_q32_ >> 32);
                if ((idx + 1) >= total_src_samples) {
                    break;
                }
                const uint32_t frac = (uint32_t)(work_phase_q32_ & frac_mask);
                const int32_t s0 = (idx == 0) ? (int32_t)resample_last_sample_
                                              : (int32_t)source[idx - 1];
#if LINEAR_RESAMPLER_HIGH_PRECISION
                if (frac == 0) {
                    output[output_count++] = (int16_t)s0;
                } else {
                    const int32_t s1 = (int32_t)source[idx];
                    output[output_count++] = interpolate(s0, s1, frac);
                }
#else
                const int32_t s1 = (int32_t)source[idx];
                output[output_count++] = interpolate(s0, s1, frac);
#endif
                work_phase_q32_ += resample_step_q32_;
            }
        }
    }

    const size_t tail_start = total_src_samples - 1;
    const uint64_t tail_shift_q32 = ((uint64_t)tail_start << 32);
    if (work_phase_q32_ >= tail_shift_q32) {
        resample_phase_q32_ = work_phase_q32_ - tail_shift_q32;
    } else {
        resample_phase_q32_ = 0;
    }
    resample_last_sample_ = source[input_samples - 1];
    resample_has_last_sample_ = true;

    return output_count;
}

int LinearResampler::GetOutputSamples(int input_samples) const {
    if (resample_input_rate_ == 0 || resample_output_rate_ == 0) {
        return input_samples;
    }
    return input_samples * resample_output_rate_ / resample_input_rate_ + 2;
}

void LinearResampler::Reset() {
    resample_phase_q32_ = 0;
    resample_step_q32_ = 0;
    resample_input_rate_ = 0;
    resample_output_rate_ = 0;
    resample_last_sample_ = 0;
    resample_has_last_sample_ = false;
    resample_prefilter_y_q15_[0] = 0;
    resample_prefilter_y_q15_[1] = 0;
    resample_prefilter_y_q15_[2] = 0;
    resample_prefilter_alpha_q15_ = 0;
    resample_prefilter_stages_ = 0;
    resample_prefilter_enabled_ = false;
    resample_prefilter_buffer_.clear();
}
