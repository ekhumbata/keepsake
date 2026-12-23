#ifndef LOCK_SCREEN_RUNTIME_H_
#define LOCK_SCREEN_RUNTIME_H_

#include "display_service.h"
#include "esp_err.h"

#include "ambient/ambient.h"

namespace lock_screen_runtime {

// The clock lock screen (#38). Night is "no updates": a sleeping Mochi from 23:00 to 07:00.
inline constexpr ambient::NightHours kNightHours = {23, 7};
// Locked, and Settings -> Display & sound -> Lock screen is Clock.
bool ClockActive();
// Seconds until the clock lock screen next needs repainting: the next 5-minute mark by day,
// the end of the night at night (at least 30 s). 0 when the clock isn't showing.
uint32_t SecondsUntilClockTick();
// Rebuilds the clock lock screen and repaints it while the display rests (the panel goes
// straight back to sleep). Safe from light sleep's wake path: no SD card, no Wi-Fi.
esp_err_t ClockTick();


esp_err_t Init();
// Called after each unlock (PWR tap, or waking straight past the lock screen) with the screen
// it goes back to. Runs on whichever task unlocked, so hand real work to another one. Set it
// before the first unlock.
using UnlockedHandler = void (*)(display_service::ScreenId restored_screen);
void SetUnlockedHandler(UnlockedHandler handler);
bool IsActive();
esp_err_t Show();
esp_err_t Hide();
// Like Hide(), but for waking directly out of display/light sleep while locked: wakes
// the panel straight to the restore screen in one full refresh instead of redrawing the
// lock screen first. Callers must already know the panel is currently asleep.
esp_err_t HideWaking();
esp_err_t Toggle();
esp_err_t RequestRefresh(
    display_service::RefreshMode refresh_mode = display_service::RefreshMode::kPartial);
esp_err_t SyncClockState(bool request_refresh_if_active);
// Kicks off (on its own dedicated task, never the caller's) a re-scan of the recording
// archive and recomputes the pending-todo summary shown on the lock screen: up to five
// pending todos (follow-up flagged ones first, then newest first), plus the true total
// pending count. Non-blocking -- safe to call from any task, including one with a small
// stack (an archive-changed event can fire from very different callers). Pushes the result
// into the lock screen's state once the scan completes and, if the lock screen is
// currently active, requests a partial refresh -- so by the time a user actually locks
// the device, the summary is already current rather than being computed at lock time. A
// call while a refresh is already in flight is a no-op (the pending one will see current
// state), not an error.
esp_err_t RefreshTodoSummary();

}  // namespace lock_screen_runtime

#endif  // LOCK_SCREEN_RUNTIME_H_
