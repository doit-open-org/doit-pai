#ifndef _ML307_AT_MODEM_H_
#define _ML307_AT_MODEM_H_

#include "at_modem.h"
#include "tcp.h"
#include "udp.h"
#include "http.h"
#include "mqtt.h"
#include "web_socket.h"

class Ml307AtModem : public AtModem {
public:
    Ml307AtModem(std::shared_ptr<AtUart> at_uart, bool is_ml307n = false);
    ~Ml307AtModem() override = default;

    void Reboot() override;
    bool SetSleepMode(bool enable, int delay_seconds=0) override;
    NetworkStatus WaitForNetworkReady(int timeout_ms=-1) override;
    bool StartGnss() override;
    bool StopGnss() override;
    bool StartGnssMonitoring() override;
    bool StopGnssMonitoring() override;
    bool ProbeGnssSupport() override;
    bool RefreshGnssLocation() override;
    GnssLocation GetGnssLocation() const override;
    bool ConfigureLbs(LbsMethod method, const std::string& api_key = {},
                      const std::string& sign_key = {}, bool sign_enabled = false,
                      bool use_nearby_cells = true) override;
    bool RefreshLbsLocation() override;
    LbsLocation GetLbsLocation() const override;

    // 实现基类的纯虚函数
    std::unique_ptr<Http> CreateHttp(int connect_id) override;
    std::unique_ptr<Tcp> CreateTcp(int connect_id) override;
    std::unique_ptr<Tcp> CreateSsl(int connect_id) override;
    std::unique_ptr<Udp> CreateUdp(int connect_id) override;
    std::unique_ptr<Mqtt> CreateMqtt(int connect_id) override;
    std::unique_ptr<WebSocket> CreateWebSocket(int connect_id) override;

protected:
    void HandleUrc(const std::string& command, const std::vector<AtArgumentValue>& arguments) override;
    void ResetConnections();
    bool EnsureUiccModeDisabled();

private:
    void UpdateGnssFromLocation(const std::vector<AtArgumentValue>& arguments);
    void UpdateGnssFromNmea(const std::string& sentence);
    void PublishGnssLocation(const GnssLocation& location);
    void UpdateLbsLocation(const std::vector<AtArgumentValue>& arguments);

    bool is_ml307n_;
    mutable std::mutex gnss_mutex_;
    GnssLocation gnss_location_;
    bool gnss_monitoring_ = false;
    int saved_nmea_mask_ = -1;
    mutable std::mutex lbs_mutex_;
    LbsLocation lbs_location_;
    bool lbs_configured_ = false;
};


#endif // _ML307_AT_MODEM_H_
