#include "ml307_at_modem.h"
#include <esp_log.h>
#include <esp_err.h>
#include <cassert>
#include <sstream>
#include <iomanip>
#include <cstring>
#include <cstdlib>
#include <algorithm>
#include <cmath>
#include "ml307_tcp.h"
#include "ml307_ssl.h"
#include "ml307_udp.h"
#include "ml307_mqtt.h"
#include "ml307_http.h"
#include "web_socket.h"

#define TAG "Ml307AtModem"

namespace {

std::string ArgumentText(const AtArgumentValue& argument) {
    switch (argument.type) {
    case AtArgumentValue::Type::String:
        return argument.string_value;
    case AtArgumentValue::Type::Int:
        return std::to_string(argument.int_value);
    case AtArgumentValue::Type::Double:
        return std::to_string(argument.double_value);
    }
    return {};
}

double ArgumentDouble(const AtArgumentValue& argument) {
    switch (argument.type) {
    case AtArgumentValue::Type::Double:
        return argument.double_value;
    case AtArgumentValue::Type::Int:
        return static_cast<double>(argument.int_value);
    case AtArgumentValue::Type::String:
        return std::strtod(argument.string_value.c_str(), nullptr);
    }
    return 0.0;
}

int ArgumentInt(const AtArgumentValue& argument) {
    switch (argument.type) {
    case AtArgumentValue::Type::Int:
        return argument.int_value;
    case AtArgumentValue::Type::Double:
        return static_cast<int>(argument.double_value);
    case AtArgumentValue::Type::String:
        return std::atoi(argument.string_value.c_str());
    }
    return 0;
}

bool TryArgumentDouble(const AtArgumentValue& argument, double* output) {
    if (output == nullptr) {
        return false;
    }
    if (argument.type == AtArgumentValue::Type::Double) {
        *output = argument.double_value;
        return std::isfinite(*output);
    }
    if (argument.type == AtArgumentValue::Type::Int) {
        *output = static_cast<double>(argument.int_value);
        return true;
    }
    char* end = nullptr;
    const double value = std::strtod(argument.string_value.c_str(), &end);
    if (end == argument.string_value.c_str() || *end != '\0' || !std::isfinite(value)) {
        return false;
    }
    *output = value;
    return true;
}

bool IsSafeAtQuotedValue(const std::string& value) {
    return value.find_first_of("\"\r\n") == std::string::npos;
}

bool ParseCoordinate(const std::string& value, const std::string& hemisphere, double* output) {
    if (value.empty() || hemisphere.empty() || output == nullptr) {
        return false;
    }

    char* end = nullptr;
    const double degrees_minutes = std::strtod(value.c_str(), &end);
    if (end == value.c_str() || *end != '\0' || degrees_minutes < 0.0) {
        return false;
    }
    const int degrees = static_cast<int>(degrees_minutes / 100.0);
    double decimal_degrees = degrees + (degrees_minutes - degrees * 100.0) / 60.0;
    if (hemisphere == "S" || hemisphere == "W") {
        decimal_degrees = -decimal_degrees;
    } else if (hemisphere != "N" && hemisphere != "E") {
        return false;
    }
    *output = decimal_degrees;
    return true;
}

bool ParseMl307Coordinate(const std::string& value, bool latitude, double* output) {
    if (value.size() < 2 || output == nullptr) {
        return false;
    }
    const char hemisphere = value.back();
    if ((latitude && hemisphere != 'N' && hemisphere != 'S') ||
        (!latitude && hemisphere != 'E' && hemisphere != 'W')) {
        return false;
    }
    return ParseCoordinate(value.substr(0, value.size() - 1), std::string(1, hemisphere), output);
}

std::vector<std::string> SplitNmea(const std::string& value) {
    std::vector<std::string> fields;
    size_t start = 0;
    while (start <= value.size()) {
        const size_t end = value.find(',', start);
        fields.emplace_back(value.substr(start, end == std::string::npos ? std::string::npos : end - start));
        if (end == std::string::npos) {
            break;
        }
        start = end + 1;
    }
    return fields;
}

bool CheckNmeaChecksum(const std::string& sentence) {
    const size_t asterisk = sentence.find('*');
    if (asterisk == std::string::npos) {
        return true;
    }
    if (asterisk + 2 >= sentence.size() || sentence.empty() || sentence.front() != '$') {
        return false;
    }
    uint8_t checksum = 0;
    for (size_t i = 1; i < asterisk; ++i) {
        checksum ^= static_cast<uint8_t>(sentence[i]);
    }
    char* end = nullptr;
    const long expected = std::strtol(sentence.substr(asterisk + 1, 2).c_str(), &end, 16);
    return end != nullptr && *end == '\0' && checksum == static_cast<uint8_t>(expected);
}

}  // namespace


