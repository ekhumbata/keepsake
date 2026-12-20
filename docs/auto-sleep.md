# Auto Sleep

Auto sleep uses the QMI8658 IMU to detect inactivity, enters e-paper display
sleep first, and later enters ESP32-S3 light sleep. The current implementation is
proven on this hardware and intentionally uses direct IMU polling
instead of FIFO or IMU interrupts.

## Runtime Ownership

Auto sleep is split between policy and hardware runtime code:

- `device_sleep_service` owns the sleep state machine, inactivity timers,
  timeout validation, blocker state, and transition events.
- `firmware/main/device_sleep_runtime.cpp` owns product-specific hardware behavior:
  IMU polling, display sleep commands, ESP light-sleep entry, `ACTION` wake
  setup and blocker aggregation.
- `app_shell` remains an orchestrator. It provides settings, forwards user
  activity, supplies app-owned blocker state, and starts the runtime.

## Stages

The device moves through three stages:

- `awake`: normal app behavior.
- `display_sleeping`: the e-paper panel has entered panel sleep with its last
  content still on the glass (deliberately not blanked — see Display Sleep
  below).
- `light_sleeping`: the e-paper panel has entered panel sleep (last content
  still on the glass) and the ESP32-S3 has entered `esp_light_sleep_start()`.

Motion or user interaction wakes the display from `display_sleeping`.
`ACTION` / `GPIO0` or the PMIC interrupt wakes the ESP32-S3 from `light_sleeping`.

## Auto Power-Off (#81)

