#include "settings_page_coordinator.h"

#include "app_state_service.h"

namespace {

using page_navigation::NavigationItemRole;

// Order must match epaper_ui::SettingsMenuItem / kSettingsMenuLabels.
constexpr NavigationItemRole kMenuRoles[epaper_ui::kSettingsMenuItemCount] = {
    NavigationItemRole::kSettingsMenuNetwork,
    NavigationItemRole::kSettingsMenuSavedWifi,
    NavigationItemRole::kSettingsMenuTime,
    NavigationItemRole::kSettingsMenuDisplay,
    NavigationItemRole::kSettingsMenuStorage,
    NavigationItemRole::kSettingsMenuTodos,
    NavigationItemRole::kSettingsMenuTopics,
    NavigationItemRole::kSettingsMenuAbout,
};

}  // namespace

SettingsPageCoordinator::SettingsPageCoordinator() = default;

void SettingsPageCoordinator::Show()
{
    voice_notes_ = app_state_service::VoiceNotesEnabled();
    navigation_model_ = page_navigation::BuildSettingsPageNavigationModel(voice_notes_);
    focus_.Configure(navigation_model_.item_count, 0);
}

bool SettingsPageCoordinator::MoveFocus(int delta)
{
    return focus_.Move(delta);
}

bool SettingsPageCoordinator::SetFocusIndex(int index)
{
    return focus_.SetIndex(index);
}

bool SettingsPageCoordinator::IsRoleFocused(NavigationItemRole role) const
{
    return navigation_model_.IsRoleSelected(focus_.index(), role);
}

epaper_ui::SettingsPageState SettingsPageCoordinator::BuildState() const
{
    epaper_ui::SettingsPageState state = {};
    state.navigation_focus_index = focus_.index();
    state.title_text = "Settings";

    state.menu.selected_index = -1;
    state.menu.hides_voice_items = !voice_notes_;
    for (int index = 0; index < epaper_ui::kSettingsMenuItemCount; ++index) {
        if (IsRoleFocused(kMenuRoles[index])) {
            state.menu.selected_index = index;
            break;
        }
    }

    return state;
}
