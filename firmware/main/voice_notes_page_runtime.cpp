#include "voice_notes_page_runtime.h"

#include <ctime>
#include <mutex>
#include <string>
#include <vector>

#include "ai_features.h"
#include "cpu_boost.h"
#include "epaper_ui/select_modal.h"
#include "epaper_ui/toast.h"
#include "esp_log.h"
#include "overlay_runtime.h"
#include "page_navigation/page_focus_projection.h"
#include "ui_refresh_runtime.h"
#include "voice_notes_page_coordinator.h"

namespace voice_notes_page_runtime {
namespace {

constexpr const char* kTag = "VoiceNotesPage";
constexpr uint32_t kToastMs = 3000;

std::mutex s_mutex;
VoiceNotesPageCoordinator s_coordinator;
// The note the Delete confirmation was opened for (empty when none is pending).
std::string s_pending_delete_id;

bool ScreenActive()
{
    return display_service::GetCurrentScreen() == display_service::ScreenId::kVoiceNotes;
}

VoiceNotesPageCoordinator::Context BuildContextLocked()
{
    VoiceNotesPageCoordinator::Context context = {};
    context.ai_enabled = ai_features::Enabled();
    const voice_memo_service::Snapshot snapshot = voice_memo_service::GetSnapshot();
    context.phase = snapshot.phase;
    context.playing_id = snapshot.playing_id;
    const std::time_t now = std::time(nullptr);
    localtime_r(&now, &context.now);
    if (const voice_memo_service::Note* note = s_coordinator.OpenedNote()) {
        context.failed_attempts = voice_memo_service::FailedTranscriptionAttempts(note->id);
    }
    return context;
}

footer_runtime::ProjectionState BuildFooterProjectionStateLocked()
{
    const page_navigation::PageFocusProjection projection = page_navigation::ProjectPageFocus(
        s_coordinator.navigation_model(), page_navigation::NavigationItemSection::kNone,
        s_coordinator.focus().index(), -1, -1);
    footer_runtime::ProjectionState state = {};
    state.focused_item = projection.footer_selected_index == 0
                             ? footer_runtime::FooterFocusItem::kHome
                             : footer_runtime::FooterFocusItem::kNone;
    return state;
}

// Repaints the page (and the footer, whose focus may have moved) if it's on screen.
void Repaint()
{
    if (!ScreenActive()) {
        return;
    }
    footer_runtime::ProjectionState projection = {};
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        projection = BuildFooterProjectionStateLocked();
    }
    footer_runtime::SetProjectionState(projection);
    (void)footer_runtime::UpdateDisplayState();
    (void)UpdateDisplayStateAndRequestRefresh(display_service::RefreshMode::kPartial);
}

void ShowToast(const std::string& text)
{
    epaper_ui::ToastState toast = {};
    toast.visible = true;
    toast.body_text = text;
    const esp_err_t err = overlay_runtime::ShowToastForDuration(toast, kToastMs);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGW(kTag, "Toast failed: %s", esp_err_to_name(err));
    }
}

void ShowDeleteConfirmation(const std::string& id)
{
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_pending_delete_id = id;
    }
    epaper_ui::SelectModalState modal = {};
    modal.title_text = "Delete this voice note?";
    modal.items.push_back({"Delete"});
    modal.items.push_back({"Keep it"});
    modal.selected_index = 1;  // the safe answer first
    const esp_err_t err = overlay_runtime::ShowSelectModal(modal);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGW(kTag, "Delete confirmation failed: %s", esp_err_to_name(err));
        std::lock_guard<std::mutex> lock(s_mutex);
        s_pending_delete_id.clear();
    }
}

}  // namespace

esp_err_t UpdateDisplayState()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    return display_service::SetVoiceNotesPageState(s_coordinator.BuildState(BuildContextLocked()));
}

esp_err_t UpdateDisplayStateAndRequestRefresh(display_service::RefreshMode refresh_mode)
{
    return ui_refresh_runtime::Schedule(ui_refresh_runtime::SurfaceKey::kVoiceNotesPage,
                                        &UpdateDisplayState,
                                        display_service::RefreshRequest{.refresh_mode = refresh_mode});
}

void ResetFocus()
{
    // Reading the folder is work a person waits on.
    const cpu_boost::ScopedBoost boost("voice notes");
    std::vector<voice_memo_service::Note> notes = voice_memo_service::ListNotes();
    bool any_untranscribed = false;
    for (const voice_memo_service::Note& note : notes) {
        any_untranscribed = any_untranscribed || !note.has_transcript;
    }
    footer_runtime::ProjectionState projection = {};
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_pending_delete_id.clear();
        s_coordinator.ShowList(std::move(notes));
        projection = BuildFooterProjectionStateLocked();
    }
    footer_runtime::SetProjectionState(projection);
    if (any_untranscribed) {
        voice_memo_service::QueueTranscriptions(/*user_waiting=*/false);
    }
}

