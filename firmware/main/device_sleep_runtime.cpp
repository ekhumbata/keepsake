#include "device_sleep_runtime.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <mutex>

#include "device_sleep_service.h"
#include "display_service.h"
#include "driver/gpio.h"
#include "esp_check.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_timer.h"
#include "chroninkle_task_config.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "imu_service.h"
#include "lock_screen_runtime.h"
#include "ota_service.h"
#include "recording_service.h"
#include "status_bar_runtime.h"
#include "waveshare_board_config.h"
#include "playback_service.h"
#include "power_log_runtime.h"
#include "axp2101.h"
#include "waveshare_board.h"
#include "storage_service.h"
#include "timezone_service.h"
#include "wifi_service.h"

namespace device_sleep_runtime {
namespace {

constexpr const char* kTag = "DeviceSleepRuntime";
constexpr TickType_t kMotionPollInterval = pdMS_TO_TICKS(200);
constexpr int64_t kStillWindowUs = 2 * 1000 * 1000;
constexpr float kMotionStartSumDeltaMg = 60.0f;
constexpr float kMotionStartMaxAxisDeltaMg = 25.0f;
constexpr float kStillSumDeltaMg = 20.0f;
constexpr float kStillMaxAxisDeltaMg = 8.0f;
constexpr uint32_t kMotionTaskStackWords = 4096;
// 8 KB (#199): it renders the lock screen (auto-lock, clock ticks, light-sleep restore).
constexpr uint32_t kAutoSleepTaskStackWords = 8192;
constexpr size_t kAutoSleepEventQueueDepth = 8;
constexpr TickType_t kPowerButtonReleasePollDelay = pdMS_TO_TICKS(20);
constexpr uint32_t kPowerButtonReleaseStableSamples = 10;
constexpr uint32_t kPowerButtonReleaseMaxSamples = 250;
// Upper bound on how long a wake gesture may keep FN suppressed. A press -> release ->
// double-click-window sequence resolves well inside this; the deadline only exists so a
// gesture whose terminal event never arrives (a triple tap emits neither SINGLE_CLICK nor
// DOUBLE_CLICK) cannot strand the suppression forever.
constexpr int64_t kWakeGestureTimeoutUs = 2 * 1000 * 1000;

enum class MotionState {
    kUnknown,
    kMoving,
    kStill,
};

struct AccelSampleMg {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    uint32_t timestamp_ms = 0;
};

TaskHandle_t s_auto_sleep_task = nullptr;
QueueHandle_t s_auto_sleep_event_queue = nullptr;
TaskHandle_t s_motion_task = nullptr;
std::mutex s_motion_mutex;
std::mutex s_shutdown_provider_mutex;
ShutdownPendingProvider s_shutdown_pending_provider = nullptr;
void* s_shutdown_pending_context = nullptr;
std::atomic<AutoLockHandler> s_auto_lock_handler = nullptr;
std::atomic<void*> s_auto_lock_context = nullptr;
std::atomic<uint32_t> s_auto_power_off_seconds = 0;
// The clock lock screen's repaint timer while the display rests (#38). Light sleep can't run
// esp_timer callbacks, so it uses its own timer wake instead (EnterLightSleep).
esp_timer_handle_t s_clock_tick_timer = nullptr;
std::atomic<AutoPowerOffHandler> s_auto_power_off_handler = nullptr;
std::atomic<void*> s_auto_power_off_context = nullptr;
std::atomic<bool> s_wake_gesture_active = false;
std::atomic<bool> s_wake_gesture_long_press = false;
std::atomic<int64_t> s_wake_gesture_deadline_us = 0;
std::atomic<bool> s_unlock_on_wake_requested = false;
std::atomic<uint32_t> s_test_sleep_ms = 0;  // TestLightSleep(): the next sleep's length
bool s_have_last_motion_sample = false;
AccelSampleMg s_last_motion_sample = {};
int64_t s_quiet_started_us = 0;
MotionState s_motion_state = MotionState::kUnknown;
unsigned s_consecutive_read_errors = 0;

const char* ButtonEventName(button_service::ButtonEvent event)
{
    switch (event) {
        case button_service::ButtonEvent::kPressDown:
            return "PRESS_DOWN";
        case button_service::ButtonEvent::kPressUp:
            return "PRESS_UP";
        case button_service::ButtonEvent::kPressRepeat:
            return "PRESS_REPEAT";
        case button_service::ButtonEvent::kSingleClick:
            return "SINGLE_CLICK";
        case button_service::ButtonEvent::kDoubleClick:
            return "DOUBLE_CLICK";
        case button_service::ButtonEvent::kLongPressStart:
            return "LONG_PRESS_START";
        case button_service::ButtonEvent::kLongPressUp:
            return "LONG_PRESS_UP";
        default:
            return "UNKNOWN";
    }
}

const char* WakeupCauseName(esp_sleep_wakeup_cause_t cause)
{
    switch (cause) {
        case ESP_SLEEP_WAKEUP_GPIO:
            return "gpio";
        case ESP_SLEEP_WAKEUP_TIMER:
            return "timer";
        case ESP_SLEEP_WAKEUP_EXT1:
            return "ext1";
        case ESP_SLEEP_WAKEUP_UNDEFINED:
            return "undefined";
        default:
            return "other";
    }
}

bool IsShutdownPending()
{
    ShutdownPendingProvider provider = nullptr;
    void* context = nullptr;
    {
        std::lock_guard<std::mutex> lock(s_shutdown_provider_mutex);
        provider = s_shutdown_pending_provider;
        context = s_shutdown_pending_context;
    }

    return provider != nullptr && provider(context);
}

device_sleep_service::BlockerReason GetAutoSleepBlocker(void*)
{
    if (IsShutdownPending()) {
        return device_sleep_service::BlockerReason::kShutdownPending;
    }

    if (recording_service::IsInitialized()) {
        const recording_service::UiState recording_state = recording_service::GetUiState();
        if (recording_state.saving || recording_state.exporting) {
            return device_sleep_service::BlockerReason::kRecordingSaving;
        }
        if (recording_state.armed || recording_state.recording) {
            return device_sleep_service::BlockerReason::kRecordingActive;
        }
    }

    // Clip playback runs with no user input for up to the clip's length -- the tagged notes'
    // review-after-recording replay, the Details page's play action and a voice note's Play
    // (#207). None of them touches recording state, so without this the sleep timer would keep
    // counting through it.
    if (playback_service::IsPlaying()) {
        return device_sleep_service::BlockerReason::kAudioPlayback;
    }

    if (storage_service::IsWriteBusy()) {
        return device_sleep_service::BlockerReason::kStorageWrite;
    }

    if (wifi_service::IsAccessPointMode()) {
        return device_sleep_service::BlockerReason::kWifiAccessPoint;
    }

    if (timezone_service::IsSyncInProgress()) {
        return device_sleep_service::BlockerReason::kTimeSync;
    }

    if (display_service::IsRefreshInProgress()) {
        return device_sleep_service::BlockerReason::kDisplayRefresh;
    }

    return device_sleep_service::BlockerReason::kNone;
}

void HandleAutoSleepEvent(const device_sleep_service::Event& event, void*)
{
    if (s_auto_sleep_event_queue == nullptr) {
        ESP_LOGW(kTag, "Auto-sleep event dropped; queue unavailable");
        return;
    }

    if (xQueueSend(s_auto_sleep_event_queue, &event, 0) != pdPASS) {
        ESP_LOGW(kTag, "Auto-sleep event dropped; queue full");
    }
}

void LogLightSleepPins(const char* phase)
{
    ESP_LOGI(kTag,
             "Light-sleep %s pins: FN(GPIO%d)=%d PMIC_IRQ(GPIO%d)=%d",
             phase,
             WAVESHARE_BUTTON_ACTION_PIN,
             gpio_get_level(WAVESHARE_BUTTON_ACTION_PIN),
             WAVESHARE_PMIC_IRQ_PIN,
             gpio_get_level(WAVESHARE_PMIC_IRQ_PIN));
}

esp_err_t ConfigurePowerButtonWakeInput(const char* context)
{
    ESP_LOGI(kTag, "Light-sleep wake input config begin: %s", context);
    gpio_config_t power_button_config = {};
    power_button_config.pin_bit_mask = 1ULL << WAVESHARE_BUTTON_ACTION_PIN;
    power_button_config.mode = GPIO_MODE_INPUT;
    power_button_config.pull_up_en = GPIO_PULLUP_ENABLE;
    power_button_config.pull_down_en = GPIO_PULLDOWN_DISABLE;
    power_button_config.intr_type = GPIO_INTR_DISABLE;

    const esp_err_t err = gpio_config(&power_button_config);
    if (err != ESP_OK) {
        ESP_LOGW(kTag, "Configure POWER_OK %s input failed: %s",
                 context, esp_err_to_name(err));
    } else {
        LogLightSleepPins("after POWER_OK input config");
    }
    return err;
}

// Waveshare has no self-hold latch to preserve during sleep (the AXP2101 keeps the
// rails up), so light sleep just arms GPIO wake sources: a press of the FN button
// or an AXP2101 power-key IRQ, both active-low. Uses the light-sleep GPIO-wake path
// (the digital domain stays powered), not RTC ext1.
esp_err_t ArmLightSleepGpioWake()
{
    if (Axp2101* pmic = waveshare_board::GetPmic(); pmic != nullptr) {
        pmic->SuspendInterrupt();  // until DisarmLightSleepGpioWake(): the pin becomes level-triggered
    }
    ESP_RETURN_ON_ERROR(
        gpio_wakeup_enable(WAVESHARE_BUTTON_ACTION_PIN, GPIO_INTR_LOW_LEVEL), kTag,
        "enable FN light-sleep wake failed");
    ESP_RETURN_ON_ERROR(
        gpio_wakeup_enable(WAVESHARE_PMIC_IRQ_PIN, GPIO_INTR_LOW_LEVEL), kTag,
        "enable PMIC-IRQ light-sleep wake failed");
    ESP_RETURN_ON_ERROR(esp_sleep_enable_gpio_wakeup(), kTag,
                        "enable GPIO light-sleep wake source failed");
    ESP_LOGI(kTag, "Light-sleep GPIO wake armed: FN(GPIO%d) + PMIC_IRQ(GPIO%d), any-low",
             WAVESHARE_BUTTON_ACTION_PIN, WAVESHARE_PMIC_IRQ_PIN);
    return ESP_OK;
}

void DisarmLightSleepGpioWake()
{
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_GPIO);
    gpio_wakeup_disable(WAVESHARE_BUTTON_ACTION_PIN);
    gpio_wakeup_disable(WAVESHARE_PMIC_IRQ_PIN);
    if (Axp2101* pmic = waveshare_board::GetPmic(); pmic != nullptr) {
        pmic->ResumeInterrupt();  // back to edges, or the next PWR tap restarts the board (#231)
    }
}

esp_err_t WaitForPowerButtonReleased()
{
    ESP_LOGI(kTag, "Light-sleep POWER_OK release wait begin");
    uint32_t stable_high_samples = 0;
    for (uint32_t sample = 0; sample < kPowerButtonReleaseMaxSamples; ++sample) {
        const int level = gpio_get_level(WAVESHARE_BUTTON_ACTION_PIN);
        if (level == 1) {
            ++stable_high_samples;
            if (stable_high_samples >= kPowerButtonReleaseStableSamples) {
                ESP_LOGI(kTag,
                         "Light-sleep POWER_OK released: stable_samples=%lu "
                         "elapsed_ms=%lu",
                         static_cast<unsigned long>(stable_high_samples),
                         static_cast<unsigned long>(
                             (sample + 1) * kPowerButtonReleasePollDelay *
                             portTICK_PERIOD_MS));
                LogLightSleepPins("after POWER_OK release wait");
                return ESP_OK;
            }
        } else {
            stable_high_samples = 0;
        }
        vTaskDelay(kPowerButtonReleasePollDelay);
    }

    ESP_LOGW(kTag, "POWER_OK stayed active; light sleep not armed");
    return ESP_ERR_TIMEOUT;
}

// Consumes the request set by RequestUnlockOnWake(), if any. Only the specific press
// that requested it should skip past the lock screen -- e.g. the ACTION button is also
// a light-sleep wake source, and a wake it causes must still leave the lock screen
// showing rather than silently unlocking to Home.
bool ConsumeUnlockOnWakeRequest()
{
    return s_unlock_on_wake_requested.exchange(false, std::memory_order_relaxed) &&
           lock_screen_runtime::IsActive();
}

// An authorized wake while the lock screen is showing must land on the restore screen
// (usually Home), not redraw the lock screen and require a second press to actually
// unlock -- WakeDisplayToScreen does that in one refresh instead of two (see its
// declaration).
esp_err_t WakeDisplayRespectingLock()
{
    return ConsumeUnlockOnWakeRequest() ? lock_screen_runtime::HideWaking()
                                        : display_service::WakeDisplay();
}

esp_err_t RecoverDisplayRespectingLock()
{
    return ConsumeUnlockOnWakeRequest() ? lock_screen_runtime::HideWaking()
                                        : display_service::RecoverAfterLightSleep();
}

esp_err_t RestoreAfterLightSleep()
{
    ESP_LOGI(kTag, "Light-sleep restore begin");
    LogLightSleepPins("before restore");
    esp_err_t err = RecoverDisplayRespectingLock();
    // The SDMMC card loses its state across light sleep; remount it so the first
    // post-wake read doesn't hit a stale card (sdmmc 0x107 timeout).
    const esp_err_t storage_err = storage_service::RecoverAfterLightSleep();
    if (storage_err != ESP_OK && storage_err != ESP_ERR_INVALID_STATE) {
        ESP_LOGW(kTag, "Storage recovery after light sleep failed: %s",
                 esp_err_to_name(storage_err));
    }
    if (wifi_service::IsBusy() || wifi_service::IsConnected() || wifi_service::HasSavedCredentials() ||
        wifi_service::IsAccessPointMode()) {
        wifi_service::RecoverAfterLightSleep();
    }
    LogLightSleepPins("after restore");
    ESP_LOGI(kTag, "Light-sleep restore done: display_err=%s",
             esp_err_to_name(err));
    return err;
}

esp_err_t AbortLightSleepEntry(esp_err_t err, const char* reason)
{
    ESP_LOGW(kTag, "Aborting light sleep entry: %s: %s",
             reason, esp_err_to_name(err));
    DisarmLightSleepGpioWake();
    status_bar_runtime::SetSleepIndicatorVisible(false);
    const esp_err_t status_bar_err = status_bar_runtime::UpdateDisplayState();
    if (status_bar_err != ESP_OK) {
        ESP_LOGW(kTag, "Status bar reset after light-sleep abort failed: %s",
                 esp_err_to_name(status_bar_err));
    }

    const bool wake_committed =
        device_sleep_service::NotifyLightSleepWake(device_sleep_service::TransitionReason::kNone);
    if (!wake_committed) {
        ESP_LOGW(kTag, "Light-sleep abort did not transition service state");
    }

    const esp_err_t restore_err = RestoreAfterLightSleep();
    if (restore_err != ESP_OK) {
        ESP_LOGW(kTag, "Display restore after light-sleep abort failed: %s",
                 esp_err_to_name(restore_err));
    }
    return err;
}

// Set by a timer wake that didn't switch off (USB plugged in by then), so the re-entered sleep
// waits for a person rather than waking again by timer. Only touched by the app_sleep task.
bool s_auto_power_off_skipped_this_sleep = false;

// USB power, read from the PMIC now (power_service's status is a cached poll, hours old after
// a sleep). Unknown counts as plugged in, which only ever means "don't switch off".
bool UsbPowerPresent()
{
    Axp2101* pmic = waveshare_board::GetPmic();
    return pmic == nullptr || pmic->isVbusGood();
}

// The time until auto power-off falls due, counted from when the device was last used, if it
// should be armed for this sleep: enabled, on battery, and not already skipped this sleep.
bool AutoPowerOffDelay(uint64_t* out_delay_us)
{
    const uint32_t power_off_seconds = s_auto_power_off_seconds.load();
    if (power_off_seconds == 0 || s_auto_power_off_handler.load() == nullptr ||
        s_auto_power_off_skipped_this_sleep) {
        return false;
    }
    if (lock_screen_runtime::ClockActive()) {
        return false;  // a switched-off clock would show the wrong time (#38)
    }
    if (UsbPowerPresent()) {
        return false;  // plugged in (or unknown): light sleep only, as before
    }
    const uint32_t idle_seconds = device_sleep_service::GetSnapshot().runtime.inactive_seconds;
    const uint32_t remaining =
        power_off_seconds > idle_seconds ? power_off_seconds - idle_seconds : 0;
    // At least a minute, so a late arm can't turn into an instant wake loop.
    *out_delay_us = static_cast<uint64_t>(std::max<uint32_t>(remaining, 60U)) * 1000000ULL;
    ESP_LOGI(kTag, "Auto power-off armed: in %us (idle %us)", static_cast<unsigned>(remaining),
             static_cast<unsigned>(idle_seconds));
    return true;
}

void RunAutoPowerOff()
{
    if (UsbPowerPresent()) {
        ESP_LOGI(kTag, "Auto power-off skipped: plugged in");
        return;
    }
    if (GetAutoSleepBlocker(nullptr) != device_sleep_service::BlockerReason::kNone) {
        ESP_LOGI(kTag, "Auto power-off skipped: busy");
        return;
    }
    const AutoPowerOffHandler handler = s_auto_power_off_handler.load();
    if (handler != nullptr) {
        ESP_LOGW(kTag, "Auto power-off: left alone too long on battery, switching off");
        handler(s_auto_power_off_context.load());
    }
}

esp_err_t EnterLightSleep()
{
    ESP_LOGI(kTag, "Light-sleep entry begin");
    LogLightSleepPins("entry");

    // A downloaded update starts now, while nobody's using the device, instead of the sleep
    // (#40). It restarts without the start-up sound; this doesn't return.
    if (ota_service::RestartIfUpdateReady()) {
        return ESP_OK;
    }

    esp_err_t err = ConfigurePowerButtonWakeInput("light-sleep wake");
    if (err != ESP_OK) {
        return AbortLightSleepEntry(err, "configure FN wake input failed");
    }

    err = WaitForPowerButtonReleased();
    if (err != ESP_OK) {
        return AbortLightSleepEntry(err, "FN release wait failed");
    }

    err = ArmLightSleepGpioWake();
    if (err != ESP_OK) {
        return AbortLightSleepEntry(err, "arm GPIO light-sleep wake failed");
    }

    // Stop Wi-Fi before the status bar repaint below, so its icon reflects the radio
    // actually being off for this sleep. RecoverAfterLightSleep() reconnects on wake.
    wifi_service::PrepareForLightSleep();

    ESP_LOGI(kTag, "Light-sleep display preparation begin");
    status_bar_runtime::SetSleepIndicatorVisible(true);
    err = status_bar_runtime::UpdateDisplayStateAndRefreshNow(display_service::RefreshMode::kPartial);
    if (err != ESP_OK) {
        status_bar_runtime::SetSleepIndicatorVisible(false);
        return AbortLightSleepEntry(err, "render status bar light-sleep indicator failed");
    }
    err = display_service::EnterLightSleep();
    if (err != ESP_OK) {
        return AbortLightSleepEntry(err, "display light sleep transition failed");
    }
    ESP_LOGI(kTag, "Light-sleep display preparation done");
    LogLightSleepPins("after display preparation");

    // GetAutoSleepBlocker() was last checked before this function was even called, and
    // WaitForPowerButtonReleased() above alone can poll for up to 5s -- long enough for
    // something like playback to start in the meantime. Re-check right before the point of
    // no return so entering light sleep mid-playback (killing Wi-Fi, suspending buttons)
    // can't happen; AbortLightSleepEntry() already unwinds the Wi-Fi stop and display
    // transition just performed above via RestoreAfterLightSleep().
    const device_sleep_service::BlockerReason blocker_now = GetAutoSleepBlocker(nullptr);
    if (blocker_now != device_sleep_service::BlockerReason::kNone) {
        return AbortLightSleepEntry(ESP_ERR_INVALID_STATE, "blocked immediately before sleep");
    }

    ESP_LOGI(kTag,
             "Light-sleep start now. Expect 'returned from esp_light_sleep_start' "
             "next; if logs show a boot banner instead, the board reset or lost power.");
    vTaskDelay(pdMS_TO_TICKS(50));
    // Freeze the button state machine across the sleep. esp_timer's clock is snapped
    // forward by the sleep duration on wake, and iot_button's 5ms tick timer does not
    // skip unhandled events -- left running it would replay one tick per missed 5ms in
    // a single burst, racing the still-held wake press past the long-press threshold
    // and destroying single/double-click classification for the whole gesture.
    (void)button_service::Suspend();
    power_log_runtime::Log("light_sleep");  // the SD card is still there now (#5)
    power_log_runtime::EnterStage(2);
    // The codec and speaker amp draw power for nothing while asleep (#57).
    waveshare_board::SetAudioSleeping(true);
    esp_err_t sleep_err = ESP_OK;
    const uint32_t test_sleep_ms = s_test_sleep_ms.exchange(0);
    if (test_sleep_ms > 0) {
        (void)esp_sleep_enable_timer_wakeup(static_cast<uint64_t>(test_sleep_ms) * 1000ULL);
        sleep_err = esp_light_sleep_start();
        (void)esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_TIMER);
    }
    while (test_sleep_ms == 0) {
        // On battery, wake by timer when the auto power-off falls due (#81).
        uint64_t power_off_in_us = 0;
        const bool power_off_armed = AutoPowerOffDelay(&power_off_in_us);
        // The clock lock screen wakes briefly to repaint (#38).
        const uint64_t clock_in_us =
            static_cast<uint64_t>(lock_screen_runtime::SecondsUntilClockTick()) * 1000000ULL;
        const bool clock_armed = clock_in_us > 0;
        const bool timer_armed = power_off_armed || clock_armed;
        if (timer_armed) {
            (void)esp_sleep_enable_timer_wakeup(
                power_off_armed && clock_armed ? std::min(power_off_in_us, clock_in_us)
                                               : (power_off_armed ? power_off_in_us
                                                                  : clock_in_us));
        }
        sleep_err = esp_light_sleep_start();
        if (timer_armed) {
            (void)esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_TIMER);
        }
        if (sleep_err != ESP_OK || esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_TIMER) {
            break;
        }
        if (clock_armed && !(power_off_armed && power_off_in_us <= clock_in_us)) {
            // Repaint the clock and go straight back to sleep: no Wi-Fi, no SD, no buttons.
            const esp_err_t tick_err = lock_screen_runtime::ClockTick();
            if (tick_err != ESP_OK) {
                ESP_LOGW(kTag, "Clock tick in light sleep failed: %s",
                         esp_err_to_name(tick_err));
            }
            continue;
        }
        // Nobody touched it: switch off. Doesn't return when it works. Plugged in since (or
        // the power-off failed), it goes back to sleep without the timer and wakes normally.
        RunAutoPowerOff();
        s_auto_power_off_skipped_this_sleep = true;
    }
    s_auto_power_off_skipped_this_sleep = false;

    // Restore the FN pad and the button poller before anything slow (logging is ~10ms per
    // line at 115200 baud), so the wake press is still being held when polling resumes and
    // the gesture can be classified. Unlike the Sticky's EXT1 path there is no RTC re-mux
    // to undo here: gpio_wakeup_enable leaves the pad on the digital peripheral, so the
    // level read below is genuine.
    const esp_sleep_wakeup_cause_t wakeup_cause = esp_sleep_get_wakeup_cause();
    DisarmLightSleepGpioWake();
    const esp_err_t reconfig_err = ConfigurePowerButtonWakeInput("post-light-sleep");

    // FN and the AXP2101 IRQ are the GPIO wake sources; a low FN level on wake means the
    // button woke us, so its press/release is suppressed downstream.
    const bool power_button_held = gpio_get_level(WAVESHARE_BUTTON_ACTION_PIN) == 0;
    const bool power_button_wake = power_button_held;

    // Commit the stage transition before buttons go live, so a wake press cannot race
    // in while the service still reports kLightSleeping and queue a second
    // kWakeFromLightSleep action (which would run the whole restore twice).
    const bool wake_committed = device_sleep_service::NotifyLightSleepWake(
        device_sleep_service::TransitionReason::kInteraction);
    // Arm on "still held", not on "was the wake source": a tap short enough to end
    // before polling resumes produces no events at all, and arming for it would
    // swallow the user's next deliberate press instead.
    if (power_button_held) {
        ArmPowerButtonWakeGesture("light-sleep wake");
    }
    (void)button_service::Resume();
    // After the buttons, so reopening the codec over I2C can't delay reading the wake press.
    waveshare_board::SetAudioSleeping(false);

    ESP_LOGI(kTag, "Light-sleep returned from esp_light_sleep_start: err=%s",
             esp_err_to_name(sleep_err));
    ESP_LOGI(kTag, "Light-sleep GPIO wake disarmed");
    if (reconfig_err != ESP_OK) {
        ESP_LOGW(kTag, "FN digital input restore after light sleep failed: %s",
                 esp_err_to_name(reconfig_err));
    }
    ESP_LOGI(kTag, "Exited light sleep: cause=%s power_button=%d err=%s",
             WakeupCauseName(wakeup_cause),
             power_button_wake ? 1 : 0,
             esp_err_to_name(sleep_err));
    LogLightSleepPins("after wake source cleanup");
    if (!wake_committed) {
        ESP_LOGW(kTag, "Light-sleep wake did not transition service state");
    }

    status_bar_runtime::SetSleepIndicatorVisible(false);
    const esp_err_t status_bar_err = status_bar_runtime::UpdateDisplayState();
    if (status_bar_err != ESP_OK) {
        ESP_LOGW(kTag, "Status bar clear after light sleep failed: %s",
                 esp_err_to_name(status_bar_err));
    }

    const esp_err_t restore_err = RestoreAfterLightSleep();
    power_log_runtime::EnterStage(0);
    power_log_runtime::Log("wake", WakeupCauseName(wakeup_cause));  // SD remounted by now
    ESP_LOGI(kTag, "Light-sleep exit complete: sleep_err=%s restore_err=%s",
             esp_err_to_name(sleep_err), esp_err_to_name(restore_err));
    return sleep_err == ESP_OK ? restore_err : sleep_err;
}

