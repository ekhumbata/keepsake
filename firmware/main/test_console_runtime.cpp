#include "test_console_runtime.h"

#include "sdkconfig.h"

#if CONFIG_KEEPSAKE_TEST_CONSOLE

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <dirent.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

#include "axp2101.h"
#include "board_test/board_test.h"
#include "button_service.h"
#include "power_key_runtime.h"
#include "timezone_service.h"
#include "chroninkle_task_config.h"
#include "climate_service.h"
#include "device_sleep_runtime.h"
#include "display_service.h"
#include "driver/usb_serial_jtag.h"
#include "esp_app_desc.h"
#include "esp_private/periph_ctrl.h"
#include "hal/usb_serial_jtag_ll.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "esp_psram.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "waveshare_board.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "imu_service.h"
#include "nvs.h"
#include "ota_service.h"
#include "power_service.h"
#include "storage_service.h"
#include "wifi_service.h"

namespace test_console_runtime {
namespace {

constexpr const char* kTag = "TestConsole";
constexpr uint32_t kStackBytes = 6144;
constexpr size_t kMaxLineBytes = 1024;
constexpr size_t kDataChunkBytes = 512;  // bytes per @@KSTD line, before base64
constexpr size_t kMaxFileBytes = 16 * 1024;

using board_test::JsonWriter;

void Reply(const std::string& json)
{
    // One printf per line, so a log line from another task can't land in the middle. The console
    // sends "\r\n"; a line that exactly fills USB packets (64 bytes) sits unseen in the computer
    // until something follows it, so pad that one.
    const std::string prefix(board_test::kReplyPrefix);
    const bool fills_packet = (prefix.size() + json.size() + 2) % 64 == 0;
    std::printf("%s%s%s\n", prefix.c_str(), json.c_str(), fills_packet ? " " : "");
    std::fflush(stdout);
}

void ReplyError(const std::string& command, const std::string& message)
{
    Reply(JsonWriter().Add("cmd", command).Add("ok", false).Add("error", message).Finish());
}

void SendData(const std::vector<uint8_t>& data)
{
    size_t index = 0;
    for (size_t offset = 0; offset < data.size(); offset += kDataChunkBytes, ++index) {
        const size_t chunk = std::min(kDataChunkBytes, data.size() - offset);
        const std::string encoded = board_test::Base64Encode(data.data() + offset, chunk);
        std::printf("%s%u %s\n", std::string(board_test::kDataPrefix).c_str(),
                    static_cast<unsigned>(index), encoded.c_str());
        std::fflush(stdout);
        // Yield after every line. Writes to the USB serial console busy-wait while the host
        // is slow to drain it (Windows is), and a 48 KB screenshot without a break starved
        // IDLE0 long enough to trip the task watchdog, whose report then landed inside a
        // data line.
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

size_t DataLineCount(size_t bytes)
{
    return (bytes + kDataChunkBytes - 1) / kDataChunkBytes;
}

std::string CardPath(const std::string& path)
{
    return std::string(storage_service::MountPoint()) + path;
}

// --- self-test --------------------------------------------------------------------------

struct Check {
    std::string name;
    std::string status;  // "pass", "warn", "fail", "skip"
    std::string detail;
};

std::string ChecksJson(const std::vector<Check>& checks)
{
    std::string out = "[";
    for (size_t i = 0; i < checks.size(); ++i) {
        out += (i ? "," : "") + JsonWriter()
                                    .Add("name", checks[i].name)
                                    .Add("status", checks[i].status)
                                    .Add("detail", checks[i].detail)
                                    .Finish();
    }
    return out + "]";
}

std::string Format(const char* format, ...)
{
    char text[160];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    return text;
}

Check CheckFirmware()
{
    const esp_partition_t* running = esp_ota_get_running_partition();
    const esp_partition_t* coredump = esp_partition_find_first(
        ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_COREDUMP, nullptr);
    const std::string detail =
        Format("%s on %s, coredump partition %s", esp_app_get_description()->version,
               running != nullptr ? running->label : "?", coredump != nullptr ? "yes" : "missing");
    return {"firmware", coredump != nullptr ? "pass" : "fail", detail};
}

// Updates (#40): both app slots exist, and whether this boot is an update being verified.
Check CheckOta()
{
    const esp_partition_t* running = esp_ota_get_running_partition();
    const esp_partition_t* next = esp_ota_get_next_update_partition(nullptr);
    const ota_service::Info info = ota_service::GetInfo();
    if (running == nullptr || next == nullptr) {
        return {"ota", "fail", "no second app slot to update into"};
    }
    std::string detail = Format("running %s (%s), next %s (%u KB)", running->label,
                                info.slot_state.c_str(), next->label,
                                static_cast<unsigned>(next->size / 1024));
    detail += ", " + firmware_update::Describe(ota_service::GetStatus());
    if (!info.bad_version.empty()) {
        detail += ", rolled back before: " + info.bad_version;
    }
    // Pending verify is normal for the first ~20 s after an update, so only a warning.
    return {"ota", ota_service::VerifyingUpdate() ? "warn" : "pass", detail};
}

Check CheckMemory()
{
    const size_t internal = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    const size_t largest = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    // The least internal RAM there has been since boot (#150), e.g. during a TLS handshake.
    const size_t lowest = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    const size_t psram = esp_psram_is_initialized() ? esp_psram_get_size() : 0;
    const size_t psram_free = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    const bool ok = psram >= 4u * 1024u * 1024u && internal >= 30u * 1024u;
    return {"memory", ok ? "pass" : "fail",
            Format("internal free %u KB (largest %u KB, lowest %u KB), PSRAM %u KB (%u KB free)",
                   static_cast<unsigned>(internal / 1024), static_cast<unsigned>(largest / 1024),
                   static_cast<unsigned>(lowest / 1024),
                   static_cast<unsigned>(psram / 1024), static_cast<unsigned>(psram_free / 1024))};
}

Check CheckNvs()
{
    nvs_handle_t handle = 0;
    if (nvs_open("kst_selftest", NVS_READWRITE, &handle) != ESP_OK) {
        return {"nvs", "fail", "can't open"};
    }
    uint32_t value = 0;
    const bool ok = nvs_set_u32(handle, "probe", 0xC0FFEE) == ESP_OK && nvs_commit(handle) == ESP_OK &&
                    nvs_get_u32(handle, "probe", &value) == ESP_OK && value == 0xC0FFEE;
    nvs_erase_all(handle);
    nvs_commit(handle);
    nvs_close(handle);
    return {"nvs", ok ? "pass" : "fail", ok ? "write/read ok" : "write/read mismatch"};
}

Check CheckPower()
{
    power_service::Status status = {};
    if (power_service::ReadStatus(&status) != ESP_OK || !status.initialized) {
        return {"pmic", "fail", "AXP2101 status unreadable"};
    }
    const auto& battery = status.battery;
    std::string detail = Format("usb %s, charger %s", status.usb_detected ? "yes" : "no",
                                status.charger_enabled ? "on" : "off");
    if (battery.available) {
        detail += Format(", battery %u%% %u mV", battery.state_of_charge_percent,
                         battery.voltage_mv);
    } else {
        detail += ", no battery reading";
    }
    return {"pmic", battery.available ? "pass" : "warn", detail};
}

// Charging, read from the AXP2101 itself (not the settings the code means to write): the phase
// it's in, the target voltage / current / cut-off actually programmed, the battery and USB
// voltages, and the chip's own temperature. "warn" if the target isn't 4.2 V (a 1-cell Li-ion
// must never be charged above it) or the chip runs hot.
Check CheckCharging()
{
    Axp2101* pmic = waveshare_board::GetPmic();
    if (pmic == nullptr) {
        return {"charging", "fail", "AXP2101 unavailable"};
    }
    static const char* const kPhases[] = {"trickle",          "precharge", "constant current",
                                          "constant voltage", "done",      "not charging"};
    const int phase = static_cast<int>(pmic->getChargerStatus());
    const char* phase_name =
        phase >= 0 && phase < static_cast<int>(std::size(kPhases)) ? kPhases[phase] : "unknown";

    // xpowers_axp2101_chg_vol_t: 1 = 4.0 V, 2 = 4.1 V, 3 = 4.2 V, 4 = 4.35 V, 5 = 4.4 V.
    static const int kTargetMv[] = {0, 4000, 4100, 4200, 4350, 4400};
    const int target_code = pmic->getChargeTargetVoltage();
    const int target_mv = target_code >= 0 && target_code < static_cast<int>(std::size(kTargetMv))
                              ? kTargetMv[target_code]
                              : 0;
    // xpowers_axp2101_chg_curr_t: 0-3 = 0, 4 = 100, 5 = 125, 6 = 150, 7 = 175, 8 = 200,
    // then 100 mA steps from 9 = 300 to 16 = 1000.
    const int current_code = pmic->getChargerConstantCurr();
    int current_ma = 0;
    if (current_code >= 4 && current_code <= 8) {
        current_ma = 100 + (current_code - 4) * 25;
    } else if (current_code >= 9 && current_code <= 16) {
        current_ma = 300 + (current_code - 9) * 100;
    }
    const int cutoff_ma = static_cast<int>(pmic->getChargerTerminationCurr()) * 25;

    (void)pmic->enableVbusVoltageMeasure();
    (void)pmic->enableTemperatureMeasure();
    const bool usb_in = pmic->isVbusGood();
    // Give the ADC up to half a second to take its first sample of the channels just enabled.
    Axp2101::AdcSnapshot adc = pmic->ReadAdcSnapshot();
    for (int i = 0; i < 10 && (adc.die_raw == 0 || (usb_in && adc.vbus_mv == 0)); ++i) {
        vTaskDelay(pdMS_TO_TICKS(50));
        adc = pmic->ReadAdcSnapshot();
    }
    const int battery_mv = pmic->getBattVoltage();

    // Die temperature: 22 C + (7274 - raw) / 20. A raw 0 is "no sample", not 386 C.
    const bool have_die = adc.die_raw != 0;
    const float die_c = 22.0f + (7274.0f - static_cast<float>(adc.die_raw)) / 20.0f;
    std::string die_text = have_die ? Format("chip %.0f C", static_cast<double>(die_c))
                                    : Format("chip n/a (adc 0x%02X)", static_cast<unsigned>(adc.channel_ctrl & 0xFF));
    std::string usb_text = !usb_in              ? std::string("USB unplugged")
                           : adc.vbus_mv != 0 ? Format("USB %d mV", adc.vbus_mv)
                                              : Format("USB n/a (adc 0x%02X)", static_cast<unsigned>(adc.channel_ctrl & 0xFF));
    if (usb_in && adc.status2 >= 0 && (adc.status2 & 0x08) != 0) {
        usb_text += " (input limited)";
    }

    const bool safe_target = target_mv == 4200;
    const bool cool = !have_die || die_c < 70.0f;
    return {"charging", safe_target && cool ? "pass" : "warn",
            Format("%s; target %d mV, %d mA, cut-off %d mA; battery %d mV, %s; %s", phase_name,
                   target_mv, current_ma, cutoff_ma, battery_mv, usb_text.c_str(),
                   die_text.c_str())};
}

Check CheckRtc()
{
    std::tm first = {};
    if (power_service::ReadRtcTime(&first) != ESP_OK) {
        return {"rtc", "fail", "PCF85063 unreadable"};
    }
    vTaskDelay(pdMS_TO_TICKS(1100));
    std::tm second = {};
    power_service::ReadRtcTime(&second);
    const bool ticking = first.tm_sec != second.tm_sec;
    const bool set = first.tm_year + 1900 >= 2024;
    char when[32];
    std::strftime(when, sizeof(when), "%Y-%m-%d %H:%M:%S", &second);
    return {"rtc", !ticking ? "fail" : (set ? "pass" : "warn"),
            std::string(when) + (ticking ? ", ticking" : ", NOT ticking") +
                (set ? "" : ", not set yet")};
}

Check CheckImu()
{
    if (!imu_service::IsInitialized()) {
        return {"imu", "fail", "QMI8658 not initialised"};
    }
    imu_service::ImuSample sample = {};
    if (imu_service::ReadSample(&sample) != ESP_OK) {
        return {"imu", "fail", "read failed"};
    }
    const float g = std::sqrt(sample.accel_x_g * sample.accel_x_g +
                              sample.accel_y_g * sample.accel_y_g +
                              sample.accel_z_g * sample.accel_z_g);
    const bool ok = g > 0.7f && g < 1.3f;
    return {"imu", ok ? "pass" : "fail", Format("|a| = %.2f g (expect ~1 at rest)", g)};
}

Check CheckClimate()
{
    climate_service::Reading reading = {};
    if (climate_service::Read(&reading) != ESP_OK) {
        return {"climate", "warn", "SHTC3 unreadable (sensor rail? see #35)"};
    }
    const bool ok = reading.temperature_c > -10 && reading.temperature_c < 60 &&
                    reading.relative_humidity >= 0 && reading.relative_humidity <= 100;
    return {"climate", ok ? "pass" : "fail",
            Format("%.1f C, %.0f%% RH", reading.temperature_c, reading.relative_humidity)};
}

Check CheckSdCard()
{
    if (!storage_service::IsMounted()) {
        return {"sd", "fail", "not mounted (card in?)"};
    }
    const std::string folder = CardPath("/.keepsake");
    mkdir(folder.c_str(), 0775);
    const std::string path = folder + "/selftest.tmp";
    const char kProbe[] = "keepsake selftest";
    bool ok = false;
    if (FILE* file = std::fopen(path.c_str(), "wb")) {
        ok = std::fwrite(kProbe, 1, sizeof(kProbe), file) == sizeof(kProbe);
        std::fclose(file);
    }
    char back[sizeof(kProbe)] = {};
    if (ok) {
        if (FILE* file = std::fopen(path.c_str(), "rb")) {
            ok = std::fread(back, 1, sizeof(back), file) == sizeof(back) &&
                 std::memcmp(back, kProbe, sizeof(kProbe)) == 0;
            std::fclose(file);
        } else {
            ok = false;
        }
    }
    unlink(path.c_str());
    storage_service::StorageStats stats = {};
    std::string detail = ok ? "write/read ok" : "write/read failed";
    if (storage_service::GetStorageStats(&stats)) {
        detail += Format(", %llu MB free of %llu MB",
                         static_cast<unsigned long long>(stats.free_bytes / (1024 * 1024)),
                         static_cast<unsigned long long>(stats.total_bytes / (1024 * 1024)));
    }
    return {"sd", ok ? "pass" : "fail", detail};
}

Check CheckDisplay()
{
    if (!display_service::IsInitialized()) {
        return {"display", "fail", "not initialised"};
    }
    std::vector<uint8_t> frame;
    int width = 0;
    int height = 0;
    const bool copied = display_service::CopyFramebuffer(&frame, &width, &height);
    size_t black = 0;
    for (const uint8_t byte : frame) {
        black += static_cast<size_t>(__builtin_popcount(static_cast<uint8_t>(~byte)));
    }
    const bool drawn = copied && black > 0;
    return {"display", drawn ? "pass" : "fail",
            Format("%dx%d, screen %s, %u black pixels", width, height,
                   display_service::ScreenName(display_service::GetCurrentScreen()),
                   static_cast<unsigned>(black))};
}

Check CheckWifi()
{
    const wifi_service::UiState state = wifi_service::GetUiState();
    const std::vector<std::string> saved = wifi_service::SavedNetworks();
    std::string detail = Format("%s, %u saved network(s)",
                                state.connected ? "connected" : (state.wifi_enabled ? "not connected" : "off"),
                                static_cast<unsigned>(saved.size()));
    if (state.connected) {
        detail += Format(", rssi %d dBm", state.rssi);
    }
    // Not connected is fine for a board on a desk with no network saved.
    return {"wifi", state.connected || saved.empty() ? "pass" : "warn", detail};
}

void CommandSelftest()
{
    std::vector<Check> checks = {CheckFirmware(), CheckMemory(),   CheckNvs(),  CheckPower(),
                                 CheckCharging(), CheckRtc(),      CheckImu(),  CheckClimate(),
                                 CheckSdCard(),   CheckDisplay(),  CheckWifi(), CheckOta()};
    bool ok = true;
    for (const Check& check : checks) {
        ok = ok && check.status != "fail";
    }
    Reply(JsonWriter().Add("cmd", "selftest").Add("ok", ok).AddRaw("checks", ChecksJson(checks)).Finish());
}

// --- other commands -----------------------------------------------------------------------

void CommandVersion()
{
    const esp_app_desc_t* app = esp_app_get_description();
    const esp_partition_t* running = esp_ota_get_running_partition();
    Reply(JsonWriter()
              .Add("cmd", "version")
              .Add("ok", true)
              .Add("version", app->version)
              .Add("idf", app->idf_ver)
              .Add("built", std::string(app->date) + " " + app->time)
              .Add("partition", running != nullptr ? running->label : "?")
              .Add("reset_reason", static_cast<int>(esp_reset_reason()))
              .Add("uptime_ms", static_cast<int64_t>(esp_timer_get_time() / 1000))
              .Finish());
}

void CommandScreen()
{
    Reply(JsonWriter()
              .Add("cmd", "screen")
              .Add("ok", true)
              .Add("screen", display_service::ScreenName(display_service::GetCurrentScreen()))
              .Finish());
}

void CommandScreenshot()
{
    std::vector<uint8_t> frame;
    int width = 0;
    int height = 0;
    if (!display_service::CopyFramebuffer(&frame, &width, &height)) {
        ReplyError("screenshot", "display not ready");
        return;
    }
    Reply(JsonWriter()
              .Add("cmd", "screenshot")
              .Add("ok", true)
              .Add("format", "raw1-landscape-white1")
              .Add("width", width)
              .Add("height", height)
              .Add("screen", display_service::ScreenName(display_service::GetCurrentScreen()))
              .Add("bytes", static_cast<int64_t>(frame.size()))
              .Add("data_lines", static_cast<int64_t>(DataLineCount(frame.size())))
              .Finish());
    SendData(frame);
}

bool ParseButton(const std::string& name, button_service::ButtonId* out)
{
    if (name == "action" || name == "record" || name == "back") *out = button_service::ButtonId::kAction;
    else if (name == "fn" || name == "select" || name == "press") *out = button_service::ButtonId::kFunction;
    else if (name == "up") *out = button_service::ButtonId::kUp;
    else if (name == "down") *out = button_service::ButtonId::kDown;
    else return false;
    return true;
}

// kst time YYYY-MM-DD HH:MM [timezone]: sets the clock (local time; the saved time zone unless
// one is given) the way Settings -> Time does, so the RTC keeps it too.
void CommandTime(const std::vector<std::string>& args)
{
    if (args.size() < 3) {
        ReplyError("time", "usage: time YYYY-MM-DD HH:MM [timezone]");
        return;
    }
    timezone_service::SettingsPatch patch;
    if (args.size() > 3) {  // e.g. America/Edmonton or Alberta
        patch.has_timezone_name = true;
        patch.timezone_name = args[3];
    }
    patch.has_manual_datetime = true;
    patch.manual_date = args[1];
    patch.manual_time = args[2];
    const timezone_service::Result result = timezone_service::ApplySettingsPatch(patch);
    if (!result.success) {
        ReplyError("time", result.message.empty() ? "couldn't set the time" : result.message);
        return;
    }
    char now[32] = {};
    const std::time_t t = std::time(nullptr);
    std::tm local = {};
    localtime_r(&t, &local);
    std::strftime(now, sizeof(now), "%Y-%m-%d %H:%M:%S", &local);
    Reply(JsonWriter().Add("cmd", "time").Add("ok", true).Add("now", now).Finish());
}

void CommandPress(const std::vector<std::string>& args)
{
    if (args.size() >= 2 && args[1] == "pwr") {
        // PWR is on the PMIC, not a GPIO (#199): short = lock/unlock, long = shut-down prompt.
        const std::string how = args.size() > 2 ? args[2] : "short";
        if (how != "short" && how != "long") {
            ReplyError("press", "usage: press pwr [short|long]");
            return;
        }
        power_key_runtime::InjectPress(how == "long" ? power_key_runtime::Press::kLong
                                                     : power_key_runtime::Press::kShort);
        vTaskDelay(pdMS_TO_TICKS(1500));  // the lock paints synchronously on another task
        Reply(JsonWriter().Add("cmd", "press").Add("ok", true).Add("button", "pwr")
                  .Add("how", how)
                  .Add("screen", display_service::ScreenName(display_service::GetCurrentScreen()))
                  .Finish());
        return;
    }
    button_service::ButtonId button = button_service::ButtonId::kAction;
    if (args.size() < 2 || !ParseButton(args[1], &button)) {
        ReplyError("press", "usage: press <action|fn|up|down> [click|hold|double] | press pwr [short|long]");
        return;
    }
    const std::string how = args.size() > 2 ? args[2] : "click";
    using button_service::ButtonEvent;
    const auto send = [button](ButtonEvent event, uint32_t pressed_ms) {
        button_service::InjectEvent({.button = button, .event = event, .pressed_ms = pressed_ms});
    };
    if (how == "click") {
        send(ButtonEvent::kPressDown, 0);
        vTaskDelay(pdMS_TO_TICKS(80));
        send(ButtonEvent::kPressUp, 80);
        send(ButtonEvent::kSingleClick, 80);
    } else if (how == "double") {
        send(ButtonEvent::kPressDown, 0);
        send(ButtonEvent::kPressUp, 60);
        send(ButtonEvent::kPressDown, 0);
        send(ButtonEvent::kPressRepeat, 0);
        send(ButtonEvent::kPressUp, 60);
        send(ButtonEvent::kDoubleClick, 60);
    } else if (how == "hold") {
        send(ButtonEvent::kPressDown, 0);
        vTaskDelay(pdMS_TO_TICKS(600));
        send(ButtonEvent::kLongPressStart, 600);
        vTaskDelay(pdMS_TO_TICKS(200));
        send(ButtonEvent::kPressUp, 800);
        send(ButtonEvent::kLongPressUp, 800);
    } else {
        ReplyError("press", "how must be click, hold or double");
        return;
    }
    vTaskDelay(pdMS_TO_TICKS(50));
    Reply(JsonWriter().Add("cmd", "press").Add("ok", true).Add("button", args[1]).Add("how", how)
              .Add("screen", display_service::ScreenName(display_service::GetCurrentScreen()))
              .Finish());
}

void CommandList(const std::vector<std::string>& args)
{
    const std::string path = args.size() > 1 ? args[1] : "/";
    if (!board_test::IsSafeCardPath(path) || !storage_service::IsMounted()) {
        ReplyError("ls", "bad path or no card");
        return;
    }
    DIR* dir = opendir(CardPath(path).c_str());
    if (dir == nullptr) {
        ReplyError("ls", "no such folder");
        return;
    }
    std::string entries = "[";
    size_t count = 0;
    while (dirent* entry = readdir(dir)) {
        if (count >= 200) {
            break;
        }
        struct stat st = {};
        const std::string full = CardPath(path) + "/" + entry->d_name;
        const bool is_dir = stat(full.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
        entries += (count++ ? "," : "") + JsonWriter()
                                              .Add("name", entry->d_name)
                                              .Add("dir", is_dir)
                                              .Add("size", static_cast<int64_t>(is_dir ? 0 : st.st_size))
                                              .Finish();
    }
    closedir(dir);
    Reply(JsonWriter().Add("cmd", "ls").Add("ok", true).Add("path", path).AddRaw("entries", entries + "]").Finish());
}

void CommandGet(const std::vector<std::string>& args)
{
    if (args.size() < 2 || !board_test::IsSafeCardPath(args[1]) || !storage_service::IsMounted()) {
        ReplyError("get", "usage: get /path (on the card)");
        return;
    }
    FILE* file = std::fopen(CardPath(args[1]).c_str(), "rb");
    if (file == nullptr) {
        ReplyError("get", "no such file");
        return;
    }
    std::vector<uint8_t> data;
    uint8_t buffer[512];
    size_t read = 0;
    while ((read = std::fread(buffer, 1, sizeof(buffer), file)) > 0 && data.size() < kMaxFileBytes) {
        data.insert(data.end(), buffer, buffer + read);
    }
    const bool truncated = !std::feof(file);
    std::fclose(file);
    Reply(JsonWriter().Add("cmd", "get").Add("ok", true).Add("path", args[1])
              .Add("bytes", static_cast<int64_t>(data.size())).Add("truncated", truncated)
              .Add("data_lines", static_cast<int64_t>(DataLineCount(data.size()))).Finish());
    SendData(data);
}

void CommandPut(const std::vector<std::string>& args)
{
    // put /path <base64>: small files only (provisioning, test books).
    std::vector<uint8_t> data;
    if (args.size() < 3 || !board_test::IsSafeCardPath(args[1]) || !storage_service::IsMounted() ||
        !board_test::Base64Decode(args[2], &data) || data.size() > kMaxFileBytes) {
        ReplyError("put", "usage: put /path <base64> (at most 16 KB, card mounted)");
        return;
    }
    // Make the parent folders.
    std::string folder;
    for (size_t slash = args[1].find('/', 1); slash != std::string::npos;
         slash = args[1].find('/', slash + 1)) {
        folder = CardPath(args[1].substr(0, slash));
        mkdir(folder.c_str(), 0775);
    }
    FILE* file = std::fopen(CardPath(args[1]).c_str(), "wb");
    const bool ok = file != nullptr && std::fwrite(data.data(), 1, data.size(), file) == data.size();
    if (file != nullptr) {
        std::fclose(file);
    }
    if (!ok) {
        ReplyError("put", "write failed");
        return;
    }
    Reply(JsonWriter().Add("cmd", "put").Add("ok", true).Add("path", args[1])
              .Add("bytes", static_cast<int64_t>(data.size())).Finish());
}

void CommandRemove(const std::vector<std::string>& args)
{
    if (args.size() < 2 || !board_test::IsSafeCardPath(args[1]) || args[1] == "/" ||
        !storage_service::IsMounted()) {
        ReplyError("rm", "usage: rm /path (a file, or an empty folder, on the card)");
        return;
    }
    const std::string path = CardPath(args[1]);
    struct stat st = {};
    const bool is_dir = stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
    // An empty folder too (#219), so test folders can be tidied away from the console.
    const bool ok = is_dir ? rmdir(path.c_str()) == 0 : unlink(path.c_str()) == 0;
    Reply(JsonWriter().Add("cmd", "rm").Add("ok", ok).Add("path", args[1]).Finish());
}

// ota                 -> the update state
// ota check           -> look for an update now (and download it), like Settings -> About
// ota restart         -> restart into a downloaded update
// ota fail-next yes   -> rehearsal: the next update fails its health check and rolls back
// ota clear-bad       -> after the rehearsal: that version may be installed again
void CommandOta(const std::vector<std::string>& args)
{
    const std::string sub = args.size() >= 2 ? args[1] : std::string();
    if (sub == "check") {
        ota_service::CheckNow();
        Reply(JsonWriter().Add("cmd", "ota").Add("ok", true).Add("started", "check").Finish());
        return;
    }
    if (sub == "restart") {
        if (ota_service::GetStatus().phase != firmware_update::Phase::kReady) {
            ReplyError("ota", "no downloaded update to restart into");
            return;
        }
        Reply(JsonWriter().Add("cmd", "ota").Add("ok", true).Add("started", "restart").Finish());
        vTaskDelay(pdMS_TO_TICKS(100));
        ota_service::RestartIntoUpdate();
        return;
    }
    if (sub == "fail-next") {
        if (args.size() < 3 || args[2] != "yes") {
            ReplyError("ota", "say \"ota fail-next yes\": the next update rolls back on purpose");
            return;
        }
        ota_service::FailNextHealthCheck();
        Reply(JsonWriter().Add("cmd", "ota").Add("ok", true).Add("armed", "fail-next").Finish());
        return;
    }
    if (sub == "clear-bad") {
        ota_service::ClearBadVersion();
        Reply(JsonWriter().Add("cmd", "ota").Add("ok", true).Add("cleared", "bad_version").Finish());
        return;
    }
    if (!sub.empty()) {
        ReplyError("ota", "usage: ota [check|restart|fail-next yes|clear-bad]");
        return;
    }
    const esp_partition_t* next = esp_ota_get_next_update_partition(nullptr);
    const ota_service::Info info = ota_service::GetInfo();
    const firmware_update::Status status = ota_service::GetStatus();
    Reply(JsonWriter()
              .Add("cmd", "ota")
              .Add("ok", true)
              .Add("version", esp_app_get_description()->version)
              .Add("running", info.running_slot)
              .Add("state", info.slot_state)
              .Add("next", next != nullptr ? next->label : "")
              .Add("verifying", ota_service::VerifyingUpdate())
              .Add("health_passed", static_cast<int>(info.health_passed))
              .Add("bad_version", info.bad_version)
              .Add("last_check", info.last_check)
              .Add("phase", static_cast<int>(status.phase))
              .Add("status", firmware_update::Describe(status))
              .Finish());
}

// kst pmic-irq: pulls the power chip's IRQ line low briefly and counts the interrupts (#231).
void CommandPmicIrq()
{
    Axp2101* pmic = waveshare_board::GetPmic();
    if (pmic == nullptr) {
        ReplyError("pmic-irq", "no PMIC");
        return;
    }
    const uint32_t count = pmic->PulseInterruptLineForTest(20);
    Reply(JsonWriter().Add("cmd", "pmic-irq").Add("ok", true)
              .Add("interrupts", static_cast<int>(count)).Finish());
}

bool InstallUsbDriver()
{
    usb_serial_jtag_driver_config_t config = USB_SERIAL_JTAG_DRIVER_CONFIG_DEFAULT();
    config.rx_buffer_size = 2048;
    return usb_serial_jtag_driver_install(&config) == ESP_OK;
}

// Starts the USB serial port over, as if the cable had been replugged. After light sleep it can
// stay silent otherwise (ESP-IDF fixed one cause of that after v5.5, 5677b88bd). Only from the
// console's own task, which is the driver's only reader.
void RestartUsbPort()
{
    (void)usb_serial_jtag_driver_uninstall();
    usb_serial_jtag_ll_phy_enable_pad(false);
    vTaskDelay(pdMS_TO_TICKS(300));  // long enough for the computer to notice
    PERIPH_RCC_ATOMIC() {
        usb_serial_jtag_ll_reset_register();
    }
    (void)InstallUsbDriver();  // switches the pad back on
}

// kst sleep-test [N]: light sleep and wake N times with no computer involved (#231), since the
// USB port goes away while asleep. After each wake, once Wi-Fi is back, it pulses the power
// chip's IRQ line as a PWR tap would. Each cycle adds a line to /.keepsake/sleep-test.txt, so a
// restart shows as a list that stops short.
void CommandSleepTest(const std::vector<std::string>& args)
{
    const int cycles = args.size() > 1 ? std::atoi(args[1].c_str()) : 20;
    Axp2101* pmic = waveshare_board::GetPmic();
    if (cycles < 1 || cycles > 1000 || pmic == nullptr) {
        ReplyError("sleep-test", "usage: sleep-test [1 to 1000]");
        return;
    }
    const std::string path = CardPath("/.keepsake/sleep-test.txt");
    const auto note = [&path](const char* mode, const std::string& line) {
        if (FILE* file = std::fopen(path.c_str(), mode); file != nullptr) {
            std::fprintf(file, "%s\n", line.c_str());
            std::fclose(file);
        }
    };
    note("wb", "start " + std::to_string(cycles));
    Reply(JsonWriter().Add("cmd", "sleep-test").Add("ok", true).Add("cycles", cycles).Finish());
    vTaskDelay(pdMS_TO_TICKS(500));
    for (int i = 1; i <= cycles; ++i) {
        // Busy (drawing, syncing the time): try again. Anything longer than a minute is a fault.
        int tries = 0;
        while (!device_sleep_runtime::TestLightSleep(2000) && ++tries < 60) {
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
        if (tries >= 60) {
            note("ab", "cycle " + std::to_string(i) + " wouldn't sleep");
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(12000));  // asleep for 2 s, then the screen, card and Wi-Fi
        const uint32_t interrupts = pmic->PulseInterruptLineForTest(20);
        vTaskDelay(pdMS_TO_TICKS(1000));
        note("ab", "cycle " + std::to_string(i) + " interrupts " + std::to_string(interrupts));
    }
    note("ab", "done");
    RestartUsbPort();
}

void CommandHelp()
{
    Reply(JsonWriter()
              .Add("cmd", "help")
              .Add("ok", true)
              .AddRaw("commands",
                      R"(["help","version","selftest","screen","screenshot",)"
                      R"("press <action|fn|up|down> [click|hold|double]","ls [/path]",)"
                      R"("press pwr [short|long]","time YYYY-MM-DD HH:MM [timezone]",)"
                      R"("get /path","put /path <base64>","rm /path","reboot","crash yes","sleep-test [N]","pmic-irq",)"
                      R"("ota [check|restart|fail-next yes|clear-bad]"])")
              .Finish());
}

void Run(const std::vector<std::string>& args)
{
    const std::string& command = args.empty() ? std::string() : args[0];
    if (command == "help" || command.empty()) CommandHelp();
    else if (command == "version") CommandVersion();
    else if (command == "selftest") CommandSelftest();
    else if (command == "time") CommandTime(args);
    else if (command == "screen") CommandScreen();
    else if (command == "screenshot") CommandScreenshot();
    else if (command == "press") CommandPress(args);
    else if (command == "ls") CommandList(args);
    else if (command == "get") CommandGet(args);
    else if (command == "put") CommandPut(args);
    else if (command == "rm") CommandRemove(args);
    else if (command == "ota") CommandOta(args);
    else if (command == "sleep-test") CommandSleepTest(args);
    else if (command == "pmic-irq") CommandPmicIrq();
    else if (command == "reboot") {
        Reply(JsonWriter().Add("cmd", "reboot").Add("ok", true).Finish());
        vTaskDelay(pdMS_TO_TICKS(100));
        esp_restart();
    } else if (command == "crash") {
        if (args.size() < 2 || args[1] != "yes") {
            ReplyError("crash", "say \"crash yes\": this crashes the firmware on purpose (#41 test)");
            return;
        }
        Reply(JsonWriter().Add("cmd", "crash").Add("ok", true).Finish());
        vTaskDelay(pdMS_TO_TICKS(100));
        std::abort();
    } else {
        ReplyError(command, "unknown command (try help)");
    }
}

void ConsoleTask(void*)
{
    std::string line;
    uint8_t buffer[128];
    while (true) {
        const int got = usb_serial_jtag_read_bytes(buffer, sizeof(buffer), portMAX_DELAY);
        for (int i = 0; i < got; ++i) {
            const char c = static_cast<char>(buffer[i]);
            if (c != '\n' && c != '\r') {
                if (line.size() < kMaxLineBytes * 24) {  // room for a 16 KB file in base64
                    line.push_back(c);
                }
                continue;
            }
            std::vector<std::string> words;
            if (board_test::ParseCommandLine(line, &words)) {
                Run(words);
            }
            line.clear();
        }
    }
}

}  // namespace

void Start()
{
    if (!InstallUsbDriver()) {
        ESP_LOGW(kTag, "USB serial driver unavailable; board test console off");
        return;
    }
    if (xTaskCreatePinnedToCore(ConsoleTask, "test_console", kStackBytes, nullptr,
                                chroninkle_task_config::kPriorityTestConsole, nullptr,
                                chroninkle_task_config::kSystemCore) != pdPASS) {
        ESP_LOGW(kTag, "Couldn't start the board test console");
        return;
    }
    ESP_LOGI(kTag, "Board test console ready (send \"kst help\")");
}

}  // namespace test_console_runtime

#else

namespace test_console_runtime {
void Start() {}
}  // namespace test_console_runtime

#endif
