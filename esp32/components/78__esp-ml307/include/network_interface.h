#ifndef NETWORK_INTERFACE_H
#define NETWORK_INTERFACE_H

#include <memory>
#include <cstdint>
#include <string>
#include "http.h"
#include "tcp.h"
#include "udp.h"
#include "mqtt.h"
#include "web_socket.h"

struct GnssLocation {
    bool enabled = false;
    bool has_fix = false;
    int fix_type = 0;
    int satellites = 0;
    int visible_satellites = 0;
    int differential_type = 0;
    double latitude = 0.0;
    double longitude = 0.0;
    double altitude_m = 0.0;
    double speed_kmh = 0.0;
    double speed_knots = 0.0;
    double course_deg = 0.0;
    double hdop = 0.0;
    double vdop = 0.0;
    double pdop = 0.0;
    std::string utc_time;
    std::string utc_date;
    std::string last_nmea;
    uint32_t update_count = 0;
};

enum class LbsMethod : int {
    AmapV1 = 10,
    AmapV2 = 11,
    OneOs = 40,
};

struct LbsLocation {
    bool supported = false;
    bool has_fix = false;
    LbsMethod method = LbsMethod::OneOs;
    int status = 0;
    double latitude = 0.0;
    double longitude = 0.0;
    int radius_m = 0;
    std::string description;
    uint32_t update_count = 0;
};

class NetworkInterface {
public:
    virtual ~NetworkInterface() = default;

    // 连接创建接口（纯虚函数，由子类实现）
    virtual std::unique_ptr<Http> CreateHttp(int connect_id = -1) = 0;
    virtual std::unique_ptr<Tcp> CreateTcp(int connect_id = -1) = 0;
    virtual std::unique_ptr<Tcp> CreateSsl(int connect_id = -1) = 0;
    virtual std::unique_ptr<Udp> CreateUdp(int connect_id = -1) = 0;
    virtual std::unique_ptr<Mqtt> CreateMqtt(int connect_id = -1) = 0;
    virtual std::unique_ptr<WebSocket> CreateWebSocket(int connect_id = -1) = 0;

    // GNSS is optional. Network implementations that do not expose a GNSS
    // receiver keep these defaults.
    virtual bool StartGnss() { return false; }
    virtual bool StopGnss() { return false; }
    virtual bool StartGnssMonitoring() { return false; }
    virtual bool StopGnssMonitoring() { return false; }
    // Queries receiver support without enabling GNSS.
    virtual bool ProbeGnssSupport() { return false; }
    virtual bool RefreshGnssLocation() { return false; }
    virtual GnssLocation GetGnssLocation() const { return {}; }

    // provider_key is an Amap API key for methods 10/11 and an optional OneOS PID for method 40.
    virtual bool ConfigureLbs(LbsMethod method, const std::string& provider_key = {},
                              const std::string& sign_key = {}, bool sign_enabled = false,
                              bool use_nearby_cells = true) { return false; }
    virtual bool RefreshLbsLocation() { return false; }
    virtual LbsLocation GetLbsLocation() const { return {}; }
};

#endif // NETWORK_INTERFACE_H
