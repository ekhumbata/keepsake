#ifndef VOICE_NOTES_PAGE_COORDINATOR_H_
#define VOICE_NOTES_PAGE_COORDINATOR_H_

#include <ctime>
#include <string>
#include <vector>

#include "epaper_ui/voice_notes_page.h"
#include "page_navigation/navigation_model.h"
#include "page_navigation/roving_focus.h"
#include "voice_memo_service.h"

// Simple voice notes (#207): one screen, two levels. The list is New note + every note (newest
// first); picking a note opens it (Play/Stop, Delete, its transcript). Focus roves the rows or
// the note's controls, then the footer; an entered transcript takes UP/DOWN to scroll.
class VoiceNotesPageCoordinator {
public:
    // Inputs the page reads from services each time it builds its state.
    struct Context {
        bool ai_enabled = false;
        voice_memo_service::Phase phase = voice_memo_service::Phase::kIdle;
        std::string playing_id = {};
        std::tm now = {};
        // Failed transcription tries for the open note.
        int failed_attempts = 0;
    };

    // Back to the list with these notes, focus on New note (or on `focus_id`'s row).
    void ShowList(std::vector<voice_memo_service::Note> notes, const std::string& focus_id = {});
    // New notes from the card (a transcript arrived, one was deleted): keeps the view and focus.
    void Sync(std::vector<voice_memo_service::Note> notes);
    // Opens the note with this id; false (and stays on the list) when it isn't there.
    bool OpenNote(const std::string& id);
    // From a note back to the list, focus on that note's row.
    void BackToList();

    bool MoveFocus(int delta);
    bool SetFocusIndex(int index);
    bool IsRoleFocused(page_navigation::NavigationItemRole role) const;
    // The note under focus in the list, or nullptr.
    const voice_memo_service::Note* FocusedListNote() const;
    // The open note, or nullptr.
    const voice_memo_service::Note* OpenedNote() const;

    bool EnterTranscript();
    bool ExitTranscript();
    bool transcript_active() const { return transcript_active_; }
    bool in_note() const { return view_ == epaper_ui::VoiceNotesView::kNote; }

    epaper_ui::VoiceNotesPageState BuildState(const Context& context) const;

    const page_navigation::NavigationModel& navigation_model() const { return navigation_model_; }
    const page_navigation::RovingFocus& focus() const { return focus_; }

private:
    void RebuildModel(int focus_index);
    bool OpenedNoteHasTranscript() const;

    epaper_ui::VoiceNotesView view_ = epaper_ui::VoiceNotesView::kList;
    std::vector<voice_memo_service::Note> notes_ = {};
    std::string open_id_ = {};
    bool transcript_active_ = false;
    int scroll_percent_ = 0;
    page_navigation::NavigationModel navigation_model_ =
        page_navigation::BuildVoiceNotesListNavigationModel(0);
    page_navigation::RovingFocus focus_{navigation_model_.item_count, 0};
};

#endif  // VOICE_NOTES_PAGE_COORDINATOR_H_
