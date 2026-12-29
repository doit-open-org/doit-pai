// talk.h
#include "board.h"
#include "application.h"
#include "assets/lang_config.h"
#include "mcp_server.h"
#include "esp_log.h"
#include "settings.h"

#define TAG "AbortModeController"

class AbortModeController {
private:
    // bool press_to_talk_enabled_ = false;
    bool realtime_abort_enabled_ = false;

public:
    AbortModeController() {}
    
    ~AbortModeController() {}
    
    static AbortModeController& GetInstance() {
        static AbortModeController instance;
        return instance;
    }
    
    void InitializeMcp() {
        Settings settings("vendor");
        // press_to_talk_enabled_ = settings.GetInt("press_to_talk", 0) != 0;
#ifdef CONFIG_DEVICE_AEC_DEFAULT_OFF
        realtime_abort_enabled_ = settings.GetInt("realtime_abort", 0) != 0;
#else
        realtime_abort_enabled_ = settings.GetInt("realtime_abort", 1) != 0;
#endif

        auto &app = Application::GetInstance();
        app.SetAecMode(realtime_abort_enabled_ ? kAecOnDeviceSide : kAecOff, false);
        
        // // 添加设置按钮模式的方法
        // McpServer::GetInstance().AddTool(
        //     "self.talk.set_button_mode",
        //     "Switch between press to talk mode (长按说话) and click to talk mode (单击说话). Parameters: mode (press_to_talk or click_to_talk)",
        //     PropertyList({Property("mode", kPropertyTypeString)}),
        //     [this](const PropertyList& properties) -> ReturnValue {
        //         std::string mode = properties["mode"].value<std::string>();
        //         ESP_LOGI(TAG, "Set Button Mode %s", mode.c_str());
        //         if (mode == "press_to_talk") {
        //             SetPressToAbortModeControllerEnabled(true);
        //         } else if (mode == "click_to_talk") {
        //             SetPressToAbortModeControllerEnabled(false);
        //         }
        //         return true;
        //     });
            
        McpServer::GetInstance().AddTool(
            "self.talk.manage",
            "对话打断模式管理工具。控制实时打断或唤醒词打断模式。\n\n"
            "参数 action（必填）：\n"
            "- 'set'：设置打断模式（需要 mode 参数）\n"
            "- 'get'：获取当前打断模式\n\n"
            "可选参数 mode：当 action='set' 时必填\n"
            "- 'wakeword_abort'：唤醒词打断模式（说完话再识别）\n"
            "- 'realtime_abort'：实时打断模式（随时打断）\n\n"
            "使用场景：\n"
            "- 用户说切换到实时打断、开启实时打断 → action='set', mode='realtime_abort'\n"
            "- 用户说切换到唤醒词打断、使用唤醒词模式 → action='set', mode='wakeword_abort'\n"
            "- 用户问当前是什么模式、打断模式是什么 → action='get'",
            PropertyList({
                Property("action", kPropertyTypeString),
                Property("mode", kPropertyTypeString, std::string(""))
            }),
            [this](const PropertyList& properties) -> ReturnValue {
                auto action = properties["action"].value<std::string>();

                if (action == "set") {
                    std::string mode = properties["mode"].value<std::string>();
                    ESP_LOGI(TAG, "Set Abort Mode %s", mode.c_str());
                    if (mode == "wakeword_abort") {
                        SetRealtimeChatEnable(false);
                    } else if (mode == "realtime_abort") {
                        SetRealtimeChatEnable(true);
                    } else {
                        return "{\"success\":false,\"message\":\"无效的mode参数，必须是：wakeword_abort 或 realtime_abort\"}";
                    }
                    return "{\"success\":true,\"action\":\"set\",\"mode\":\"" + mode + "\"}";

                } else if (action == "get") {
                    std::string mode = realtime_abort_enabled_ ? "realtime_abort" : "wakeword_abort";
                    return "{\"success\":true,\"action\":\"get\",\"mode\":\"" + mode + "\"}";

                } else {
                    return "{\"success\":false,\"message\":\"无效的action参数，必须是：set 或 get\"}";
                }
            });
            
        // // 添加获取按钮模式的方法
        // McpServer::GetInstance().AddTool(
        //     "self.talk.get_button_mode",
        //     "Get current button mode (press_to_talk or click_to_talk)",
        //     PropertyList(),
        //     [this](const PropertyList& properties) -> ReturnValue {
        //         std::string mode = press_to_talk_enabled_ ? "press_to_talk" : "click_to_talk";
        //         return "{\"mode\": \"" + mode + "\"}";
        //     });
            
        // // 添加获取打断模式的方法
        // McpServer::GetInstance().AddTool(
        //     "self.talk.get_abort_mode",
        //     "获取打断模式，唤醒词打断或实时打断(wakeword_abort or realtime_abort)",
        //     PropertyList(),
        //     [this](const PropertyList& properties) -> ReturnValue {
        //         std::string mode = realtime_abort_enabled_ ? "realtime_abort" : "wakeword_abort";
        //         return "{\"mode\": \"" + mode + "\"}";
        //     });
    }
    
    // void SetPressToAbortModeControllerEnabled(bool enabled) {
    //     press_to_talk_enabled_ = enabled;

    //     Settings settings("vendor", true);
    //     settings.SetInt("press_to_talk", enabled ? 1 : 0);
    //     ESP_LOGI(TAG, "Press to talk enabled: %d", enabled);
    // }

    // bool IsPressToAbortModeControllerEnabled() {
    //     return press_to_talk_enabled_;
    // }

    void SetRealtimeChatEnable(bool enabled) {
        realtime_abort_enabled_ = enabled;

        Settings settings("vendor", true);
        settings.SetInt("realtime_abort", enabled ? 1 : 0);
        ESP_LOGI(TAG, "Realtime abort enabled: %d", enabled);

        auto &app = Application::GetInstance();
        app.SetAecMode(enabled ? kAecOnDeviceSide : kAecOff);
        app.Close();
        app.Schedule([]() {
            auto &app = Application::GetInstance();
            if (app.GetDeviceState() == kDeviceStateIdle) {
                if (app.GetAecMode() == kAecOff) {
                    Application::GetInstance().PlaySound(Lang::Sounds::OGG_WAKEWORD);
                } else {
                    Application::GetInstance().PlaySound(Lang::Sounds::OGG_REALTIME);
                }
            } else {
                app.Schedule([]() {
                    auto &app = Application::GetInstance();
                    if (app.GetAecMode() == kAecOff) {
                        Application::GetInstance().PlaySound(Lang::Sounds::OGG_WAKEWORD);
                    } else {
                        Application::GetInstance().PlaySound(Lang::Sounds::OGG_REALTIME);
                    }
                });
            }
        });
    }

    bool IsRealtimeChatEnabled() {
        return realtime_abort_enabled_;
    }
};