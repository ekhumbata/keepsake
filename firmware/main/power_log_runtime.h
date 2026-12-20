#ifndef POWER_LOG_RUNTIME_H_
#define POWER_LOG_RUNTIME_H_

#include <cstdint>

// The power log (#5): one CSV row on the SD card, `.keepsake/power.csv`, at start-up, before a
// shutdown, around every light sleep and every 15 minutes while awake or resting. Each row has
// the battery (mV, %), USB, and how long Keepsake has spent awake, resting (display sleep) and in
// light sleep since start-up, so a night's drain per stage can be read off without lab gear.
// See docs/power.md. Writes are one short append each; nothing is kept open.
namespace power_log_runtime {

void Start();  // the start-up row and the 15-minute timer
// Stage bookkeeping from the sleep runtime. `stage`: 0 awake, 1 display sleep, 2 light sleep.
void EnterStage(int stage);
// Appends a row now. `event` is a short word ("boot", "light_sleep", "wake", "timer", ...);
// `detail` is free text (the wake cause), may be empty.
void Log(const char* event, const char* detail = "");

}  // namespace power_log_runtime

#endif  // POWER_LOG_RUNTIME_H_