Ml307AtModem::Ml307AtModem(std::shared_ptr<AtUart> at_uart, bool is_ml307n)
    : AtModem(at_uart), is_ml307n_(is_ml307n) {
    // Per-packet AT tracing can saturate the console during UDP audio. Keep
    // normal firmware quiet; diagnostic tools can explicitly enable tracing.
    if (is_ml307n_ && EnsureUiccModeDisabled()) {
        ESP_LOGW(TAG, "UICC mode changed; rebooting ML307N to apply it");
        Reboot();

        // MREBOOT can reset the module before it returns a final response.
        vTaskDelay(pdMS_TO_TICKS(3000));
        bool modem_ready = false;
        for (int retry = 0; retry < 10; ++retry) {
            if (at_uart_->SendCommand("AT", 1000)) {
                modem_ready = true;
                break;
            }
            vTaskDelay(pdMS_TO_TICKS(500));
        }
        if (!modem_ready) {
            ESP_LOGW(TAG, "ML307N did not respond after UICC reboot");
        }
    }

    // Reset HTTP instances
    ResetConnections();
    SetSleepMode(false); //关闭睡眠, 防止ml307n在115200以上波特率唤不醒
}

bool Ml307AtModem::EnsureUiccModeDisabled() {
    int uicc_mode = -1;
    bool uicc_mode_received = false;
    auto callback = at_uart_->RegisterUrcCallback(
        [&uicc_mode, &uicc_mode_received](
            const std::string& command,
            const std::vector<AtArgumentValue>& arguments) {
            if (command != "PLATCFG" || arguments.size() < 2 ||
                arguments[0].type != AtArgumentValue::Type::String ||
                arguments[0].string_value != "UICC") {
                return;
            }
            if (arguments[1].type == AtArgumentValue::Type::Int) {
                uicc_mode = arguments[1].int_value;
            } else {
                uicc_mode = std::atoi(arguments[1].string_value.c_str());
            }
            uicc_mode_received = true;
        });

    bool query_ok = at_uart_->SendCommand("AT+PLATCFG=\"UICC\"", 3000);
    at_uart_->UnregisterUrcCallback(callback);
    if (!query_ok || !uicc_mode_received) {
        ESP_LOGW(TAG, "Unable to read ML307N UICC mode");
        return false;
    }
    if (uicc_mode == 0) {
        return false;
    }

    ESP_LOGW(TAG, "ML307N UICC mode is %d; disabling it", uicc_mode);
    if (!at_uart_->SendCommand("AT+PLATCFG=\"UICC\",0", 3000)) {
        ESP_LOGE(TAG, "Failed to disable ML307N UICC mode");
        return false;
    }
    return true;
}

void Ml307AtModem::ResetConnections() {
    at_uart_->SendCommand("AT+MHTTPDEL=0");
    at_uart_->SendCommand("AT+MHTTPDEL=1");
    at_uart_->SendCommand("AT+MHTTPDEL=2");
    at_uart_->SendCommand("AT+MHTTPDEL=3");
}

