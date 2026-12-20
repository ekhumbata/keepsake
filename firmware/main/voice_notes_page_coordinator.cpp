#include "voice_notes_page_coordinator.h"

#include <utility>

#include "epaper_ui/book_page.h"
#include "shared_page_interactions.h"
#include "voice_notes/voice_notes.h"

namespace {

using page_navigation::NavigationItemRole;

constexpr int kScrollStepPercent = 10;

}  // namespace

void VoiceNotesPageCoordinator::RebuildModel(int focus_index)
{
    if (view_ == epaper_ui::VoiceNotesView::kNote) {
        navigation_model_ =
            page_navigation::BuildVoiceNoteNavigationModel(OpenedNoteHasTranscript());
    } else {
        navigation_model_ =
            page_navigation::BuildVoiceNotesListNavigationModel(static_cast<int>(notes_.size()));
    }
    focus_.Configure(navigation_model_.item_count, focus_index);
}

void VoiceNotesPageCoordinator::ShowList(std::vector<voice_memo_service::Note> notes,
                                         const std::string& focus_id)
{
    notes_ = std::move(notes);
    view_ = epaper_ui::VoiceNotesView::kList;
    open_id_.clear();
    transcript_active_ = false;
    scroll_percent_ = 0;
    int focus_index = 0;  // New note
    for (size_t i = 0; i < notes_.size(); ++i) {
        if (!focus_id.empty() && notes_[i].id == focus_id) {
            focus_index = static_cast<int>(i) + 1;
        }
    }
    RebuildModel(focus_index);
}

void VoiceNotesPageCoordinator::Sync(std::vector<voice_memo_service::Note> notes)
{
    const voice_memo_service::Note* focused = FocusedListNote();
    const std::string focused_id = focused != nullptr ? focused->id : std::string();
    const bool had_transcript = OpenedNoteHasTranscript();
    notes_ = std::move(notes);
    if (view_ == epaper_ui::VoiceNotesView::kNote) {
        if (OpenedNote() == nullptr) {
            ShowList(std::move(notes_));  // deleted while open
            return;
        }
        if (had_transcript != OpenedNoteHasTranscript()) {
            transcript_active_ = false;
            RebuildModel(focus_.index());
        }
        return;
    }
    int focus_index = focus_.index();
    for (size_t i = 0; i < notes_.size(); ++i) {
        if (!focused_id.empty() && notes_[i].id == focused_id) {
            focus_index = static_cast<int>(i) + 1;
        }
    }
    RebuildModel(focus_index);
}

bool VoiceNotesPageCoordinator::OpenNote(const std::string& id)
{
    for (const voice_memo_service::Note& note : notes_) {
        if (note.id == id) {
            view_ = epaper_ui::VoiceNotesView::kNote;
            open_id_ = id;
            transcript_active_ = false;
            scroll_percent_ = 0;
            RebuildModel(0);  // Play
            return true;
        }
    }
    return false;
}

void VoiceNotesPageCoordinator::BackToList()
{
    const std::string id = open_id_;
    ShowList(std::move(notes_), id);
}

bool VoiceNotesPageCoordinator::MoveFocus(int delta)
{
    if (delta == 0) {
        return false;
    }
    if (transcript_active_) {
        const shared_page_interactions::ScrollStepResult step =
            shared_page_interactions::StepScrollPercent(scroll_percent_, delta,
                                                         kScrollStepPercent);
        if (!step.changed) {
            return false;
        }
        scroll_percent_ = step.value;
        return true;
    }
    return focus_.Move(delta);
}

bool VoiceNotesPageCoordinator::SetFocusIndex(int index)
{
    return focus_.SetIndex(index);
}

bool VoiceNotesPageCoordinator::IsRoleFocused(NavigationItemRole role) const
{
    return navigation_model_.IsRoleSelected(focus_.index(), role);
}

const voice_memo_service::Note* VoiceNotesPageCoordinator::FocusedListNote() const
{
    if (view_ != epaper_ui::VoiceNotesView::kList) {
        return nullptr;
    }
    const page_navigation::NavigationItemDescriptor* item =
        navigation_model_.ItemAt(focus_.index());
    if (item == nullptr || item->role != NavigationItemRole::kVoiceNotesNoteRow ||
        item->item_index < 0 || item->item_index >= static_cast<int>(notes_.size())) {
        return nullptr;
    }
    return &notes_[static_cast<size_t>(item->item_index)];
}