void OnClockTickTimer(void*)
{
    device_sleep_service::Event event = {};
    event.action = device_sleep_service::Action::kClockTick;
    HandleAutoSleepEvent(event, nullptr);
}

// Arms the clock lock screen's next repaint, if the clock is showing (#38).
void ArmClockTick()
{
    const uint32_t seconds = lock_screen_runtime::SecondsUntilClockTick();
    if (seconds == 0) {
        return;
    }
    if (s_clock_tick_timer == nullptr) {
        esp_timer_create_args_t args = {};
        args.callback = &OnClockTickTimer;
        args.dispatch_method = ESP_TIMER_TASK;
        args.name = "clock_tick";
        if (esp_timer_create(&args, &s_clock_tick_timer) != ESP_OK) {
            s_clock_tick_timer = nullptr;
            return;
        }
    }
    (void)esp_timer_stop(s_clock_tick_timer);
    (void)esp_timer_start_once(s_clock_tick_timer, static_cast<uint64_t>(seconds) * 1000000ULL);
}

// The display-sleep sequence: the status bar's sleep indicator, then the panel's own sleep.
esp_err_t RestDisplay()
{
    status_bar_runtime::SetSleepIndicatorVisible(true);
    const esp_err_t err =
        status_bar_runtime::UpdateDisplayStateAndRefreshNow(display_service::RefreshMode::kPartial);
    if (err != ESP_OK) {
        status_bar_runtime::SetSleepIndicatorVisible(false);
        return err;
    }
    const esp_err_t sleep_err = display_service::EnterDisplaySleep();
    power_log_runtime::EnterStage(1);
    ArmClockTick();  // the clock lock screen keeps time while the screen rests (#38)
    return sleep_err;
}

