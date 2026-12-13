#include "settings_display_page_coordinator.h"

SettingsDisplayPageCoordinator::SettingsDisplayPageCoordinator() = default;

void SettingsDisplayPageCoordinator::Show()
{
    focus_.Configure(navigation_model_.item_count, 0);
}

bool SettingsDisplayPageCoordinator::MoveFocus(int delta)
{
    return focus_.Move(delta);
}

bool SettingsDisplayPageCoordinator::SetFocusIndex(int index)
{
    return focus_.SetIndex(index);
}

bool SettingsDisplayPageCoordinator::IsRoleFocused(page_navigation::NavigationItemRole role) const
{
    return navigation_model_.IsRoleSelected(focus_.index(), role);
}

epaper_ui::SettingsDisplayPageState SettingsDisplayPageCoordinator::BuildState(
    app_state_service::LockScreenMode lock_screen, uint8_t auto_lock_minutes,
    app_state_service::SpeakerVolume volume, bool button_sounds) const
{
    epaper_ui::SettingsDisplayPageState state = {};
    state.navigation_focus_index = focus_.index();
    // On/off switches that flip in place (#179), drawn like the Wi-Fi page's.
    const auto toggle = [](bool on, bool focused) {
        if (focused) {
            return on ? epaper_ui::ToggleVisualState::kFocusOn
                      : epaper_ui::ToggleVisualState::kFocusOff;
        }
        return on ? epaper_ui::ToggleVisualState::kOn : epaper_ui::ToggleVisualState::kOff;
    };
    const auto lock_screen_text = [](app_state_service::LockScreenMode mode) -> std::string_view {
        switch (mode) {
            case app_state_service::LockScreenMode::kClock:
                return "Clock";
            case app_state_service::LockScreenMode::kDate:
                return "Date";
            case app_state_service::LockScreenMode::kPhoto:
            default:
                return "Photo";
        }
    };
    state.lock_screen = {
        .label_text = "Lock screen",
        .value_text = lock_screen_text(lock_screen),
        .focused = IsRoleFocused(
            page_navigation::NavigationItemRole::kSettingsDisplayLockScreenToggle),
    };
    const auto auto_lock_text = [](uint8_t minutes) -> std::string_view {
        switch (minutes) {
            case 5:
                return "5 min";
            case 10:
                return "10 min";
            case 30:
                return "30 min";
            default:
                return "Never";
        }
    };
    state.auto_lock = {
        .label_text = "Auto-lock",
        .value_text = auto_lock_text(auto_lock_minutes),
        .focused = IsRoleFocused(page_navigation::NavigationItemRole::kSettingsDisplayAutoLockValue),
    };
    const auto volume_text = [](app_state_service::SpeakerVolume level) -> std::string_view {
        switch (level) {
            case app_state_service::SpeakerVolume::kLow:
                return "Low";
            case app_state_service::SpeakerVolume::kMedium:
                return "Medium";
            case app_state_service::SpeakerVolume::kHigh:
            default:
                return "High";
        }
    };
    state.volume = {
        .label_text = "Volume",
        .value_text = volume_text(volume),
        .focused = IsRoleFocused(page_navigation::NavigationItemRole::kSettingsDisplayVolumeValue),
    };
    state.button_sounds_toggle = {
        .label_text = "Button sounds",
        .toggle_state = toggle(button_sounds,
                               IsRoleFocused(page_navigation::NavigationItemRole::
                                                 kSettingsDisplayButtonSoundsToggle)),
    };
    state.back = {
        .label_text = "Back",
        .selected =
            IsRoleFocused(page_navigation::NavigationItemRole::kSettingsDisplayBackButton),
    };
    return state;
}
