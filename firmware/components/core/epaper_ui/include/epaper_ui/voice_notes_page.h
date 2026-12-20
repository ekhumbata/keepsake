#ifndef EPAPER_UI_VOICE_NOTES_PAGE_H_
#define EPAPER_UI_VOICE_NOTES_PAGE_H_

#include <cstdint>
#include <string>

#include "epaper_ui/button.h"
#include "epaper_ui/global_footer.h"
#include "epaper_ui/scroll_container.h"
#include "epaper_ui/select_list.h"
#include "epaper_ui/status_bar.h"

namespace epaper_ui {

// Simple voice notes (#207), one screen with two levels: the list (New note, then every note)
// and one note (Play/Stop, Delete, the transcript). While a note is being recorded the list
// gives way to a Recording panel.
enum class VoiceNotesView : uint8_t {
    kList = 0,
    kNote,
};

enum class VoiceNotesRecording : uint8_t {
    kNone = 0,
    kRecording,
    kSaving,
};

struct VoiceNotesPageState {
    int navigation_focus_index = -1;
    VoiceNotesView view = VoiceNotesView::kList;

    // kList: row 0 is "New note", then one row per note, newest first.
    SelectListState list = {};
    // Shown under the title while there are no notes yet.
    std::string empty_hint = {};
    VoiceNotesRecording recording = VoiceNotesRecording::kNone;

    // kNote
    std::string note_title = {};     // "Today, 9:12"
    std::string note_subtitle = {};  // "0:23"
    ButtonState play_button = {};    // "Play" / "Stop"
    ButtonState delete_button = {};
    // Hidden without a key and a transcript (#44): a voice note is complete as audio.
    bool show_transcript = false;
    ScrollContainerState transcript = {};

    bool operator==(const VoiceNotesPageState& other) const = default;
};

void DrawVoiceNotesPage(uint8_t* framebuffer,
                        int raw_width,
                        int raw_height,
                        int portrait_width,
                        int portrait_height,
                        const VoiceNotesPageState& state,
                        const StatusBarState& status_bar_state,
                        const GlobalFooterState& footer_state);

}  // namespace epaper_ui

#endif  // EPAPER_UI_VOICE_NOTES_PAGE_H_