const voice_memo_service::Note* VoiceNotesPageCoordinator::OpenedNote() const
{
    if (view_ != epaper_ui::VoiceNotesView::kNote) {
        return nullptr;
    }
    for (const voice_memo_service::Note& note : notes_) {
        if (note.id == open_id_) {
            return &note;
        }
    }
    return nullptr;
}

bool VoiceNotesPageCoordinator::OpenedNoteHasTranscript() const
{
    const voice_memo_service::Note* note = OpenedNote();
    return note != nullptr && note->has_transcript;
}

bool VoiceNotesPageCoordinator::EnterTranscript()
{
    if (transcript_active_ || !IsRoleFocused(NavigationItemRole::kVoiceNotesTranscript)) {
        return false;
    }
    transcript_active_ = true;
    return true;
}

bool VoiceNotesPageCoordinator::ExitTranscript()
{
    if (!transcript_active_) {
        return false;
    }
    transcript_active_ = false;
    return true;
}

epaper_ui::VoiceNotesPageState VoiceNotesPageCoordinator::BuildState(const Context& context) const
{
    epaper_ui::VoiceNotesPageState state = {};
    state.navigation_focus_index = focus_.index();
    state.view = view_;
    switch (context.phase) {
        case voice_memo_service::Phase::kRecording:
            state.recording = epaper_ui::VoiceNotesRecording::kRecording;
            break;
        case voice_memo_service::Phase::kSaving:
            state.recording = epaper_ui::VoiceNotesRecording::kSaving;
            break;
        case voice_memo_service::Phase::kIdle:
        default:
            break;
    }

    if (view_ == epaper_ui::VoiceNotesView::kList) {
        state.list.items.push_back({.label_text = "+ New note"});
        for (const voice_memo_service::Note& note : notes_) {
            state.list.items.push_back(
                {.label_text = voice_notes::RowLabel(note.id, note.duration_ms, context.now)});
        }
        const int focus = focus_.index();
        const bool on_row = focus >= 0 && focus < static_cast<int>(state.list.items.size());
        state.list.focused = on_row;
        state.list.active = on_row;
        state.list.selected_item_index = on_row ? focus : epaper_ui::kSelectListNoSelection;
        if (notes_.empty()) {
            state.empty_hint = "Press New note, say something, then press again to stop.";
        }
        return state;
    }

    const voice_memo_service::Note* note = OpenedNote();
    if (note == nullptr) {
        return state;
    }
    std::tm when = {};
    state.note_title = voice_notes::ParseNoteId(note->id, &when)
                           ? voice_notes::FormatWhen(when, context.now)
                           : std::string("Voice note");
    state.note_subtitle = voice_notes::FormatDuration(note->duration_ms);
    const bool playing = context.playing_id == note->id;
    state.play_button = {.label_text = playing ? "Stop" : "Play",
                         .selected = IsRoleFocused(NavigationItemRole::kVoiceNotesPlayButton)};
    state.delete_button = {.label_text = "Delete",
                           .selected = IsRoleFocused(NavigationItemRole::kVoiceNotesDeleteButton)};

    const voice_notes::TranscriptView view = voice_notes::ViewFor(
        note->has_transcript, context.ai_enabled, context.failed_attempts);
    state.show_transcript = view != voice_notes::TranscriptView::kNothing;
    if (view == voice_notes::TranscriptView::kText) {
        // UTF-8 from Gemini; the bitmap fonts draw ASCII (curly quotes, accents mapped).
        state.transcript.content_text = epaper_ui::ToDisplayText(note->transcript);
        state.transcript.focused = IsRoleFocused(NavigationItemRole::kVoiceNotesTranscript);
        state.transcript.active = transcript_active_;
        state.transcript.scroll_position_percent = scroll_percent_;
    } else {
        state.transcript.empty_state_message = std::string(voice_notes::ViewMessage(view));
    }
    return state;
}
