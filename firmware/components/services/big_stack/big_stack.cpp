#include "big_stack.h"

#include <mutex>

#include "chroninkle_task_config.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

namespace big_stack {
namespace {

constexpr uint32_t kStackBytes = 24 * 1024;

struct Job {
    const std::function<void()>* work = nullptr;
    SemaphoreHandle_t done = nullptr;
};

std::once_flag s_once;
QueueHandle_t s_queue = nullptr;
TaskHandle_t s_task = nullptr;
// One job at a time: the worker is shared.
std::mutex s_run_mutex;

void Worker(void*)
{
    Job job;
    while (true) {
        if (xQueueReceive(s_queue, &job, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        (*job.work)();
        xSemaphoreGive(job.done);
    }
}

void Start()
{
    s_queue = xQueueCreate(1, sizeof(Job));
    if (s_queue == nullptr) {
        return;
    }
    if (xTaskCreatePinnedToCoreWithCaps(Worker, "big_stack", kStackBytes, nullptr,
                                        chroninkle_task_config::kPriorityPhotoPrepare, &s_task,
                                        chroninkle_task_config::kAppCore,
                                        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        s_task = nullptr;
    }
}

}  // namespace

void Run(const std::function<void()>& work)
{
    std::call_once(s_once, Start);
    if (s_task == nullptr || xTaskGetCurrentTaskHandle() == s_task) {
        work();  // no worker (out of memory), or already on it
        return;
    }
    std::lock_guard<std::mutex> lock(s_run_mutex);
    StaticSemaphore_t storage;
    Job job{&work, xSemaphoreCreateBinaryStatic(&storage)};
    if (xQueueSend(s_queue, &job, portMAX_DELAY) != pdTRUE) {
        work();
        return;
    }
    // While the worker runs, this task waits, so a caller's CPU boost still applies.
    xSemaphoreTake(job.done, portMAX_DELAY);
}

}  // namespace big_stack
