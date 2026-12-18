#ifndef VOICE_NOTES_PAGE_INTERACTIONS_H_
#define VOICE_NOTES_PAGE_INTERACTIONS_H_

#include <cstdint>

#include "page_action_result.h"
#include "voice_notes_page_coordinator.h"

// What a rocker press means on the Voice notes page (#207). Pure: decides the intent from what
// has focus; voice_notes_page_runtime carries it out.
namespace voice_notes_page_interactions {

enum class ActivateIntent : uint8_t {
    kNone = 0,
    kShowHome,
    kStartRecording,
    kStopRecording,
    kOpenNote,
    kTogglePlayback,
    kConfirmDelete,
    kEnterTranscript,
};

struct ActivateResult {
    ActivateIntent intent = ActivateIntent::kNone;
    bool handled = false;
    bool play_activate_cue = false;
};

// `recording`: a take is running (or saving), so any press ends it rather than navigating.
ActivateResult HandlePrimaryActivate(const VoiceNotesPageCoordinator& coordinator,
                                     bool recording);
page_actions::FocusMoveOutcome HandleMoveFocus(VoiceNotesPageCoordinator& coordinator, int delta);

}  // namespace voice_notes_page_interactions

#endif  // VOICE_NOTES_PAGE_INTERACTIONS_H_