On battery, a device left alone for `CONFIG_CHRONINKLE_AUTO_SLEEP_POWER_OFF_MINUTES` (120)
switches itself off. Nothing runs during light sleep to count that, so `EnterLightSleep()`
arms `esp_sleep_enable_timer_wakeup()` for the time still to go (the limit minus the
service's `inactive_seconds`, at least 60 s), only when the PMIC reports no VBUS right then.
On a timer wake it re-checks VBUS live from the PMIC (power_service's status is a cached poll)
and the sleep blockers, then calls the app's `AutoPowerOffHandler`, which is
`power_service::RequestShutdown()` with no screen change: the e-paper keeps the lock screen.
If it was plugged in meanwhile (or the power-off fails) the runtime goes straight back into
light sleep without the timer, so it doesn't repaint at night, and wakes normally on a button.
Any other wake (button, PMIC interrupt such as a USB plug) is an ordinary wake, and the next
light sleep re-arms from the new idle time.

## Audio Off While Asleep (#57)

Right before `esp_light_sleep_start()` the runtime calls `waveshare_board::SetAudioSleeping
(true)`: the ES8311 codec device is closed (the chip powers down and the I2S channels, and so
MCLK, stop) after the NS4150B amp's enable goes low. On the way out it reopens the codec with
the same input/output state, volume and mute, and enables the amp last. Read/Write hold a shared
lock for the whole transfer, so the close waits for a sound still being written. Only light
sleep does this; the per-sound PA toggling rejected earlier (it clipped cues) is not back.

## Clock Lock Screen Ticks (#38)

With Settings -> Display & sound -> Lock screen on Clock, the lock screen repaints itself on
every 5-minute mark by day and once at the end of the night (`lock_screen_runtime::
SecondsUntilClockTick()`, night 23:00-07:00 with no updates). `lock_screen_runtime::ClockTick()`
rebuilds the state and calls `display_service::RepaintWhileAsleep()`: a fast full refresh (the
panel's deep sleep drops its RAM) and straight back into panel sleep.

- Display resting: `RestDisplay()` arms a one-shot `esp_timer`; its callback queues
  `Action::kClockTick` on the auto-sleep task, which ticks and re-arms.
- Light sleep: esp_timer can't run, so `EnterLightSleep()` adds a timer wake for the next tick.
  A clock wake ticks and goes straight back to sleep (no Wi-Fi, SD remount or buttons).
- Auto power-off is skipped while the clock shows: a switched-off clock shows the wrong time.

## Auto-Lock (#190)

`device_sleep_service::SetAutoLockTimeoutSeconds()` (from Settings -> Display & sound ->
Auto-lock, stored by `app_state_service`, default 10 min, 0 = never) adds one more threshold on
the same inactivity clock as the sleep stages. When it elapses, the monitor tick dispatches
`Action::kAutoLock` once per idle stretch (it remembers the `s_inactivity_started_us` it fired
for). The stage doesn't change. The check runs before the light-sleep one, so a lock due at the
same moment paints first and light sleep follows a tick later; it never fires from
`light_sleeping`.

`device_sleep_runtime` hands the action to the app's `AutoLockHandler` (`app_shell`'s
`HandleAutoLock`): skipped while already locked, during onboarding, a shutdown prompt or USB
drive mode; otherwise it clears any select modal/keyboard and calls
`lock_screen_runtime::Show()`, with no lock sound. `Show()` paints through
`WakeDisplayToScreen`, which wakes a resting panel. From `awake`, `Show()`'s own
`ForceDisplaySleep()` rests it; from `display_sleeping` (the usual case: the screen rests at 3
min, the lock comes at 10) `ForceDisplaySleep()` is a no-op, so the runtime runs the
display-sleep sequence (`RestDisplay()`) again itself.

## Lock Screen Forces Display Sleep

Locking the device (`lock_screen_runtime::Show()`, wired to the `PWR`
short-press gesture) calls `device_sleep_service::ForceDisplaySleep()` right
after the lock screen is shown, tagged with `TransitionReason::kLockScreen`.
From `Stage::kAwake`, and only while auto-sleep and the display-sleep stage
are both enabled, this transitions straight to `display_sleeping` by
dispatching the same `Action::kEnterDisplaySleep` event (and therefore the
same hardware sequence) a normal inactivity timeout would, just without the
wait. This exists so a locked device carried in a pocket/bag goes dark right
away instead of sitting lit for the full display-sleep timeout window.

Light sleep is deliberately *not* forced along with it — it still follows
its own configured `light_sleep_timeout_seconds` from the moment of
locking (`ForceDisplaySleep()` arms the inactivity clock itself, so the
normal monitor tick carries it into `light_sleeping` without needing a
fresh stillness detection first). Forcing light sleep on every lock would
mean paying its cost (Wi-Fi teardown/reassociation, plus a forced SD-card
remount on wake — see Light Sleep below) on every quick lock/unlock cycle,
not just on a lock that's actually left alone long enough to matter.

Because of this, while the lock screen is active, `firmware/main/
device_sleep_runtime.cpp`'s motion classifier drops
motion-sourced wake notifications instead of forwarding them to
`device_sleep_service::NotifyMotionDetected()`. This matters for two
reasons: it stops IMU noise from carrying the locked device from waking
`display_sleeping` straight back to `awake` (per `motion_wake_enabled`
below), and — since *any* call into `NotifyUserActivity()` unconditionally
resets the inactivity clock armed above, regardless of whether it causes a
wake — it stops that same jostling from continually restarting the
light-sleep countdown and preventing it from ever elapsing. Only a real
button press wakes a locked+asleep device — the `PWR` key's
`power_key_runtime.cpp::ConsumeAsWake()` (and, for `ACTION`, the
wake-gesture suppression described in Light Sleep below) means that first
press doesn't also run its normal action a second time.

### Waking a locked device goes straight to the restore screen

A `PWR` press that wakes a locked+asleep device also unlocks it straight to
the restore screen (usually Home) in the same refresh, rather than just
redrawing the lock screen and requiring a second, separate press to
actually unlock. `ConsumeAsWake()` calls `device_sleep_runtime::
RequestUnlockOnWake()` before the `NotifyUserActivity()` that wakes the
device, which sets a one-shot flag consumed by whichever wake path actually
runs — `WakeDisplayRespectingLock()` for a display-sleep wake, or
`RecoverDisplayRespectingLock()` for a light-sleep wake — both in
`firmware/main/device_sleep_runtime.cpp`. If the flag is set (and the lock screen is
still active), that path calls `lock_screen_runtime::HideWaking()`
instead of the plain `WakeDisplay()`/`RecoverAfterLightSleep()`, which in
turn calls the new `display_service::WakeDisplayToScreen()` to set the
current screen and wake the panel in one atomic, single-refresh operation
(see that function's declaration for why: doing it as two separate calls —
change the screen, then wake — races between the async display command
queue and this direct wake path, with no ordering guarantee between them).

The flag is scoped to the specific press that requested it (consumed on
first use) so that a *different* wake source — most notably the `ACTION`
button, which is also a light-sleep wake source but has no lock-toggle
meaning — still just wakes to the lock screen rather than silently
unlocking. For the light-sleep case specifically, the interrupt-decoding
task that calls `ConsumeAsWake()` runs at a lower priority
(`kInterruptTaskPriority` = 2 in `axp2101.cc`) than the auto-sleep task
running the light-sleep wake/restore sequence (`kPriorityAppSleep` = 4), so
in practice that sequence normally finishes — and `RecoverDisplayRespectingLock()`
normally already ran — before `ConsumeAsWake()` gets scheduled to set the
flag; the end result is still correct (the existing `ConsumeAsWake()` /
`HandlePowerKeyPress()` path notices the device is already awake and runs
the normal lock-toggle handler instead), just via a redraw-then-redraw
rather than the single clean refresh the display-sleep case gets.

## IMU Inactivity Detection

The runtime samples `imu_service::ReadSample(...)` every `200 ms` and compares
the latest accelerometer sample against the previous sample. Accelerometer
values are converted from `g` to `mg` before applying thresholds.

Current validated thresholds:

- Motion starts when the axis-delta sum is at least `60 mg`.
- Motion also starts when the largest single-axis delta is at least `25 mg`.
- Stillness requires the axis-delta sum to stay at or below `20 mg`.
- Stillness also requires the largest single-axis delta to stay at or below
  `8 mg`.
- No-motion is armed only after a continuous `2 s` stillness window.

These values were validated on-device. Normal table vibration did not require
threshold changes, and picking up the device wakes the display promptly.

## Display Sleep

After the configured display-sleep timeout has elapsed during a no-motion
period, the runtime asks `display_service` to enter display sleep.

The display sequence is:

1. Repaint the status bar with the sleep indicator (a small partial refresh;
   this is the only pixel change made for sleep).
2. Put the e-paper panel into sleep (`panel.Sleep()`, the SSD1677 deep-sleep
   command) without otherwise touching the framebuffer.
3. Leave the panel asleep, with its last screen content still on the glass,
   until motion or user interaction wakes it.

This is intentional, not a shortcut: e-paper holds its image with no power
once the panel is asleep, so a frozen screen (plus the sleep indicator) shows
at a glance that the device is powered down but still holding state, which is
more useful than a blank screen that looks indistinguishable from "off" or
"broken." It also costs no extra refresh cycle against the panel's ghosting
budget (see `kMaxPartialRefreshesBeforeFlush` in
`firmware/components/drivers/epaper_panel/ssd1677_driver.cpp`).

Motion or user interaction wakes the display and restores the app surface
with a full refresh.

## Light Sleep

After the configured light-sleep timeout has elapsed during the same no-motion
period, the runtime enters ESP32-S3 light sleep.

There is no power latch to protect on this board -- the AXP2101 holds the rails
across light sleep on its own, which removes the Sticky's whole `PWR_HOLD` /
`PWR_LOCK` sleep-GPIO problem.

One protection does carry over: `ACTION` / `GPIO0` is both a light-sleep wake
source and the app's record button. The runtime arms wake-only suppression before
calling `esp_light_sleep_start()` so the wake-causing press cannot leak into
`app_shell` and arm a recording. The suppression is cleared by the matching
release/click event after wake, or by a timeout if that event never arrives.

The AXP2101 interrupt line (`GPIO38`) is the second wake source, which is how a
`PWR` press wakes the board.

The light-sleep sequence is:

1. Configure `ACTION` / `GPIO0` as an input with pull-up.
2. Wait for `ACTION` / `GPIO0` to be released/high.
3. Arm `ACTION` / `GPIO0` and the PMIC IRQ / `GPIO38` as active-low
   `gpio_wakeup_enable` light-sleep wake sources (not EXT1: this board uses the
   light-sleep GPIO-wake path, which leaves the pads on the digital peripheral).
4. Stop Wi-Fi (`wifi_service::PrepareForLightSleep()`), so the radio doesn't
   stay fully associated for the whole light-sleep window (often hours, or until the
   2-hour auto power-off on battery) — `wifi_service` otherwise never enters any power-save mode.
   `RecoverAfterLightSleep()` reconnects with the same station credentials on
   wake.
5. Repaint the status bar with the sleep indicator (partial refresh) — by this
   point it also reflects Wi-Fi being stopped.
6. Put the e-paper panel into sleep, leaving its last content on the glass
   (see Display Sleep above — deliberate, not a blank screen).
7. Re-check the sleep blockers (`GetAutoSleepBlocker`) immediately before the
   point of no return, aborting entry (and unwinding the Wi-Fi stop and
   display transition above) if something started during the steps above —
   most notably audio playback, since `WaitForPowerButtonReleased` alone can
   poll for up to 5s.
8. Suspend the button-service polling timer, so light sleep's clock jump cannot
   replay a burst of missed ticks and destroy click classification on wake.
9. Call `esp_light_sleep_start()`.
10. On wake, disarm the GPIO wake sources, restore the `ACTION` pad, and resume
    button polling before anything slow runs.
11. Commit the wake transition immediately, without queueing a second wake event.
12. Consume the wake-causing power-button event as wake-only.
13. Restore the display with a forced full refresh, and reconnect Wi-Fi if it
    didn't survive the sleep, even if software state has already moved back
    to awake.

Normal awake-state power-button interactions remain available outside the
light-sleep wake path. Today that means a short press of the
`PWR` key toggles the lock screen, while a ~1s `PWR` hold opens the shutdown
confirmation. Both arrive as AXP2101 interrupts rather than GPIO button events
chord and then requires explicit confirmation through the global shutdown
modal.

## Sleep Blockers

Auto sleep is blocked during workflows where sleeping would interrupt active
work or make hardware state harder to reason about.

Current blockers:

- recording active (a tagged note or a voice note: both use the one recorder)
- recording armed
- recording saving or exporting
- audio playback (a voice note's Play, the tagged notes' post-recording review
  replay, and the Details page's Play action) — re-checked immediately before `esp_light_sleep_start()`, not
  just when the sleep timer first decides to enter light sleep
- shutdown pending, including the shutdown confirmation modal
- display refresh active
- app-declared storage write activity
- Wi-Fi access-point setup mode
- SNTP time sync in progress

Plain USB power does not block auto sleep.

During SD format, `storage_service::IsWriteBusy()` raises the `storage_write`
blocker. That keeps the sleep state machine from entering display sleep or
light sleep in the middle of the format operation. IMU motion polling still
continues during that time, but it reads the QMI8658 over the shared sensor
I2C bus and does not contend with the MicroSD card (SDMMC) or the e-paper panel
(its own SPI3 bus). Motion logs during formatting are therefore expected and
are not, by themselves, evidence that the SD format path is being interrupted.

## Configuration

The build-time settings live under `Chroninkle Settings`:

- `CONFIG_CHRONINKLE_AUTO_SLEEP_DISPLAY_SLEEP_TIMEOUT_SECONDS`
- `CONFIG_CHRONINKLE_AUTO_SLEEP_LIGHT_SLEEP_TIMEOUT_SECONDS`
- `CONFIG_CHRONINKLE_AUTO_SLEEP_POWER_OFF_MINUTES`

The auto-lock time is a runtime setting (Settings -> Display & sound -> Auto-lock, stored by
`app_state_service`), not a Kconfig option.

Current defaults:

- display sleep: `180 s` (3 minutes)
- light sleep: `600 s` (10 minutes), or the auto-lock time if that's longer
- auto power-off: `120 min` on battery (`CONFIG_CHRONINKLE_AUTO_SLEEP_POWER_OFF_MINUTES`)

Set either timeout to `0` to disable that stage. When both stages are enabled,
the light-sleep timeout must be greater than or equal to the display-sleep
timeout.

## Logging

The runtime logs the resolved auto-sleep settings at startup, motion and
no-motion detection, blocker changes, stage transitions, display sleep/wake
actions, light-sleep entry, and light-sleep wake cause after
light sleep. These logs were used for on-device validation and should stay
stable enough for future hardware testing.

## Deferred FIFO And Shared ISR Plan

FIFO-backed sampling and IMU interrupt handling are intentionally deferred.
The current `200 ms` polling approach is simple, debuggable, responsive enough,
and does not require sharing `GPIO7` between two interrupt sources.

FIFO should be revisited only if one of these becomes true:

- polling consumes too much power
- short motion bursts are missed
- I2C traffic becomes a problem
- smoother motion history is needed for a future feature

IMU interrupt handling should be revisited only if one of these becomes true:

- motion wake needs to work from ESP light sleep
- pickup wake latency needs to be lower than the polling interval
- hardware measurements show polling should be replaced
- another feature needs IMU activity, inactivity, FIFO watermark, orientation,
  tap, or data-ready interrupts

The QMI8658 IMU shares the sensor I2C bus with the PMIC and RTC. If the IMU
interrupt path is added later, neither `power_service` nor `imu_service` should
claim `GPIO7` independently. Add one shared-line owner that:

- owns the `GPIO7` ISR
- keeps the ISR minimal
- defers all I2C work to a task
- checks and logs PMIC interrupt state without losing existing diagnostics
- checks and logs IMU interrupt source or FIFO state
- identifies which source asserted the shared line
- preserves current auto-sleep behavior until the new interrupt path is proven
