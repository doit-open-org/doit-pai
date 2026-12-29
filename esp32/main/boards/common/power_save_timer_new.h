#pragma once

#include <functional>

#include <esp_timer.h>
#include <esp_pm.h>

class PowerSaveTimerNew {
public:
    PowerSaveTimerNew(int cpu_max_freq, int seconds_to_dim = 10, int seconds_to_screen_off = 60, int seconds_to_shutdown = -1);
    ~PowerSaveTimerNew();

    void SetEnabled(bool enabled);
    void OnEnterDimMode(std::function<void()> callback);
    void OnExitDimMode(std::function<void()> callback);
    void OnEnterScreenOffMode(std::function<void()> callback);
    void OnExitScreenOffMode(std::function<void()> callback);
    void OnShutdownRequest(std::function<void()> callback);
    bool WakeUp();

    bool IsInDimMode() const { return in_dim_mode_; }
    bool IsInScreenOffMode() const { return in_screen_off_mode_; }
    bool IsInSleepMode() const { return in_dim_mode_ || in_screen_off_mode_; }

    void SetTimeouts(int seconds_to_dim, int seconds_to_screen_off, int seconds_to_shutdown);

    int GetSecondsToDim() const { return seconds_to_dim_; }
    int GetSecondsToScreenOff() const { return seconds_to_screen_off_; }
    int GetSecondsToShutdown() const { return seconds_to_shutdown_; }

private:
    void PowerSaveCheck();

    esp_timer_handle_t power_save_timer_ = nullptr;
    bool enabled_ = false;
    bool in_dim_mode_ = false;
    bool in_screen_off_mode_ = false;
    bool is_wake_word_running_ = false;
    int ticks_ = 0;
    int cpu_max_freq_;
    int seconds_to_dim_;
    int seconds_to_screen_off_;
    int seconds_to_shutdown_;

    std::function<void()> on_enter_dim_mode_;
    std::function<void()> on_exit_dim_mode_;
    std::function<void()> on_enter_screen_off_mode_;
    std::function<void()> on_exit_screen_off_mode_;
    std::function<void()> on_shutdown_request_;
};
