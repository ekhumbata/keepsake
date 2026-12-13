#include "epaper_ui/continue_reading.h"

#include <algorithm>
#include <string>

#include "epaper_ui/progress_bar.h"

#include "render_utils.h"

namespace epaper_ui {
namespace {

// Cover on the left, text to its right.
constexpr int kCardTextGap = design::spacing::k16;
constexpr int kCardLineGap = design::spacing::k4;
constexpr auto kCardLabelRole = design::TypographyRole::kLabelSmall;
constexpr auto kCardTitleRole = design::TypographyRole::kHeadingH3;
constexpr auto kCardAuthorRole = design::TypographyRole::kLabelSmall;

ProgressBarState CardProgress(const ContinueReadingState& state)
{
    ProgressBarState progress = {};
    const int percent = std::clamp(state.progress_percent, 0, 100);
    progress.status_text = std::to_string(percent) + "% read";
    progress.progress_percent = percent;
    return progress;
}

// Label, title, optional author, then the progress bar: the text column's height.
int CardTextHeight(const ContinueReadingState& state)
{
    int height = LineHeight(kCardLabelRole) + kCardLineGap + LineHeight(kCardTitleRole) +
                 kCardLineGap;
    if (!state.author_text.empty()) {
        height += LineHeight(kCardAuthorRole) + kCardLineGap;
    }
    ProgressBarStyle style = {};
    style.width = 100;
    return height + kCardLineGap + ProgressBarBounds(0, 0, CardProgress(state), style).height;
}

void DrawCover(uint8_t* framebuffer, int raw_width, int raw_height, int portrait_width,
               int portrait_height, const UiRect& box, const cover_image::Thumbnail& cover)
{
    if (cover.width <= 0 || cover.height <= 0) {
        // No cover: a quiet gray "book" with a frame.
        FillPortraitRect(framebuffer, raw_width, raw_height, portrait_width, portrait_height, box,
                         design::color::kGrayLight);
        DrawPortraitBorder(framebuffer, raw_width, raw_height, portrait_width, portrait_height,
                           box, 2, design::color::kBlack);
        return;
    }
    // Centred in the box (covers that aren't 2:3 leave a margin), with a thin frame.
    const int x0 = box.x + (box.width - std::min(cover.width, box.width)) / 2;
    const int y0 = box.y + (box.height - std::min(cover.height, box.height)) / 2;
    for (int y = 0; y < std::min(cover.height, box.height); ++y) {
        for (int x = 0; x < std::min(cover.width, box.width); ++x) {
            DrawPortraitPixel(framebuffer, raw_width, raw_height, portrait_width, portrait_height,
                              x0 + x, y0 + y, cover.black(x, y));
        }
    }
    DrawPortraitBorder(framebuffer, raw_width, raw_height, portrait_width, portrait_height,
                       {x0 - 1, y0 - 1, std::min(cover.width, box.width) + 2,
                        std::min(cover.height, box.height) + 2},
                       1, design::color::kBlack);
}

}  // namespace

int ContinueReadingHeight(const ContinueReadingState& state)
{
    return std::max(kContinueCoverHeight, CardTextHeight(state));
}

void DrawContinueReading(uint8_t* framebuffer,
                         int raw_width,
                         int raw_height,
                         int portrait_width,
                         int portrait_height,
                         const UiRect& card,
                         const ContinueReadingState& state)
{
    const UiRect cover_box = {card.x, card.y, kContinueCoverWidth, kContinueCoverHeight};
    DrawCover(framebuffer, raw_width, raw_height, portrait_width, portrait_height, cover_box,
              state.cover);

    const int text_x = cover_box.right() + kCardTextGap;
    const int text_width = std::max(0, card.right() - text_x);
    int y = card.y;
    const auto line = [&](design::TypographyRole role, const std::string& text) {
        const std::string fitted = FitLabelText(role, text, text_width);
        if (!fitted.empty()) {
            DrawTypographyText(framebuffer, raw_width, raw_height, portrait_width,
                               portrait_height, text_x, y, fitted, role, design::color::kBlack);
        }
        y += LineHeight(role) + kCardLineGap;
    };
    line(kCardLabelRole, "Continue reading");
    line(kCardTitleRole, state.title_text);
    if (!state.author_text.empty()) {
        line(kCardAuthorRole, state.author_text);
    }

    ProgressBarStyle style = {};
    style.width = text_width;
    DrawProgressBar(framebuffer, raw_width, raw_height, portrait_width, portrait_height, text_x,
                    y + kCardLineGap, CardProgress(state), style);
}


}  // namespace epaper_ui
