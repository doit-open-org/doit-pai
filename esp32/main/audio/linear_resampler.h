#ifndef LINEAR_RESAMPLER_H_
#define LINEAR_RESAMPLER_H_

#include <cstdint>
#include <vector>

/**
 * @brief Lightweight linear interpolation resampler with optional prefilter
 *
 * Features:
 * - Simple linear interpolation with Q32.32 phase accumulator
 * - Optional 1st-order IIR prefilter for downsampling (anti-aliasing)
 * - Minimal memory footprint (~24 bytes state)
 * - Low CPU usage (~3x less than Silk resampler)
 *
 * Precision switch (compile-time):
 * -DLINEAR_RESAMPLER_HIGH_PRECISION=1  // default, best quality
 * -DLINEAR_RESAMPLER_HIGH_PRECISION=0  // lower CPU, slightly lower precision
 */
class LinearResampler {
public:
    LinearResampler();
    ~LinearResampler();

    /**
     * @brief Configure the resampler for input/output sample rates
     * @param input_sample_rate Input sample rate in Hz
     * @param output_sample_rate Output sample rate in Hz
     */
    void Configure(int input_sample_rate, int output_sample_rate);

    /**
     * @brief Process a block of audio samples
     * @param input Input audio samples (mono)
     * @param input_samples Number of input samples
     * @param output Output buffer for resampled audio
     * @return Number of output samples produced
     */
    int Process(const int16_t* input, int input_samples, int16_t* output);

    /**
     * @brief Calculate expected output sample count for given input
     * @param input_samples Number of input samples
     * @return Expected number of output samples
     */
    int GetOutputSamples(int input_samples) const;

    /**
     * @brief Reset the resampler state
     */
    void Reset();

private:
    // Resampler state
    uint64_t resample_phase_q32_;        // Phase accumulator (Q32.32 fixed-point)
    uint64_t resample_step_q32_;         // Phase increment per output sample
    int resample_input_rate_;            // Current input sample rate
    int resample_output_rate_;           // Current output sample rate
    int16_t resample_last_sample_;       // Last sample for cross-block interpolation
    bool resample_has_last_sample_;      // Whether last_sample is valid

    // Prefilter state (for downsampling anti-aliasing)
    int32_t resample_prefilter_y_q15_[3]; // Cascaded IIR states (Q15 fixed-point)
    int32_t resample_prefilter_alpha_q15_; // Filter coefficient (Q15 fixed-point)
    uint8_t resample_prefilter_stages_;  // Number of active IIR stages (1-3)
    bool resample_prefilter_enabled_;    // Whether prefilter is active

    // Temporary buffers (owned by this class)
    std::vector<int16_t> resample_prefilter_buffer_;
};

#endif // LINEAR_RESAMPLER_H_
