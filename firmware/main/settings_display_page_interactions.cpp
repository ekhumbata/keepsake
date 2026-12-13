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
        return Intent(ActivateIntent::kToggleLockScreenPhoto);
    }
    if (coordinator.IsRoleFocused(NavigationItemRole::kSettingsDisplayAutoLockValue)) {
        return Intent(ActivateIntent::kNextAutoLock);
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
        case ActivateIntent::kToggleLockScreenPhoto:
            call(callbacks.toggle_lock_screen_photo);
            break;
        case ActivateIntent::kNextAutoLock:
            call(callbacks.next_auto_lock);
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
