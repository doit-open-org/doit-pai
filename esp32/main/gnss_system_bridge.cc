#include "sdkconfig.h"

#ifdef CONFIG_USE_EXTERNAL_APP

#include "app/system.h"

#include <at_modem.h>
#include "board.h"

#include <cstring>

namespace {

void CopyString(char* destination, size_t destination_size, const std::string& source) {
    if (destination_size == 0) {
        return;
    }
    std::strncpy(destination, source.c_str(), destination_size - 1);
    destination[destination_size - 1] = '\0';
}

void CopyGnssStatus(const GnssLocation& location, gnss_status_t* status) {
    std::memset(status, 0, sizeof(*status));
    status->supported = true;
    status->enabled = location.enabled;
    status->has_fix = location.has_fix;
    status->fix_type = location.fix_type;
    status->satellites = location.satellites;
    status->visible_satellites = location.visible_satellites;
    status->differential_type = location.differential_type;
    status->latitude = location.latitude;
    status->longitude = location.longitude;
    status->altitude_m = location.altitude_m;
    status->speed_kmh = location.speed_kmh;
    status->speed_knots = location.speed_knots;
    status->course_deg = location.course_deg;
    status->hdop = location.hdop;
    status->vdop = location.vdop;
    status->pdop = location.pdop;
    status->update_count = location.update_count;
    CopyString(status->utc_time, sizeof(status->utc_time), location.utc_time);
    CopyString(status->utc_date, sizeof(status->utc_date), location.utc_date);
    CopyString(status->last_nmea, sizeof(status->last_nmea), location.last_nmea);
}

NetworkInterface* GetNetwork() {
    return Board::GetInstance().GetNetwork();
}

}  // namespace

extern "C" bool system_gnss_start(void) {
    NetworkInterface* network = GetNetwork();
    return network != nullptr && network->StartGnss();
}

extern "C" bool system_gnss_stop(void) {
    NetworkInterface* network = GetNetwork();
    return network != nullptr && network->StopGnss();
}

extern "C" bool system_gnss_monitor_start(void) {
    NetworkInterface* network = GetNetwork();
    return network != nullptr && network->StartGnssMonitoring();
}

extern "C" bool system_gnss_monitor_stop(void) {
    NetworkInterface* network = GetNetwork();
    return network != nullptr && network->StopGnssMonitoring();
}

extern "C" bool system_gnss_is_supported(void) {
    NetworkInterface* network = GetNetwork();
    return network != nullptr && network->ProbeGnssSupport();
}

extern "C" bool system_gnss_refresh(void) {
    NetworkInterface* network = GetNetwork();
    return network != nullptr && network->RefreshGnssLocation();
}

extern "C" bool system_gnss_get_status(gnss_status_t* status) {
    if (status == nullptr) {
        return false;
    }
    NetworkInterface* network = GetNetwork();
    if (network == nullptr) {
        std::memset(status, 0, sizeof(*status));
        return false;
    }
    CopyGnssStatus(network->GetGnssLocation(), status);
    return status->supported;
}

extern "C" bool system_lbs_configure(int method, const char* api_key,
                                      const char* sign_key, bool sign_enabled,
                                      bool use_nearby_cells) {
    NetworkInterface* network = GetNetwork();
    if (network == nullptr) {
        return false;
    }
    return network->ConfigureLbs(static_cast<LbsMethod>(method),
                                 api_key != nullptr ? api_key : "",
                                 sign_key != nullptr ? sign_key : "", sign_enabled,
                                 use_nearby_cells);
}

extern "C" bool system_lbs_refresh(void) {
    NetworkInterface* network = GetNetwork();
    return network != nullptr && network->RefreshLbsLocation();
}

extern "C" bool system_lbs_get_status(lbs_status_t* status) {
    if (status == nullptr) {
        return false;
    }
    std::memset(status, 0, sizeof(*status));
    NetworkInterface* network = GetNetwork();
    if (network == nullptr) {
        return false;
    }
    const LbsLocation location = network->GetLbsLocation();
    status->supported = location.supported;
    status->has_fix = location.has_fix;
    status->method = static_cast<int>(location.method);
    status->status = location.status;
    status->latitude = location.latitude;
    status->longitude = location.longitude;
    status->radius_m = location.radius_m;
    status->update_count = location.update_count;
    CopyString(status->description, sizeof(status->description), location.description);
    return status->supported;
}

#endif  // CONFIG_USE_EXTERNAL_APP