void Ml307AtModem::HandleUrc(const std::string& command, const std::vector<AtArgumentValue>& arguments) {
    // Handle Common URC
    AtModem::HandleUrc(command, arguments);
    // Handle ML307 URC
    if (command == "MIPCALL" && arguments.size() >= 3) {
        if (arguments[1].int_value == 1) {
            auto ip = arguments[2].string_value;
            ESP_LOGI(TAG, "PDP Context %d IP: %s", arguments[0].int_value, ip.c_str());
            network_ready_ = true;
            xEventGroupSetBits(event_group_handle_, AT_EVENT_NETWORK_READY);
        }
    } else if (command == "MATREADY") {
        if (network_ready_) {
            network_ready_ = false;
            if (on_network_state_changed_) {
                on_network_state_changed_(false);
            }
        }
    } else if (command == "MGNSS" && !arguments.empty()) {
        GnssLocation location = GetGnssLocation();
        location.enabled = ArgumentInt(arguments[0]) == 1;
        PublishGnssLocation(location);
    } else if (command == "MGNSSURC" && arguments.size() >= 2 &&
               ArgumentText(arguments[0]) == "state") {
        GnssLocation location = GetGnssLocation();
        location.enabled = ArgumentInt(arguments[1]) == 1;
        PublishGnssLocation(location);
    } else if (command == "MGNSSLOC") {
        UpdateGnssFromLocation(arguments);
    } else if (command == "MGNSSCFG" && arguments.size() >= 2 &&
               ArgumentText(arguments[0]) == "nmea/mask") {
        std::lock_guard<std::mutex> lock(gnss_mutex_);
        saved_nmea_mask_ = ArgumentInt(arguments[1]);
    } else if (command == "MLBSLOC") {
        UpdateLbsLocation(arguments);
    } else if (command == "RAW_LINE" && !arguments.empty()) {
        const std::string line = ArgumentText(arguments[0]);
        if (!line.empty() && line.front() == '$') {
            UpdateGnssFromNmea(line);
        }
    }
}

bool Ml307AtModem::StartGnss() {
    if (!at_uart_->SendCommand("AT+MGNSS=1", 5000)) {
        ESP_LOGE(TAG, "Failed to enable GNSS");
        return false;
    }
    if (!at_uart_->SendCommand("AT+MGNSSLOC=1", 5000)) {
        ESP_LOGE(TAG, "Failed to enable GNSS location reporting");
        return false;
    }

    GnssLocation location = GetGnssLocation();
    location.enabled = true;
    PublishGnssLocation(location);
    RefreshGnssLocation();
    return true;
}

bool Ml307AtModem::StopGnss() {
    StopGnssMonitoring();
    if (!at_uart_->SendCommand("AT+MGNSS=0", 5000)) {
        ESP_LOGE(TAG, "Failed to disable GNSS");
        return false;
    }
    GnssLocation location = GetGnssLocation();
    location.enabled = false;
    location.has_fix = false;
    PublishGnssLocation(location);
    return true;
}

bool Ml307AtModem::StartGnssMonitoring() {
    {
        std::lock_guard<std::mutex> lock(gnss_mutex_);
        if (gnss_monitoring_) {
            return true;
        }
        saved_nmea_mask_ = -1;
    }
    if (!at_uart_->SendCommand("AT+MGNSSCFG=\"nmea/mask\"", 5000)) {
        ESP_LOGE(TAG, "Failed to read GNSS NMEA mask");
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(gnss_mutex_);
        if (saved_nmea_mask_ < 0) {
            ESP_LOGE(TAG, "GNSS NMEA mask was not returned by the module");
            return false;
        }
    }
    if (!at_uart_->SendCommand("AT+MGNSSCFG=\"nmea/mask\",63", 5000)) {
        ESP_LOGE(TAG, "Failed to enable GNSS NMEA monitoring");
        return false;
    }
    std::lock_guard<std::mutex> lock(gnss_mutex_);
    gnss_monitoring_ = true;
    return true;
}

bool Ml307AtModem::StopGnssMonitoring() {
    int nmea_mask = 0;
    {
        std::lock_guard<std::mutex> lock(gnss_mutex_);
        if (!gnss_monitoring_) {
            return true;
        }
        nmea_mask = saved_nmea_mask_;
    }
    if (!at_uart_->SendCommand("AT+MGNSSCFG=\"nmea/mask\"," + std::to_string(nmea_mask), 5000)) {
        ESP_LOGW(TAG, "Failed to restore GNSS NMEA mask");
        return false;
    }
    std::lock_guard<std::mutex> lock(gnss_mutex_);
    gnss_monitoring_ = false;
    saved_nmea_mask_ = -1;
    return true;
}

bool Ml307AtModem::ProbeGnssSupport() {
    return at_uart_->SendCommand("AT+MGNSS?", 3000);
}

bool Ml307AtModem::RefreshGnssLocation() {
    return at_uart_->SendCommand("AT+MGNSSLOC", 5000);
}

GnssLocation Ml307AtModem::GetGnssLocation() const {
    std::lock_guard<std::mutex> lock(gnss_mutex_);
    return gnss_location_;
}