page_actions::FocusMoveOutcome MoveFocus(int delta)
{
    if (IsRecording()) {
        page_actions::FocusMoveOutcome swallowed = {};
        swallowed.handled = true;  // nothing to move to while recording
        return swallowed;
    }
    std::lock_guard<std::mutex> lock(s_mutex);
    return voice_notes_page_interactions::HandleMoveFocus(s_coordinator, delta);
}

footer_runtime::ProjectionState BuildFooterProjectionState()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    return BuildFooterProjectionStateLocked();
}

bool IsRecording()
{
    return voice_memo_service::OwnsRecorder();
}

voice_notes_page_interactions::ActivateResult ActivateFocusedItem()
{
    using voice_notes_page_interactions::ActivateIntent;
    voice_notes_page_interactions::ActivateResult result = {};
    std::string note_id;
    std::string wav_path;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        result = voice_notes_page_interactions::HandlePrimaryActivate(s_coordinator,
                                                                      IsRecording());
        if (const voice_memo_service::Note* note = s_coordinator.FocusedListNote()) {
            note_id = note->id;
        } else if (const voice_memo_service::Note* opened = s_coordinator.OpenedNote()) {
            note_id = opened->id;
            wav_path = opened->wav_path;
        }
    }

    switch (result.intent) {
        case ActivateIntent::kStartRecording:
            voice_memo_service::StopPlayback();
            // A refusal comes back as kRecordingFailed, which shows why.
            (void)voice_memo_service::StartRecording();
            break;
        case ActivateIntent::kStopRecording:
            (void)voice_memo_service::StopRecording();
            break;
        case ActivateIntent::kOpenNote: {
            std::lock_guard<std::mutex> lock(s_mutex);
            (void)s_coordinator.OpenNote(note_id);
            break;
        }
        case ActivateIntent::kTogglePlayback:
            if (!voice_memo_service::TogglePlayback(note_id, wav_path)) {
                ShowToast("Can't play it right now.");
            }
            break;
        case ActivateIntent::kConfirmDelete:
            ShowDeleteConfirmation(note_id);
            return result;  // the modal paints itself
        case ActivateIntent::kEnterTranscript: {
            std::lock_guard<std::mutex> lock(s_mutex);
            (void)s_coordinator.EnterTranscript();
            break;
        }
        case ActivateIntent::kShowHome:
            voice_memo_service::StopPlayback();
            return result;
        case ActivateIntent::kNone:
        default:
            return result;
    }
    Repaint();
    return result;
}

bool HandleBack()
{
    if (IsRecording()) {
        (void)voice_memo_service::StopRecording();
        return true;
    }
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        if (!s_coordinator.ExitTranscript()) {
            if (!s_coordinator.in_note()) {
                return false;
            }
            voice_memo_service::StopPlayback();
            s_coordinator.BackToList();
        }
    }
    Repaint();
    return true;
}

bool HandleSelectModalSubmit(int selected_index)
{
    std::string id;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        if (s_pending_delete_id.empty()) {
            return false;
        }
        id.swap(s_pending_delete_id);
    }
    // The confirmation only opens here, and a list can't change screens under it; anywhere
    // else it was closed with Back, and this answer belongs to another page's list.
    if (!ScreenActive()) {
        return false;
    }
    if (selected_index == 0) {
        if (voice_memo_service::DeleteNote(id)) {
            ShowToast("Deleted");
        }
        std::vector<voice_memo_service::Note> notes = voice_memo_service::ListNotes();
        {
            std::lock_guard<std::mutex> lock(s_mutex);
            s_coordinator.ShowList(std::move(notes));
        }
        Repaint();
    }
    return true;
}

void HandleServiceEvent(const voice_memo_service::Event& event)
{
    switch (event.kind) {
        case voice_memo_service::EventKind::kNoteSaved: {
            std::vector<voice_memo_service::Note> notes = voice_memo_service::ListNotes();
            {
                std::lock_guard<std::mutex> lock(s_mutex);
                s_coordinator.ShowList(std::move(notes), event.snapshot.last_saved_id);
                // Straight into the new note, ready to play it back.
                (void)s_coordinator.OpenNote(event.snapshot.last_saved_id);
            }
            break;
        }
        case voice_memo_service::EventKind::kRecordingFailed:
            if (!event.snapshot.last_message.empty() && ScreenActive()) {
                ShowToast(event.snapshot.last_message);
            }
            break;
        case voice_memo_service::EventKind::kNotesChanged: {
            if (!ScreenActive()) {
                return;
            }
            std::vector<voice_memo_service::Note> notes = voice_memo_service::ListNotes();
            std::lock_guard<std::mutex> lock(s_mutex);
            s_coordinator.Sync(std::move(notes));
            break;
        }
        case voice_memo_service::EventKind::kPhaseChanged:
        case voice_memo_service::EventKind::kPlaybackChanged:
        default:
            break;
    }
    Repaint();
}

}  // namespace voice_notes_page_runtime
