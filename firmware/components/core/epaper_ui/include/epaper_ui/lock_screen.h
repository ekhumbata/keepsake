#ifndef EPAPER_UI_LOCK_SCREEN_H_
#define EPAPER_UI_LOCK_SCREEN_H_

#include <memory>
#include <string>
#include <vector>

#include "cover_image/cover_image.h"
#include "epaper_ui/status_bar.h"

struct EmbeddedImageAsset;

namespace epaper_ui {

// The ambient variant (#38): a clock instead of a photo. By day a big clock, the date, the
// weather, the indoor climate and this month; at night a sleeping Mochi and the date, without
// the clock (night is "no updates").
struct LockScreenAmbient {
    bool enabled = false;
    bool night = false;
    std::string clock_text = {};    // "9:41"
    std::string weather_text = {};  // "8C, light rain"; empty: no line
    std::string range_text = {};    // "High 9C, low 3C"
    std::string indoor_text = {};   // "Inside 21C, 45%"
    int year = 0;                   // the calendar; month 0 = none
    int month = 0;
    int today = 0;
    std::string night_note = {};    // "Tomorrow: water the fern"
    const EmbeddedImageAsset* mascot = nullptr;
};

struct LockScreenState {
    std::string weekday_text = {};
    std::string date_text = {};
    // The top few pending todos, already selected and prioritized (follow-up flagged ones
    // first) by the caller. Full transcript text, untruncated -- DrawLockScreen wraps and
    // caps each one to fit.
    std::vector<std::string> pending_todo_titles = {};
    // True total count of pending todos, which may be larger than pending_todo_titles.size().
    int pending_todo_count = 0;
    // False with the tagged voice notes off (#193): no todo list, just the day and date, large
    // and centred.
    bool shows_todos = true;
    LockScreenAmbient ambient = {};
    // Set when the lock screen shows a photo (#148): the prepared 1-bit photo, full screen,
    // with the status row and the lock icon on top. Null = todos.
    std::shared_ptr<const cover_image::Thumbnail> photo = {};
};

void DrawLockScreen(uint8_t* framebuffer,
                    int raw_width,
                    int raw_height,
                    int portrait_width,
                    int portrait_height,
                    const LockScreenState& state,
                    const StatusBarState& status_state);

}  // namespace epaper_ui

#endif  // EPAPER_UI_LOCK_SCREEN_H_