bool Ml307AtModem::ConfigureLbs(LbsMethod method, const std::string& api_key,
                                const std::string& sign_key, bool sign_enabled,
                                bool use_nearby_cells) {
    if (method != LbsMethod::AmapV1 && method != LbsMethod::AmapV2 &&
        method != LbsMethod::OneOs) {
        ESP_LOGE(TAG, "Unsupported LBS method: %d", static_cast<int>(method));
        return false;
    }
    if (is_ml307n_ && method != LbsMethod::OneOs) {
        ESP_LOGE(TAG, "ML307N supports OneOS LBS only; Amap is unavailable");
        return false;
    }
    if ((method == LbsMethod::AmapV1 || method == LbsMethod::AmapV2) && api_key.empty()) {
        ESP_LOGE(TAG, "Amap LBS requires an API key");
        return false;
    }
    if (!IsSafeAtQuotedValue(api_key) || !IsSafeAtQuotedValue(sign_key)) {
        ESP_LOGE(TAG, "LBS credential contains an unsupported character");
        return false;
    }
    if (method == LbsMethod::OneOs && (!sign_key.empty() || sign_enabled)) {
        ESP_LOGE(TAG, "OneOS LBS does not support Amap signature settings");
        return false;
    }

    // OneOS normally uses the modem's built-in credentials. Configuration
    // commands may be unsupported on a firmware variant, so continue and let
    // AT+MLBSLOC determine whether the service is available.
    if (!at_uart_->SendCommand("AT+MPSRAT=\"LTE\"", 5000)) {
        ESP_LOGW(TAG, "Could not switch to LTE for LBS; continuing");
    }
    if (!at_uart_->SendCommand("AT+MLBSCFG=\"method\"," +
                               std::to_string(static_cast<int>(method)), 5000)) {
        ESP_LOGW(TAG, "Could not configure LBS method; continuing");
    }
    if (method == LbsMethod::AmapV1 || method == LbsMethod::AmapV2) {
        if (!at_uart_->SendCommand("AT+MLBSCFG=\"apikey\",\"" + api_key + "\"", 5000)) {
            ESP_LOGW(TAG, "Could not configure Amap API key; continuing");
        }
    } else if (!api_key.empty() &&
               !at_uart_->SendCommand("AT+MLBSCFG=\"pid\",\"" + api_key + "\"", 5000)) {
        ESP_LOGW(TAG, "Could not configure OneOS PID; continuing");
    }
    if (!sign_key.empty() &&
        !at_uart_->SendCommand("AT+MLBSCFG=\"signkey\",\"" + sign_key + "\"", 5000)) {
        ESP_LOGW(TAG, "Could not configure Amap signature key; continuing");
    }
    if ((method == LbsMethod::AmapV1 || method == LbsMethod::AmapV2) &&
        !at_uart_->SendCommand("AT+MLBSCFG=\"signen\"," +
                               std::to_string(sign_enabled ? 1 : 0), 5000)) {
        ESP_LOGW(TAG, "Could not configure Amap signature mode; continuing");
    }
    if (!at_uart_->SendCommand("AT+MLBSCFG=\"nearbtsen\"," +
                               std::to_string(use_nearby_cells ? 1 : 0), 5000)) {
        ESP_LOGW(TAG, "Could not configure nearby-cell LBS; continuing");
    }

    std::lock_guard<std::mutex> lock(lbs_mutex_);
    lbs_location_.supported = true;
    lbs_location_.method = method;
    lbs_configured_ = true;
    return true;
}

bool Ml307AtModem::RefreshLbsLocation() {
    bool configured = false;
    {
        std::lock_guard<std::mutex> lock(lbs_mutex_);
        configured = lbs_configured_;
    }
    if (configured) {
        return at_uart_->SendCommand("AT+MLBSLOC", 30000);
    }
    // ML307N defaults to OneOS and the built-in PID does not need provisioning.
    if (is_ml307n_ && !ConfigureLbs(LbsMethod::OneOs)) {
        return false;
    }
    return at_uart_->SendCommand("AT+MLBSLOC", 30000);
}

LbsLocation Ml307AtModem::GetLbsLocation() const {
    std::lock_guard<std::mutex> lock(lbs_mutex_);
    return lbs_location_;
}

