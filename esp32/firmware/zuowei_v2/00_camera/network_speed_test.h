#ifndef NETWORK_SPEED_TEST_H
#define NETWORK_SPEED_TEST_H

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

struct NetworkSpeedTestProgress {
    size_t total_bytes = 0;
    size_t content_length = 0;
    uint32_t elapsed_ms = 0;
    uint32_t instant_bytes_per_sec = 0;
};

struct NetworkSpeedTestResult {
    bool success = false;
    bool timed_out = false;
    size_t total_bytes = 0;
    size_t content_length = 0;
    uint32_t elapsed_ms = 0;
    uint32_t average_bytes_per_sec = 0;
    uint32_t peak_bytes_per_sec = 0;
    std::string error_message;
};

class NetworkSpeedTest {
public:
    using ProgressCallback = std::function<void(const NetworkSpeedTestProgress&)>;

    static NetworkSpeedTestResult Run(const std::string& url,
        uint32_t max_duration_ms = 10000,
        size_t read_buffer_size = 8192,
        int connect_id = 2,
        ProgressCallback progress_callback = nullptr);
};

#endif // NETWORK_SPEED_TEST_H
