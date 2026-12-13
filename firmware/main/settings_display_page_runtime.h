#ifndef SETTINGS_DISPLAY_PAGE_RUNTIME_H_
#define SETTINGS_DISPLAY_PAGE_RUNTIME_H_

#include "app_interaction_target.h"
#include "display_service.h"
#include "esp_err.h"
#include "footer_runtime.h"
#include "page_action_result.h"
#include "settings_display_page_interactions.h"

namespace settings_display_page_runtime {

esp_err_t UpdateDisplayState();
esp_err_t UpdateDisplayStateAndRequestRefresh(
    display_service::RefreshMode refresh_mode = display_service::RefreshMode::kPartial);
esp_err_t UpdateDisplayStateAndRequestRefresh(
    const display_service::RefreshRequest& refresh_request);
page_actions::FocusMoveOutcome MoveFocus(int delta);
settings_display_page_interactions::ActivateResult ActivateFocusedItem();

footer_runtime::ProjectionState BuildFooterProjectionState();
page_actions::FocusUpdateOutcome FocusFooterItem(footer_runtime::FooterFocusItem item);
void ResetFocus();

// The two switches flip in place (#179): the lock screen's photo instead of the todos (#148),
// and the button click sounds (#163, applied at once).
// Steps the lock screen to its next choice: Photo -> Clock -> Date (#38).
void NextLockScreen();
// Steps Auto-lock to its next choice (5 -> 10 -> 30 min -> Never) and applies it (#190).
void NextAutoLock();
// Steps Volume to its next choice (Low -> Medium -> High -> Low), applies it to the speaker and
// plays the volume cue at the new level (#205).
void NextVolume();
void ToggleButtonSounds();

}  // namespace settings_display_page_runtime

#endif  // SETTINGS_DISPLAY_PAGE_RUNTIME_H_
