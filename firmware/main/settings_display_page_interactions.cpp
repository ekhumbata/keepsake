#include "settings_display_page_interactions.h"

namespace settings_display_page_interactions {
namespace {

using page_navigation::NavigationItemRole;

ActivateResult Intent(ActivateIntent intent)
{
    ActivateResult result = {};
    result.handled = true;
    result.play_activate_cue = true;
    result.intent = intent;
    return result;
}

}  // namespace

ActivateResult HandlePrimaryActivate(const SettingsDisplayPageCoordinator& coordinator)
{
    if (coordinator.IsRoleFocused(NavigationItemRole::kSettingsDisplayLockScreenToggle)) {
        return Intent(ActivateIntent::kNextLockScreen);
    }
    if (coordinator.IsRoleFocused(NavigationItemRole::kSettingsDisplayAutoLockValue)) {
        return Intent(ActivateIntent::kNextAutoLock);
    }
    if (coordinator.IsRoleFocused(NavigationItemRole::kSettingsDisplayVolumeValue)) {
        // No click: the volume cue plays instead, at the new level (#205).
        ActivateResult result = Intent(ActivateIntent::kNextVolume);
        result.play_activate_cue = false;
        return result;
    }
    if (coordinator.IsRoleFocused(NavigationItemRole::kSettingsDisplayButtonSoundsToggle)) {
        return Intent(ActivateIntent::kToggleButtonSounds);
    }
    if (coordinator.IsRoleFocused(NavigationItemRole::kSettingsDisplayBackButton)) {
        return Intent(ActivateIntent::kShowSettings);  // only ever reached from the hub
    }
    if (coordinator.IsRoleFocused(NavigationItemRole::kFooterHome)) {
        return Intent(ActivateIntent::kShowHome);
    }
    return {};
}

void ApplyPrimaryActivateResult(const ActivateResult& result, const ActivateCallbacks& callbacks)
{
    const auto call = [](const std::function<void()>& callback) {
        if (callback) {
            callback();
        }
    };
    switch (result.intent) {
        case ActivateIntent::kShowHome:
            call(callbacks.show_home);
            break;
        case ActivateIntent::kShowSettings:
            call(callbacks.show_settings);
            break;
        case ActivateIntent::kNextLockScreen:
            call(callbacks.next_lock_screen);
            break;
        case ActivateIntent::kNextAutoLock:
            call(callbacks.next_auto_lock);
            break;
        case ActivateIntent::kNextVolume:
            call(callbacks.next_volume);
            break;
        case ActivateIntent::kToggleButtonSounds:
            call(callbacks.toggle_button_sounds);
            break;
        case ActivateIntent::kNone:
        default:
            break;
    }
}

FocusMoveResult HandleMoveFocus(SettingsDisplayPageCoordinator& coordinator, int delta)
{
    FocusMoveResult result = {};
    if (!coordinator.MoveFocus(delta)) {
        return result;
    }
    result.handled = true;
    result.play_navigation_cue = true;
    result.apply_page_state = true;
    return result;
}

}  // namespace settings_display_page_interactions
