#ifndef VOICE_NOTES_PAGE_RUNTIME_H_
#define VOICE_NOTES_PAGE_RUNTIME_H_

#include "display_service.h"
#include "esp_err.h"
#include "footer_runtime.h"
#include "page_action_result.h"
#include "voice_memo_service.h"
#include "voice_notes_page_interactions.h"

// Simple voice notes page (#207): New note records (press again to stop), a note plays and
// shows its transcript. See VoiceNotesPageCoordinator for the page model.
namespace voice_notes_page_runtime {

esp_err_t UpdateDisplayState();
esp_err_t UpdateDisplayStateAndRequestRefresh(
    display_service::RefreshMode refresh_mode = display_service::RefreshMode::kPartial);

// Page entry: re-reads the notes off the SD card and shows the list, New note focused. Queues
// transcription for any note still without text (only with a Gemini key).
void ResetFocus();
page_actions::FocusMoveOutcome MoveFocus(int delta);
footer_runtime::ProjectionState BuildFooterProjectionState();

// Runs the rocker press. Returns what happened; kShowHome is left to the caller.
voice_notes_page_interactions::ActivateResult ActivateFocusedItem();
// The Back gesture: stops a take, leaves the transcript, or goes from a note to the list.
// False when there's nothing left to back out of (app_shell then goes Home).
bool HandleBack();
// True while a take is running or saving: every button ends it rather than navigating.
bool IsRecording();

// The Delete confirmation's answer; false if this page didn't ask.
bool HandleSelectModalSubmit(int selected_index);
// voice_memo_service events (any task): a note saved, a transcript in, playback started/ended.
void HandleServiceEvent(const voice_memo_service::Event& event);

}  // namespace voice_notes_page_runtime

#endif  // VOICE_NOTES_PAGE_RUNTIME_H_
