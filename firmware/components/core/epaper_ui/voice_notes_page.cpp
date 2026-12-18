#include "epaper_ui/voice_notes_page.h"

#include <algorithm>
#include <string>
#include <vector>

#include "project_assets.h"
#include "render_utils.h"

namespace epaper_ui {
namespace {

constexpr int kSideInset = design::spacing::k16;
constexpr int kTopGap = design::spacing::k24;
constexpr int kHeadingBottomPadding = design::spacing::k24;
constexpr int kSmallGap = design::spacing::k8;
constexpr int kGap = design::spacing::k16;
constexpr auto kTitleRole = design::TypographyRole::kHeadingH1;
constexpr auto kSubtitleRole = design::TypographyRole::kLabelMedium;
constexpr auto kBodyRole = design::TypographyRole::kBody;
constexpr auto kPanelTitleRole = design::TypographyRole::kHeadingH2;
constexpr int kMascotMaxHeight = 220;

int FooterTop(int portrait_height)
{
    return portrait_height - design::global_footer::kBottomPadding -
           design::global_footer::kButtonSize;
}

struct Canvas {
    uint8_t* framebuffer;
    int raw_width;
    int raw_height;
    int portrait_width;
    int portrait_height;

    void Text(int x, int y, std::string_view text, design::TypographyRole role) const
    {
        DrawTypographyText(framebuffer, raw_width, raw_height, portrait_width, portrait_height, x,
                           y, text, role, design::color::kBlack);
    }

    // Word-wrapped lines from `y`; returns the y below the last line.
    int Wrapped(int x, int y, int width, const std::string& text, design::TypographyRole role,
                bool centered) const
    {
        for (const std::string& line : WrapTextToWidth(role, text, width)) {
            const int line_x =
                centered ? x + std::max(0, (width - MeasureText(role, line)) / 2) : x;
            Text(line_x, y, line, role);
            y += LineHeight(role);
        }
        return y;
    }
};

void DrawRecordingPanel(const Canvas& canvas, const UiRect& area, VoiceNotesRecording recording)
{
    const EmbeddedImageAsset* mochi =
        project_assets::GetImage(EmbeddedImageId::kMascotMochiHappy);
    int y = area.y + kGap;
    if (mochi != nullptr && mochi->width > 0 && mochi->height > 0) {
        // Pixel art: twice its size, nearest-neighbour.
        int draw_h = std::min<int>(kMascotMaxHeight, mochi->height * 2);
        int draw_w = mochi->width * draw_h / mochi->height;
        if (draw_w > area.width) {
            draw_w = area.width;
            draw_h = mochi->height * draw_w / mochi->width;
        }
        const int x = area.x + (area.width - draw_w) / 2;
        DrawScaledPortraitMonoAsset(canvas.framebuffer, canvas.raw_width, canvas.raw_height,
                                    canvas.portrait_width, canvas.portrait_height,
                                    {x, y, draw_w, draw_h}, mochi, design::color::kBlack);
        y += draw_h + kGap;
    }
    const bool saving = recording == VoiceNotesRecording::kSaving;
    y = canvas.Wrapped(area.x, y, area.width, saving ? "Saving..." : "Recording...",
                       kPanelTitleRole, /*centered=*/true);
    y += kSmallGap;
    if (!saving) {
        y = canvas.Wrapped(area.x, y, area.width,
                           "Talk now. Press the rocker or Record when you're done.", kBodyRole,
                           /*centered=*/true);
        y += kSmallGap;
        (void)canvas.Wrapped(area.x, y, area.width, "It stops by itself after 45 seconds.",
                             kSubtitleRole, /*centered=*/true);
    }
}

void DrawList(const Canvas& canvas, const VoiceNotesPageState& state, int top, int width,
              int bottom)
{
    if (state.recording != VoiceNotesRecording::kNone) {
        DrawRecordingPanel(canvas, {kSideInset, top, width, std::max(0, bottom - top)},
                           state.recording);
        return;
    }
    int list_y = top;
    if (!state.empty_hint.empty()) {
        list_y = canvas.Wrapped(kSideInset, top, width, state.empty_hint, kBodyRole, false) + kGap;
    }
    SelectListStyle style = {};
    style.width = width;
    style.panel_height = std::max(0, bottom - list_y);
    DrawSelectList(canvas.framebuffer, canvas.raw_width, canvas.raw_height, canvas.portrait_width,
                   canvas.portrait_height, kSideInset, list_y, state.list, style);
}

void DrawNote(const Canvas& canvas, const VoiceNotesPageState& state, int top, int width,
              int bottom)
{
    int y = top;
    if (!state.note_subtitle.empty()) {
        canvas.Text(kSideInset, y, state.note_subtitle, kSubtitleRole);
        y += LineHeight(kSubtitleRole) + kGap;
    }

    const int half = std::max(0, (width - kGap) / 2);
    ButtonStyle play_style = {};
    play_style.width = half;
    play_style.variant = ButtonVariant::kPrimary;
    DrawButton(canvas.framebuffer, canvas.raw_width, canvas.raw_height, canvas.portrait_width,
               canvas.portrait_height, kSideInset, y, state.play_button, play_style);
    ButtonStyle delete_style = {};
    delete_style.width = std::max(0, width - half - kGap);
    delete_style.variant = ButtonVariant::kDefault;
    DrawButton(canvas.framebuffer, canvas.raw_width, canvas.raw_height, canvas.portrait_width,
               canvas.portrait_height, kSideInset + half + kGap, y, state.delete_button,
               delete_style);
    y += design::button::kHeight + kGap + kSmallGap;

    if (!state.show_transcript) {
        return;
    }
    ScrollContainerStyle scroll_style = {};
    scroll_style.width = width;
    scroll_style.panel_height = std::max(0, bottom - y);
    DrawScrollContainer(canvas.framebuffer, canvas.raw_width, canvas.raw_height,
                        canvas.portrait_width, canvas.portrait_height, kSideInset, y,
                        state.transcript, scroll_style);
}

}  // namespace

void DrawVoiceNotesPage(uint8_t* framebuffer,
                        int raw_width,
                        int raw_height,
                        int portrait_width,
                        int portrait_height,
                        const VoiceNotesPageState& state,
                        const StatusBarState& status_bar_state,
                        const GlobalFooterState& footer_state)
{
    if (framebuffer == nullptr) {
        return;
    }
    const Canvas canvas = {framebuffer, raw_width, raw_height, portrait_width, portrait_height};
    FillPortraitRect(framebuffer, raw_width, raw_height, portrait_width, portrait_height,
                     {0, 0, portrait_width, portrait_height}, design::color::kWhite);
    DrawStatusBar(framebuffer, raw_width, raw_height, portrait_width, portrait_height,
                  status_bar_state);

    const int width = std::max(0, portrait_width - (2 * kSideInset));
    const int title_y = StatusBarHeight() + kTopGap;
    const bool note = state.view == VoiceNotesView::kNote;
    const std::string title =
        note ? FitLabelText(kTitleRole, state.note_title, width) : std::string("Voice notes");
    canvas.Text(kSideInset, title_y, title, kTitleRole);
    const int top = title_y + LineHeight(kTitleRole) + (note ? kSmallGap : kHeadingBottomPadding);
    const int bottom = FooterTop(portrait_height) - kGap;

    if (note) {
        DrawNote(canvas, state, top, width, bottom);
    } else {
        DrawList(canvas, state, top, width, bottom);
    }

    DrawGlobalFooter(framebuffer, raw_width, raw_height, portrait_width, portrait_height,
                     footer_state);
}

}  // namespace epaper_ui