void ProcessAutoSleepEvent(const device_sleep_service::Event& event)
{
    ESP_LOGI(kTag, "Auto-sleep event: action=%s reason=%s stage=%s inactive=%us",
             device_sleep_service::ActionName(event.action),
             device_sleep_service::TransitionReasonName(event.reason),
             device_sleep_service::StageName(event.snapshot.runtime.stage),
             static_cast<unsigned>(event.snapshot.runtime.inactive_seconds));

    esp_err_t err = ESP_OK;
    switch (event.action) {
        case device_sleep_service::Action::kEnterDisplaySleep:
            err = RestDisplay();
            break;
        case device_sleep_service::Action::kClockTick:
            // While the display rests; in light sleep, EnterLightSleep's timer wake does it.
            if (!lock_screen_runtime::ClockActive() ||
                device_sleep_service::GetSnapshot().runtime.stage ==
                    device_sleep_service::Stage::kLightSleeping) {
                return;
            }
            err = lock_screen_runtime::ClockTick();
            ArmClockTick();
            break;
        case device_sleep_service::Action::kAutoLock: {
            const AutoLockHandler handler = s_auto_lock_handler.load();
            if (handler == nullptr || lock_screen_runtime::IsActive()) {
                return;
            }
            handler(s_auto_lock_context.load());
            // Showing the lock screen wakes the panel to paint it. If the screen was already
            // resting, rest it again; from awake, the lock itself forces display sleep.
            if (lock_screen_runtime::IsActive() &&
                device_sleep_service::GetSnapshot().runtime.stage ==
                    device_sleep_service::Stage::kDisplaySleeping) {
                err = RestDisplay();
            }
            break;
        }
        case device_sleep_service::Action::kWakeDisplay:
            status_bar_runtime::SetSleepIndicatorVisible(false);
            (void)status_bar_runtime::UpdateDisplayState();
            err = WakeDisplayRespectingLock();
            power_log_runtime::EnterStage(0);
            break;
        case device_sleep_service::Action::kEnterLightSleep:
            err = EnterLightSleep();
            break;
        case device_sleep_service::Action::kWakeFromLightSleep:
            status_bar_runtime::SetSleepIndicatorVisible(false);
            (void)status_bar_runtime::UpdateDisplayState();
            err = RestoreAfterLightSleep();
            break;
        case device_sleep_service::Action::kNone:
        default:
            return;
    }

    if (err != ESP_OK) {
        ESP_LOGW(kTag, "Auto-sleep action failed: %s", esp_err_to_name(err));
    }
}

