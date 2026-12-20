#include "status_bar_runtime.h"

#include "battery_runtime.h"

#include "ai_features.h"

#include <mutex>

#include "esp_check.h"
#include "gemini_service.h"
#include "power_service.h"
#include "recording_archive_service.h"
#include "timezone_service.h"
#include "ui_refresh_runtime.h"
#include "wifi_service.h"

namespace status_bar_runtime {
namespace {

std::mutex s_state_mutex;
bool s_sleep_indicator_visible = false;
bool s_shutdown_indicator_visible = false;

epaper_ui::WifiStatus BuildWifiStatus(const wifi_service::UiState& ui_state)
{
    if (!ui_state.wifi_enabled) {
        return epaper_ui::WifiStatus::kDisabled;
    }
    if (ui_state.access_point_mode) {
        return epaper_ui::WifiStatus::kAccessPoint;
    }
    if (ui_state.connected) {
        return epaper_ui::WifiStatus::kConnected;
    }
    return epaper_ui::WifiStatus::kDisconnected;
}

}  // namespace

void SetSleepIndicatorVisible(bool visible)
{
    std::lock_guard<std::mutex> lock(s_state_mutex);
    s_sleep_indicator_visible = visible;
}

void SetShutdownIndicatorVisible(bool visible)
{
    std::lock_guard<std::mutex> lock(s_state_mutex);
    s_shutdown_indicator_visible = visible;
}

epaper_ui::StatusBarState BuildState()
{
    epaper_ui::StatusBarState state = {};
    const wifi_service::UiState wifi_state = wifi_service::GetUiState();
    state.wifi = BuildWifiStatus(wifi_state);
    // No clock in the status bar (#217): the screen rests and only repaints on changes, so it
    // would often show the wrong time. The time is still kept for voice notes and the like.
    state.time_text.clear();
    state.show_gemini_icon =
        wifi_state.connected && gemini_service::GetSnapshot().runtime.ready;

    const int pending_transcription_count =
        recording_archive_service::GetSnapshot().pending_transcription_count;
    // No-key mode (#44): recordings are complete as audio, so nothing is "waiting".
    const bool show_pending = ai_features::Enabled() && pending_transcription_count > 0;
    state.show_pending_transcription_icon = show_pending;
    if (show_pending) {
        state.pending_transcription_badge_text = std::to_string(pending_transcription_count);
    }

    power_service::Status power_status = {};
    if (power_service::ReadStatus(&power_status) == ESP_OK && power_status.battery.available) {
        // Smoothed (#84), so the number doesn't jitter; the raw reading until the first sample.
        const int smoothed = battery_runtime::DisplayPercent();
        state.battery.percent = smoothed >= 0
                                    ? smoothed
                                    : static_cast<int>(power_status.battery.state_of_charge_percent);
        state.battery.charging =
            power_status.charge_state == power_service::ChargeState::kCharging;
    }

    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        state.show_sleep_icon = s_sleep_indicator_visible;
        state.show_power_icon = s_shutdown_indicator_visible;
    }

    return state;
}

esp_err_t UpdateDisplayState()
{
    return display_service::SetStatusBarState(BuildState());
}

esp_err_t UpdateDisplayStateAndRequestRefresh(display_service::RefreshMode refresh_mode)
{
    return ui_refresh_runtime::Schedule(
        ui_refresh_runtime::SurfaceKey::kStatusBar, &UpdateDisplayState, refresh_mode);
}

esp_err_t UpdateDisplayStateAndRequestRefresh(
    const display_service::RefreshRequest& refresh_request)
{
    return ui_refresh_runtime::Schedule(
        ui_refresh_runtime::SurfaceKey::kStatusBar, &UpdateDisplayState, refresh_request);
}

esp_err_t UpdateDisplayStateAndRefreshNow(display_service::RefreshMode refresh_mode)
{
    ESP_RETURN_ON_ERROR(UpdateDisplayState(), "StatusBarRuntime", "set status bar state failed");
    return display_service::RefreshCurrentScreen(refresh_mode);
}

}  // namespace status_bar_runtime