void Ml307AtModem::UpdateLbsLocation(const std::vector<AtArgumentValue>& arguments) {
    if (arguments.empty()) {
        return;
    }
    LbsLocation location = GetLbsLocation();
    location.supported = true;
    location.status = ArgumentInt(arguments[0]);
    double longitude = 0.0;
    double latitude = 0.0;
    location.has_fix = location.status == 100 && arguments.size() >= 3 &&
                       TryArgumentDouble(arguments[1], &longitude) &&
                       TryArgumentDouble(arguments[2], &latitude) &&
                       longitude >= -180.0 && longitude <= 180.0 &&
                       latitude >= -90.0 && latitude <= 90.0;
    if (location.has_fix) {
        // MLBSLOC returns longitude first, then latitude.
        location.longitude = longitude;
        location.latitude = latitude;
        location.radius_m = arguments.size() >= 4 ? ArgumentInt(arguments[3]) : 0;
        location.description = arguments.size() >= 5 ? ArgumentText(arguments[4]) : "";
    } else {
        location.radius_m = 0;
        location.description.clear();
    }
    ++location.update_count;
    std::lock_guard<std::mutex> lock(lbs_mutex_);
    lbs_location_ = std::move(location);
}

void Ml307AtModem::PublishGnssLocation(const GnssLocation& location) {
    std::lock_guard<std::mutex> lock(gnss_mutex_);
    gnss_location_ = location;
    ++gnss_location_.update_count;
}

void Ml307AtModem::UpdateGnssFromLocation(const std::vector<AtArgumentValue>& arguments) {
    if (arguments.size() < 12) {
        ESP_LOGW(TAG, "Unexpected +MGNSSLOC field count: %u", static_cast<unsigned>(arguments.size()));
        return;
    }

    GnssLocation location = GetGnssLocation();
    location.utc_time = ArgumentText(arguments[0]);
    location.hdop = ArgumentDouble(arguments[3]);
    location.altitude_m = ArgumentDouble(arguments[4]);
    location.fix_type = ArgumentInt(arguments[5]);
    location.course_deg = ArgumentDouble(arguments[6]);
    location.speed_kmh = ArgumentDouble(arguments[7]);
    location.speed_knots = ArgumentDouble(arguments[8]);
    location.utc_date = ArgumentText(arguments[9]);
    location.satellites = ArgumentInt(arguments[10]);
    location.differential_type = ArgumentInt(arguments[11]);

    double latitude = 0.0;
    double longitude = 0.0;
    const bool valid_coordinates = ParseMl307Coordinate(ArgumentText(arguments[1]), true, &latitude) &&
                                   ParseMl307Coordinate(ArgumentText(arguments[2]), false, &longitude);
    if (valid_coordinates) {
        location.latitude = latitude;
        location.longitude = longitude;
    }
    location.has_fix = valid_coordinates && location.satellites > 0 && location.fix_type > 1;
    PublishGnssLocation(location);
}

