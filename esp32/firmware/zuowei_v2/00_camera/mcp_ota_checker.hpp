// mcp_ota_checker.hpp
#include "application.h"
#include "esp_log.h"
#include "mcp_server.h"

#define TAG "McpOtaChecker"

class McpOtaChecker {
public:
  McpOtaChecker() {}

  ~McpOtaChecker() {}

  static McpOtaChecker *GetInstance() {
    static McpOtaChecker instance;
    return &instance;
  }

  void Init() {
    McpServer::GetInstance().AddTool(
        "ota.manage",
        "Manage OTA operations. Use action='check' to compare versions, action='upgrade' to perform OTA update.",
        PropertyList({Property("action", kPropertyTypeString)}),
        [](const PropertyList &properties) -> ReturnValue {
          auto action = properties["action"].value<std::string>();
          auto ota = Application::GetInstance().GetCustomOta();

          if (action == "check") {
            ota.CheckVersion();
            return "{\"current_version\": \"" + ota.GetCurrentVersion() +
                   "\", \"new_version\": \"" + ota.GetFirmwareVersion() + "\"}";
          } else if (action == "upgrade") {
            Application::GetInstance().StartCheckNewVersionForCustom();
            return "{\"is_start_upgrade\":true}";
          }
          return "{\"error\":\"invalid_action\"}";
        });
  }
};