#ifndef SIMPLE_RESAMPLER_H_
#define SIMPLE_RESAMPLER_H_

#include <cstdint>

/**
 * @brief Simple resampler wrapper using ESP Audio Effects API
 *
 * This class wraps the esp_ae_rate_cvt functions from the esp_audio_effects
 * component to provide a simple interface for audio resampling.
 *
 * Features:
 * - Uses ESP's optimized rate conversion algorithm
 * - Supports various sample rates (integer multiples of 4000 or 11025)
 * - Configurable complexity (1-3) for quality/performance tradeoff
 * - Supports 16, 24, and 32-bit samples
 * - Supports mono and stereo
 */
class SimpleResampler {
public:
    SimpleResampler();
    ~SimpleResampler();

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

    /**
     * @brief Set the number of audio channels (default: 1 for mono)
     * @param channel Number of channels (1=mono, 2=stereo)
     */
    void SetChannel(uint8_t channel) { channel_ = channel; }

    /**
     * @brief Set bits per sample (default: 16)
     * @param bits Bits per sample (16, 24, or 32)
     */
    void SetBitsPerSample(uint8_t bits) { bits_per_sample_ = bits; }

    /**
     * @brief Set resampling complexity (default: 2)
     * @param complexity Complexity level (1=lowest/fastest, 3=highest/slowest)
     */
    void SetComplexity(uint8_t complexity) { complexity_ = complexity; }

private:
    void* rate_cvt_handle_;       // The audio effects rate cvt handle
    int input_sample_rate_;       // Current input sample rate
    int output_sample_rate_;      // Current output sample rate
    uint8_t channel_;             // Number of audio channels (1=mono, 2=stereo)
    uint8_t bits_per_sample_;     // Bits per sample (16, 24, 32)
    uint8_t complexity_;          // Resampling complexity (1-3)
};

#endif // SIMPLE_RESAMPLER_H_
