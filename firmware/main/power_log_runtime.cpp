#include "power_log_runtime.h"

#include <sys/stat.h>

#include <cstdio>
#include <ctime>
#include <mutex>
#include <string>

#include "axp2101.h"
#include "esp_log.h"
#include "chroninkle_task_config.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "storage_service.h"
#include "waveshare_board.h"

namespace power_log_runtime {
namespace {

constexpr const char* kTag = "PowerLog";
constexpr int64_t kPeriodUs = 15LL * 60 * 1000 * 1000;
// Past this the log moves to power-old.csv and starts again (a few weeks of rows).
constexpr long kMaxBytes = 512 * 1024;
constexpr const char* kHeader =
    "unix_time,uptime_s,event,battery_mv,battery_pct,usb,charging,awake_s,display_sleep_s,"
    "light_sleep_s,detail\n";

std::mutex s_mutex;
esp_timer_handle_t s_timer = nullptr;
int s_stage = 0;
int64_t s_stage_since_us = 0;
int64_t s_stage_total_us[3] = {0, 0, 0};

std::string Folder()
{
    return std::string(storage_service::MountPoint()) + "/.keepsake";
}

void AddStageTimeLocked(int64_t now_us)
{
    if (s_stage_since_us > 0 && s_stage >= 0 && s_stage < 3) {
        s_stage_total_us[s_stage] += now_us - s_stage_since_us;
    }
    s_stage_since_us = now_us;
}

// The 15-minute row is written from its own small task: the esp_timer task's stack isn't
// sized for SD writes and printf.
TaskHandle_t s_task = nullptr;

void PowerLogTask(void*)
{
    while (true) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        Log("timer");
    }
}

void OnTimer(void*)
{
    if (s_task != nullptr) {
        xTaskNotifyGive(s_task);
    }
}

}  // namespace

void Start()
{
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_stage = 0;
        s_stage_since_us = esp_timer_get_time();
    }
    Log("boot");
    if (s_task == nullptr &&
        xTaskCreatePinnedToCore(PowerLogTask, "power_log", 4096, nullptr,
                                chroninkle_task_config::kPriorityStorage, &s_task,
                                chroninkle_task_config::kSystemCore) != pdPASS) {
        s_task = nullptr;
        return;
    }
    if (s_timer == nullptr) {
        esp_timer_create_args_t args = {};
        args.callback = &OnTimer;
        args.dispatch_method = ESP_TIMER_TASK;
        args.name = "power_log";
        // skip_unhandled_events: after a light sleep the missed periods collapse into one row.
        args.skip_unhandled_events = true;
        if (esp_timer_create(&args, &s_timer) == ESP_OK) {
            (void)esp_timer_start_periodic(s_timer, kPeriodUs);
        }
    }
}

void EnterStage(int stage)
{
    std::lock_guard<std::mutex> lock(s_mutex);
    AddStageTimeLocked(esp_timer_get_time());
    s_stage = stage;
}

void Log(const char* event, const char* detail)
{
    if (!storage_service::IsMounted()) {
        return;
    }
    int64_t totals[3] = {};
    const int64_t now_us = esp_timer_get_time();
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        AddStageTimeLocked(now_us);
        for (int i = 0; i < 3; ++i) {
            totals[i] = s_stage_total_us[i];
        }
    }

    int battery_mv = 0;
    int battery_pct = -1;
    bool usb = false;
    bool charging = false;
    if (Axp2101* pmic = waveshare_board::GetPmic(); pmic != nullptr) {
        battery_mv = pmic->getBattVoltage();
        battery_pct = pmic->getBatteryPercent();
        usb = pmic->isVbusGood();
        charging = pmic->isCharging();
    }

    const std::string folder = Folder();
    const std::string path = folder + "/power.csv";
    mkdir(folder.c_str(), 0775);
    struct stat info = {};
    const bool exists = stat(path.c_str(), &info) == 0;
    if (exists && info.st_size > kMaxBytes) {
        const std::string old = folder + "/power-old.csv";
        std::remove(old.c_str());
        std::rename(path.c_str(), old.c_str());
    }
    const bool fresh = !exists || info.st_size > kMaxBytes;
    FILE* file = std::fopen(path.c_str(), "a");
    if (file == nullptr) {
        ESP_LOGW(kTag, "Can't open %s", path.c_str());
        return;
    }
    if (fresh) {
        std::fputs(kHeader, file);
    }
    std::fprintf(file, "%lld,%lld,%s,%d,%d,%d,%d,%lld,%lld,%lld,%s\n",
                 static_cast<long long>(std::time(nullptr)),
                 static_cast<long long>(now_us / 1000000), event, battery_mv, battery_pct,
                 usb ? 1 : 0, charging ? 1 : 0, static_cast<long long>(totals[0] / 1000000),
                 static_cast<long long>(totals[1] / 1000000),
                 static_cast<long long>(totals[2] / 1000000), detail != nullptr ? detail : "");
    std::fclose(file);
}

}  // namespace power_log_runtime