void AutoSleepTask(void*)
{
    while (true) {
        device_sleep_service::Event event = {};
        if (xQueueReceive(s_auto_sleep_event_queue, &event, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        ProcessAutoSleepEvent(event);
    }
}

esp_err_t StartAutoSleepTask()
{
    if (s_auto_sleep_task != nullptr) {
        return ESP_OK;
    }

    if (s_auto_sleep_event_queue == nullptr) {
        s_auto_sleep_event_queue =
            xQueueCreate(kAutoSleepEventQueueDepth, sizeof(device_sleep_service::Event));
        if (s_auto_sleep_event_queue == nullptr) {
            ESP_LOGW(kTag, "Failed to create auto-sleep event queue");
            return ESP_ERR_NO_MEM;
        }
    }

    const BaseType_t created = xTaskCreatePinnedToCore(
        AutoSleepTask,
        "app_sleep",
        kAutoSleepTaskStackWords,
        nullptr,
        chroninkle_task_config::kPriorityAppSleep,
        &s_auto_sleep_task,
        chroninkle_task_config::kAppCore);
    if (created != pdPASS) {
        s_auto_sleep_task = nullptr;
        ESP_LOGW(kTag, "Failed to create auto-sleep task");
        return ESP_ERR_NO_MEM;
    }

    return ESP_OK;
}

AccelSampleMg ToAccelSampleMg(const imu_service::ImuSample& sample)
{
    return {
        .x = sample.accel_x_g * 1000.0f,
        .y = sample.accel_y_g * 1000.0f,
        .z = sample.accel_z_g * 1000.0f,
        .timestamp_ms = static_cast<uint32_t>(esp_timer_get_time() / 1000),
    };
}

void ResetMotionClassifier()
{
    std::lock_guard<std::mutex> lock(s_motion_mutex);
    s_have_last_motion_sample = false;
    s_last_motion_sample = {};
    s_quiet_started_us = 0;
    s_motion_state = MotionState::kUnknown;
}

void ClassifyMotionSample(const AccelSampleMg& sample)
{
    if (sample.timestamp_ms == 0) {
        return;
    }

    bool should_notify_motion = false;
    bool should_notify_no_motion = false;
    long long quiet_for_ms = 0;
    float log_sum_delta = 0.0f;
    float log_max_axis_delta = 0.0f;
    const int64_t now_us = esp_timer_get_time();
    {
        std::lock_guard<std::mutex> lock(s_motion_mutex);
        if (!s_have_last_motion_sample) {
            s_last_motion_sample = sample;
            s_have_last_motion_sample = true;
            s_quiet_started_us = now_us;
            return;
        }

        const float dx = std::fabs(sample.x - s_last_motion_sample.x);
        const float dy = std::fabs(sample.y - s_last_motion_sample.y);
        const float dz = std::fabs(sample.z - s_last_motion_sample.z);
        const float sum_delta = dx + dy + dz;
        const float max_axis_delta = std::max(dx, std::max(dy, dz));
        const bool motion_detected =
            sum_delta >= kMotionStartSumDeltaMg ||
            max_axis_delta >= kMotionStartMaxAxisDeltaMg;
        const bool still_detected =
            sum_delta <= kStillSumDeltaMg && max_axis_delta <= kStillMaxAxisDeltaMg;

        s_last_motion_sample = sample;
        log_sum_delta = sum_delta;
        log_max_axis_delta = max_axis_delta;

        if (motion_detected) {
            s_quiet_started_us = 0;
            if (s_motion_state != MotionState::kMoving) {
                s_motion_state = MotionState::kMoving;
                should_notify_motion = true;
            }
        } else if (!still_detected) {
            s_quiet_started_us = 0;
            if (s_motion_state == MotionState::kStill) {
                s_motion_state = MotionState::kUnknown;
            }
        } else {
            if (s_quiet_started_us == 0) {
                s_quiet_started_us = now_us;
            }
            if (s_motion_state != MotionState::kStill &&
                now_us - s_quiet_started_us >= kStillWindowUs) {
                s_motion_state = MotionState::kStill;
                quiet_for_ms =
                    static_cast<long long>((now_us - s_quiet_started_us) / 1000);
                should_notify_no_motion = true;
            }
        }
    }

    if (should_notify_motion) {
        ESP_LOGI(kTag, "Motion detected: sum_delta=%.1fmg max_axis=%.1fmg",
                 static_cast<double>(log_sum_delta),
                 static_cast<double>(log_max_axis_delta));
        // While locked, motion alone must not wake the display back up -- otherwise
        // carrying a locked device in a pocket/bag would keep flashing it awake, which
        // is both a battery drain and defeats the point of forcing sleep on lock. Only
        // a real button press (an interaction source) may wake it while locked.
        if (lock_screen_runtime::IsActive()) {
            ESP_LOGI(kTag, "Motion-triggered wake suppressed: lock screen active");
            return;
        }
        device_sleep_service::NotifyMotionDetected();
        return;
    }

    if (should_notify_no_motion && device_sleep_service::NotifyNoMotionStarted()) {
        ESP_LOGI(kTag, "No-motion detected: quiet_for=%lldms sum_delta=%.1fmg max_axis=%.1fmg",
                 quiet_for_ms,
                 static_cast<double>(log_sum_delta),
                 static_cast<double>(log_max_axis_delta));
    }
}

void MotionPollingTask(void*)
{
    TickType_t last_wake_tick = xTaskGetTickCount();
    while (true) {
        vTaskDelayUntil(&last_wake_tick, kMotionPollInterval);

        if (!imu_service::IsInitialized()) {
            continue;
        }

        imu_service::ImuSample sample = {};
        const esp_err_t err = imu_service::ReadSample(&sample);
        if (err != ESP_OK) {
            ++s_consecutive_read_errors;
            if (s_consecutive_read_errors == 1 || s_consecutive_read_errors % 50 == 0) {
                ESP_LOGW(kTag, "IMU motion sample failed: %s consecutive_errors=%u",
                         esp_err_to_name(err),
                         s_consecutive_read_errors);
            }
            continue;
        }
        if (s_consecutive_read_errors != 0) {
            ESP_LOGI(kTag, "IMU motion sampling recovered after %u errors",
                     s_consecutive_read_errors);
            s_consecutive_read_errors = 0;
        }

        ClassifyMotionSample(ToAccelSampleMg(sample));
    }
}

}  // namespace

void SetShutdownPendingProvider(ShutdownPendingProvider provider, void* context)
{
    std::lock_guard<std::mutex> lock(s_shutdown_provider_mutex);
    s_shutdown_pending_provider = provider;
    s_shutdown_pending_context = context;
}

void SetAutoLockHandler(AutoLockHandler handler, void* context)
{
    s_auto_lock_context.store(context);
    s_auto_lock_handler.store(handler);
}

void SetAutoPowerOff(uint32_t seconds, AutoPowerOffHandler handler, void* context)
{
    s_auto_power_off_context.store(context);
    s_auto_power_off_handler.store(handler);
    s_auto_power_off_seconds.store(seconds);
}

void SetAutoLockMinutes(uint8_t minutes)
{
    device_sleep_service::SetAutoLockTimeoutSeconds(static_cast<uint32_t>(minutes) * 60U);
}

esp_err_t StartAutoSleep(const AutoSleepSettings& settings)
{
    ESP_RETURN_ON_ERROR(StartAutoSleepTask(), kTag, "auto-sleep task init failed");

    device_sleep_service::SetEventHandler(HandleAutoSleepEvent, nullptr);
    device_sleep_service::SetBlockerProvider(GetAutoSleepBlocker, nullptr);

    device_sleep_service::Settings service_settings = {};
    service_settings.enabled = settings.enabled;
    service_settings.display_sleep_timeout_seconds =
        settings.display_sleep_timeout_seconds;
    service_settings.light_sleep_timeout_seconds = settings.light_sleep_timeout_seconds;
    service_settings.motion_wake_enabled = settings.motion_wake_enabled;
    service_settings.interaction_wake_enabled = settings.interaction_wake_enabled;

    ESP_LOGI(kTag,
             "Auto-sleep settings resolved: enabled=%d display_timeout=%us "
             "light_timeout=%us motion_wake=%d interaction_wake=%d",
             service_settings.enabled ? 1 : 0,
             static_cast<unsigned>(service_settings.display_sleep_timeout_seconds),
             static_cast<unsigned>(service_settings.light_sleep_timeout_seconds),
             service_settings.motion_wake_enabled ? 1 : 0,
             service_settings.interaction_wake_enabled ? 1 : 0);

    ESP_RETURN_ON_ERROR(device_sleep_service::ApplySettings(service_settings),
                        kTag,
                        "auto-sleep settings failed");
    ESP_RETURN_ON_ERROR(device_sleep_service::Init(), kTag, "auto-sleep service init failed");
    return ESP_OK;
}

esp_err_t StartMotionPolling()
{
    if (s_motion_task != nullptr) {
        return ESP_OK;
    }

    const BaseType_t created = xTaskCreatePinnedToCore(
        MotionPollingTask,
        "sleep_motion",
        kMotionTaskStackWords,
        nullptr,
        chroninkle_task_config::kPrioritySleepMotion,
        &s_motion_task,
        chroninkle_task_config::kAppCore);
    if (created != pdPASS) {
        s_motion_task = nullptr;
        ESP_LOGW(kTag, "Failed to create motion polling task");
        return ESP_ERR_NO_MEM;
    }

    ESP_LOGI(kTag,
             "Motion polling started: interval=%ums motion_sum=%.1fmg motion_axis=%.1fmg "
             "still_sum=%.1fmg still_axis=%.1fmg still_window=%lldms",
             static_cast<unsigned>(pdTICKS_TO_MS(kMotionPollInterval)),
             static_cast<double>(kMotionStartSumDeltaMg),
             static_cast<double>(kMotionStartMaxAxisDeltaMg),
             static_cast<double>(kStillSumDeltaMg),
             static_cast<double>(kStillMaxAxisDeltaMg),
             static_cast<long long>(kStillWindowUs / 1000));
    return ESP_OK;
}

void NotifyUserActivity()
{
    ResetMotionClassifier();
    device_sleep_service::NotifyUserActivity(device_sleep_service::ActivitySource::kInteraction);
}

void ArmPowerButtonWakeGesture(const char* reason)
{
    s_wake_gesture_long_press.store(false, std::memory_order_relaxed);
    s_wake_gesture_deadline_us.store(esp_timer_get_time() + kWakeGestureTimeoutUs,
                                     std::memory_order_relaxed);
    s_wake_gesture_active.store(true, std::memory_order_relaxed);
    ESP_LOGI(kTag, "POWER_OK wake gesture armed: %s", reason);
}

bool ConsumeWakeOnlyPowerButtonEvent(const button_service::ButtonEventInfo& event)
{
    if (event.button != button_service::ButtonId::kAction ||
        !s_wake_gesture_active.load(std::memory_order_relaxed)) {
        return false;
    }

    if (esp_timer_get_time() >
        s_wake_gesture_deadline_us.load(std::memory_order_relaxed)) {
        ESP_LOGW(kTag, "POWER_OK wake gesture timed out; releasing suppression");
        s_wake_gesture_active.store(false, std::memory_order_relaxed);
        return false;
    }

    // iot_button orders a gesture's events PRESS_UP -> SINGLE_CLICK / DOUBLE_CLICK, and
    // LONG_PRESS_UP -> PRESS_UP. Suppression must therefore survive PRESS_UP, otherwise
    // the wake tap's trailing SINGLE_CLICK leaks into the app.
    switch (event.event) {
        case button_service::ButtonEvent::kDoubleClick:
            // The one event that is not swallowed: a deliberate double click is the
            // lock-screen toggle, so waking and unlocking stays a single gesture.
            s_wake_gesture_active.store(false, std::memory_order_relaxed);
            ESP_LOGI(kTag, "Wake gesture resolved as DOUBLE_CLICK; forwarding to app");
            return false;
        case button_service::ButtonEvent::kSingleClick:
            s_wake_gesture_active.store(false, std::memory_order_relaxed);
            break;
        case button_service::ButtonEvent::kLongPressStart:
            s_wake_gesture_long_press.store(true, std::memory_order_relaxed);
            break;
        case button_service::ButtonEvent::kPressUp:
            // A long press produces no click event, so its trailing PRESS_UP is the
            // gesture's terminal event. A tap's PRESS_UP is not: a click still follows.
            if (s_wake_gesture_long_press.load(std::memory_order_relaxed)) {
                s_wake_gesture_active.store(false, std::memory_order_relaxed);
            }
            break;
        case button_service::ButtonEvent::kPressDown:
        case button_service::ButtonEvent::kPressRepeat:
        case button_service::ButtonEvent::kLongPressUp:
        default:
            break;
    }

    ESP_LOGI(kTag, "Consumed wake-only POWER_OK event=%s",
             ButtonEventName(event.event));
    return true;
}

void RequestUnlockOnWake()
{
    s_unlock_on_wake_requested.store(true, std::memory_order_relaxed);
}

bool TestLightSleep(uint32_t milliseconds)
{
    s_test_sleep_ms.store(milliseconds);
    if (!device_sleep_service::ForceLightSleep()) {
        s_test_sleep_ms.store(0);
        return false;
    }
    return true;
}

}  // namespace device_sleep_runtime
