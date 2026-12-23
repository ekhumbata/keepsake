#ifndef DEVICE_SLEEP_RUNTIME_H_
#define DEVICE_SLEEP_RUNTIME_H_

#include <cstdint>

#include "button_service.h"
#include "esp_err.h"

namespace device_sleep_runtime {

using ShutdownPendingProvider = bool (*)(void* context);
// Locks the device when it's been idle for the auto-lock time (#190). The app decides whether
// now is a good moment (not during onboarding or a shutdown prompt) and shows the lock screen;
// the runtime then puts the panel back to sleep if it was resting.
using AutoLockHandler = void (*)(void* context);

struct AutoSleepSettings {
    bool enabled = true;
    uint32_t display_sleep_timeout_seconds = 30;
    uint32_t light_sleep_timeout_seconds = 90;
    bool motion_wake_enabled = true;
    bool interaction_wake_enabled = true;
};

void SetShutdownPendingProvider(ShutdownPendingProvider provider, void* context);
void SetAutoLockHandler(AutoLockHandler handler, void* context);

// Auto power-off (#81): on battery, a device left alone for `seconds` (no buttons, no motion)
// switches itself off. Light sleep sets a timer wake for the moment it falls due; at that wake,
// if it's still on battery, the handler switches the board off (it doesn't return when that
// works). Plugged in, it just keeps sleeping. 0 turns it off.
using AutoPowerOffHandler = void (*)(void* context);
void SetAutoPowerOff(uint32_t seconds, AutoPowerOffHandler handler, void* context);
// 0 = never. Takes effect straight away (Settings -> Display & sound -> Auto-lock).
void SetAutoLockMinutes(uint8_t minutes);
esp_err_t StartAutoSleep(const AutoSleepSettings& settings);
esp_err_t StartMotionPolling();
void NotifyUserActivity();

// Marks the POWER_OK press that is waking the device so it only wakes.
//
// Every event that press produces is swallowed by ConsumeWakeOnlyPowerButtonEvent
// until the gesture resolves, with one deliberate exception: DOUBLE_CLICK is let
// through, so waking and toggling the lock screen stays a single gesture. Armed by
// the light-sleep exit path and by the display-sleep wake in app_shell.
void ArmPowerButtonWakeGesture(const char* reason);
bool ConsumeWakeOnlyPowerButtonEvent(const button_service::ButtonEventInfo& event);

// Marks the display/light-sleep wake this triggers as also authorized to unlock
// straight to the restore screen (e.g. Home) in the same refresh, instead of the
// default of just waking the display back up on whatever it already showed (the lock
// screen). Call immediately before the NotifyUserActivity()/wake that this same press
// causes. Scoped to the specific press that requested it (consumed by the next wake
// action dispatch) so that only the deliberate lock/unlock gesture -- not some other
// wake source, such as the ACTION button also being a light-sleep wake source -- skips
// straight past the lock screen.
void RequestUnlockOnWake();

// Board tests (#231): enters light sleep now and wakes `milliseconds` later the way a person's
// press would (same restore, still locked if it was). False if something keeps it awake.
bool TestLightSleep(uint32_t milliseconds);

}  // namespace device_sleep_runtime

#endif  // DEVICE_SLEEP_RUNTIME_H_
