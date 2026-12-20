#include "voice_notes_page_interactions.h"

namespace voice_notes_page_interactions {
namespace {

using page_navigation::NavigationItemRole;

ActivateResult Intent(ActivateIntent intent, bool cue = true)
{
    return {.intent = intent, .handled = true, .play_activate_cue = cue};
}

}  // namespace

ActivateResult HandlePrimaryActivate(const VoiceNotesPageCoordinator& coordinator, bool recording)
{
    if (recording) {
        // No click sound: the stop sound follows straight away.
        return Intent(ActivateIntent::kStopRecording, /*cue=*/false);
    }
    if (coordinator.IsRoleFocused(NavigationItemRole::kVoiceNotesNewNoteRow)) {
        // The start sound plays instead of the click.
        return Intent(ActivateIntent::kStartRecording, /*cue=*/false);
    }
    if (coordinator.IsRoleFocused(NavigationItemRole::kVoiceNotesNoteRow)) {
        return Intent(ActivateIntent::kOpenNote);
    }
    if (coordinator.IsRoleFocused(NavigationItemRole::kVoiceNotesPlayButton)) {
        return Intent(ActivateIntent::kTogglePlayback, /*cue=*/false);
    }
    if (coordinator.IsRoleFocused(NavigationItemRole::kVoiceNotesDeleteButton)) {
        return Intent(ActivateIntent::kConfirmDelete);
    }
    if (coordinator.IsRoleFocused(NavigationItemRole::kVoiceNotesTranscript)) {
        if (coordinator.transcript_active()) {
            return Intent(ActivateIntent::kNone, /*cue=*/false);  // already scrolling
        }
        return Intent(ActivateIntent::kEnterTranscript);
    }
    if (coordinator.IsRoleFocused(NavigationItemRole::kFooterHome)) {
        return Intent(ActivateIntent::kShowHome);
    }
    return {};
}

page_actions::FocusMoveOutcome HandleMoveFocus(VoiceNotesPageCoordinator& coordinator, int delta)
{
    page_actions::FocusMoveOutcome result = {};
    if (!coordinator.MoveFocus(delta)) {
        return result;
    }
    result.handled = true;
    result.play_navigation_cue = true;
    result.apply_page_state = true;
    result.sync_footer_projection = true;
    return result;
}

}  // namespace voice_notes_page_interactions
