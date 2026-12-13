#ifndef EPAPER_UI_CONTINUE_READING_H_
#define EPAPER_UI_CONTINUE_READING_H_

#include <cstdint>
#include <string>

#include "cover_image/cover_image.h"
#include "epaper_ui/overlay_geometry.h"

namespace epaper_ui {

// "Continue reading" (#27, #23): the book being read, with its cover, title, author and how far
// through it is. On the shelf it sits above the list; on Home it's the first thing to pick.
struct ContinueReadingState {
    bool visible = false;
    std::string title_text = {};
    std::string author_text = {};
    int progress_percent = 0;
    // Dithered cover thumbnail, at most kContinueCoverWidth x kContinueCoverHeight; empty for
    // books without one (a plain placeholder is drawn).
    cover_image::Thumbnail cover = {};

    bool operator==(const ContinueReadingState& other) const = default;
};

inline constexpr int kContinueCoverWidth = 84;
inline constexpr int kContinueCoverHeight = 126;

// The card's height for `state`: the cover, or the text column if that's taller.
int ContinueReadingHeight(const ContinueReadingState& state);
// Draws the card into `card` (cover on the left, text to its right).
void DrawContinueReading(uint8_t* framebuffer,
                         int raw_width,
                         int raw_height,
                         int portrait_width,
                         int portrait_height,
                         const UiRect& card,
                         const ContinueReadingState& state);

}  // namespace epaper_ui

#endif  // EPAPER_UI_CONTINUE_READING_H_