void Ml307AtModem::UpdateGnssFromNmea(const std::string& sentence) {
    if (!CheckNmeaChecksum(sentence)) {
        ESP_LOGW(TAG, "Discarding NMEA sentence with invalid checksum");
        return;
    }

    const size_t asterisk = sentence.find('*');
    const std::string body = sentence.substr(1, asterisk == std::string::npos ? std::string::npos : asterisk - 1);
    const std::vector<std::string> fields = SplitNmea(body);
    if (fields.empty() || fields[0].size() < 3) {
        return;
    }

    GnssLocation location = GetGnssLocation();
    location.last_nmea = sentence.substr(0, std::min<size_t>(sentence.size(), 127));
    const std::string sentence_type = fields[0].substr(fields[0].size() - 3);

    if (sentence_type == "RMC" && fields.size() >= 10) {
        location.utc_time = fields[1];
        location.utc_date = fields[9];
        location.has_fix = fields[2] == "A";
        double latitude = 0.0;
        double longitude = 0.0;
        if (location.has_fix && ParseCoordinate(fields[3], fields[4], &latitude) &&
            ParseCoordinate(fields[5], fields[6], &longitude)) {
            location.latitude = latitude;
            location.longitude = longitude;
        } else {
            location.has_fix = false;
        }
        location.speed_kmh = std::strtod(fields[7].c_str(), nullptr) * 1.852;
        location.course_deg = std::strtod(fields[8].c_str(), nullptr);
    } else if (sentence_type == "GGA" && fields.size() >= 10) {
        location.utc_time = fields[1];
        location.satellites = std::atoi(fields[7].c_str());
        location.hdop = std::strtod(fields[8].c_str(), nullptr);
        location.altitude_m = std::strtod(fields[9].c_str(), nullptr);
        double latitude = 0.0;
        double longitude = 0.0;
        if (std::atoi(fields[6].c_str()) > 0 &&
            ParseCoordinate(fields[2], fields[3], &latitude) &&
            ParseCoordinate(fields[4], fields[5], &longitude)) {
            location.latitude = latitude;
            location.longitude = longitude;
            location.has_fix = true;
        } else {
            location.has_fix = false;
        }
    } else if (sentence_type == "GSA" && fields.size() >= 4) {
        location.fix_type = std::atoi(fields[2].c_str());
        if (fields.size() >= 3) {
            location.pdop = std::strtod(fields[fields.size() - 3].c_str(), nullptr);
            location.hdop = std::strtod(fields[fields.size() - 2].c_str(), nullptr);
            location.vdop = std::strtod(fields[fields.size() - 1].c_str(), nullptr);
        }
    } else if (sentence_type == "GSV" && fields.size() >= 4) {
        location.visible_satellites = std::atoi(fields[3].c_str());
    }

    PublishGnssLocation(location);
}

void Ml307AtModem::Reboot() {
    at_uart_->SendCommand("AT+MREBOOT=0");
}

bool Ml307AtModem::SetSleepMode(bool enable, int delay_seconds) {
    if (enable) {
        if (delay_seconds > 0) {
            at_uart_->SendCommand("AT+MLPMCFG=\"delaysleep\"," + std::to_string(delay_seconds));
        }
        return at_uart_->SendCommand("AT+MLPMCFG=\"sleepmode\",2,0");
    } else {
        // return at_uart_->SendCommand("AT+MLPMCFG=\"sleepmode\",0,0");
        return at_uart_->SendCommand("AT+MLPMCFG=\"sleepmode\",0,1"); //这样会存nv
    }
}

NetworkStatus Ml307AtModem::WaitForNetworkReady(int timeout_ms) {
    NetworkStatus status = AtModem::WaitForNetworkReady(timeout_ms);
    if (status == NetworkStatus::Ready) {
        // Wait for IP address, maximum total wait time is 4270ms
        int delay_ms = 10;
        for (int i = 0; i < 10; i++) {
            at_uart_->SendCommand("AT+MIPCALL?");
            auto bits = xEventGroupWaitBits(event_group_handle_, AT_EVENT_NETWORK_READY, pdFALSE, pdTRUE, pdMS_TO_TICKS(delay_ms));
            if (bits & AT_EVENT_NETWORK_READY) {
                return NetworkStatus::Ready;
            }
            delay_ms = std::min(delay_ms * 2, 1000);
        }
        ESP_LOGE(TAG, "Network ready but no IP address");
    }
    return status;
}

std::unique_ptr<Http> Ml307AtModem::CreateHttp(int connect_id) {
    return std::make_unique<Ml307Http>(at_uart_);
}

std::unique_ptr<Tcp> Ml307AtModem::CreateTcp(int connect_id) {
    assert(connect_id >= 0);
    return std::make_unique<Ml307Tcp>(at_uart_, connect_id);
}

std::unique_ptr<Tcp> Ml307AtModem::CreateSsl(int connect_id) {
    assert(connect_id >= 0);
    return std::make_unique<Ml307Ssl>(at_uart_, connect_id);
}

std::unique_ptr<Udp> Ml307AtModem::CreateUdp(int connect_id) {
    assert(connect_id >= 0);
    return std::make_unique<Ml307Udp>(at_uart_, connect_id);
}

std::unique_ptr<Mqtt> Ml307AtModem::CreateMqtt(int connect_id) {
    assert(connect_id >= 0);
    return std::make_unique<Ml307Mqtt>(at_uart_, connect_id, is_ml307n_);
}

std::unique_ptr<WebSocket> Ml307AtModem::CreateWebSocket(int connect_id) {
    assert(connect_id >= 0);
    return std::make_unique<WebSocket>(this, connect_id);
}
