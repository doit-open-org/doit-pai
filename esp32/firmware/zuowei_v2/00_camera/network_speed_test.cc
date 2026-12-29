#include "network_speed_test.h"

#include "board.h"

#include <esp_log.h>
#include <esp_timer.h>

#include <vector>

namespace {

constexpr const char* TAG = "NetworkSpeedTest";

uint32_t BytesPerSecond(size_t bytes, int64_t duration_us) {
    if (duration_us <= 0) {
        return 0;
    }
    return static_cast<uint32_t>((bytes * 1000000ULL) / static_cast<uint64_t>(duration_us));
}

}  // namespace

NetworkSpeedTestResult NetworkSpeedTest::Run(const std::string& url,
    uint32_t max_duration_ms,
    size_t read_buffer_size,
    int connect_id,
    ProgressCallback progress_callback) {
    NetworkSpeedTestResult result;
    if (url.empty()) {
        result.error_message = "测速地址为空";
        return result;
    }

    auto network = Board::GetInstance().GetNetwork();
    if (network == nullptr) {
        result.error_message = "网络接口不可用";
        return result;
    }

    auto http = network->CreateHttp(connect_id);
    if (!http) {
        result.error_message = "创建 HTTP 客户端失败";
        return result;
    }

    http->SetTimeout(15000);
    if (!http->Open("GET", url)) {
        result.error_message = "打开测速连接失败";
        return result;
    }

    int status_code = http->GetStatusCode();
    if (status_code != 200) {
        result.error_message = "测速 HTTP 状态码异常: " + std::to_string(status_code);
        http->Close();
        return result;
    }

    result.content_length = http->GetBodyLength();

    std::vector<char> buffer(read_buffer_size);
    int64_t start_us = esp_timer_get_time();
    int64_t last_report_us = start_us;
    size_t recent_bytes = 0;

    while (true) {
        int ret = http->Read(buffer.data(), buffer.size());
        int64_t now_us = esp_timer_get_time();

        if (ret < 0) {
            result.error_message = "测速读取失败";
            http->Close();
            return result;
        }

        if (ret > 0) {
            result.total_bytes += static_cast<size_t>(ret);
            recent_bytes += static_cast<size_t>(ret);
        }

        if (now_us - last_report_us >= 1000000 || ret == 0) {
            uint32_t instant_bps = BytesPerSecond(recent_bytes, now_us - last_report_us);
            if (instant_bps > result.peak_bytes_per_sec) {
                result.peak_bytes_per_sec = instant_bps;
            }

            if (progress_callback) {
                progress_callback(NetworkSpeedTestProgress{
                    .total_bytes = result.total_bytes,
                    .content_length = result.content_length,
                    .elapsed_ms = static_cast<uint32_t>((now_us - start_us) / 1000),
                    .instant_bytes_per_sec = instant_bps,
                });
            }

            recent_bytes = 0;
            last_report_us = now_us;
        }

        if (ret == 0) {
            break;
        }

        if (max_duration_ms > 0 && (now_us - start_us) / 1000 >= max_duration_ms) {
            result.timed_out = true;
            break;
        }
    }

    http->Close();

    result.elapsed_ms = static_cast<uint32_t>((esp_timer_get_time() - start_us) / 1000);
    result.average_bytes_per_sec = BytesPerSecond(result.total_bytes, static_cast<int64_t>(result.elapsed_ms) * 1000);
    result.success = result.total_bytes > 0;

    ESP_LOGI(TAG, "Speed test finished: total=%u bytes, elapsed=%u ms, avg=%u B/s, peak=%u B/s, timed_out=%s",
        static_cast<unsigned>(result.total_bytes), result.elapsed_ms,
        result.average_bytes_per_sec, result.peak_bytes_per_sec,
        result.timed_out ? "true" : "false");
    return result;
}
