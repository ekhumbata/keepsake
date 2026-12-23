#ifndef __AXP2101_H__
#define __AXP2101_H__

#include <driver/gpio.h>
#include <freertos/FreeRTOS.h>

#include <atomic>
#include <functional>
#include <cstdint>
#include <mutex>

#include "xpowers_axp2101_driver.h"

class Axp2101 : public Axp2101Driver {
public:
    enum class PowerKeyPressOffTime : uint8_t {
        k4S = 0,
        k6S = 1,
        k8S = 2,
        k10S = 3,
    };

    enum class PowerKeyPressOnTime : uint8_t {
        k128Ms = 0,
        k512Ms = 1,
        k1S = 2,
        k2S = 3,
    };

    enum class IrqLevelTime : uint8_t {
        k1S = 0,
        k1_5S = 1,
        k2S = 2,
        k2_5S = 3,
    };

    struct InterruptEvent {
        int level = -1;
        uint64_t irq_status = 0;
    };

    using InterruptCallback = std::function<void(const InterruptEvent&)>;

    // Raw ADC registers for diagnostics (the self-test), read straight from the chip with none
    // of the driver's gating. -1 / 0 mean the read failed or the ADC has no sample yet.
    struct AdcSnapshot {
        int channel_ctrl = -1;  // 0x30: bit 4 die temperature, bit 2 VBUS, bit 0 battery
        int status2 = -1;       // 0x01: bit 3 set while the input voltage limit (VINDPM) is active
        uint16_t vbus_mv = 0;   // 0x38/0x39, 1 mV per LSB
        uint16_t die_raw = 0;   // 0x3C/0x3D
    };
    AdcSnapshot ReadAdcSnapshot();

    Axp2101(i2c_master_bus_handle_t i2c_bus, uint8_t addr,
            gpio_num_t interrupt_pin = GPIO_NUM_NC,
            uint32_t scl_speed_hz = 100 * 1000);

    bool IsCharging();
    bool IsDischarging();
    bool IsChargingDone();
    int GetBatteryLevel();
    float GetTemperature();
    void SetPowerKeyPressOffTime(PowerKeyPressOffTime time);
    void SetPowerKeyPressOnTime(PowerKeyPressOnTime time);
    void SetIrqLevelTime(IrqLevelTime time);
    void SetButtonPowerOffEnabled(bool enabled);
    void EnablePowerKeyIrq(bool include_vbus = true);
    void ClearIrqStatus();
    uint64_t GetIrqStatus();
    void PowerOff();
    int GetInterruptLevel() const;
    void SetInterruptCallback(InterruptCallback callback);

    // Light sleep uses the IRQ line as a wake source, and gpio_wakeup_enable() makes the pin's
    // interrupt level-triggered (light sleep only wakes on a level). gpio_wakeup_disable()
    // leaves it that way: the next IRQ, a PWR tap or a cable, then fired without end until the
    // interrupt watchdog restarted the board (#231). Suspend before arming the wake; Resume
    // after disarming it puts the edge trigger back and handles whatever arrived meanwhile.
    void SuspendInterrupt();
    void ResumeInterrupt();

    // Board test (#231): pulls the (open-drain) IRQ line low for `milliseconds`, as the chip
    // does, and returns how many interrupts that caused: 2, one per edge, when all is well.
    uint32_t PulseInterruptLineForTest(uint32_t milliseconds);

private:
    static void IRAM_ATTR InterruptIsrHandler(void* arg);
    static void InterruptTaskEntry(void* arg);
    void InterruptTask();
    esp_err_t ConfigureInterruptPin();

    gpio_num_t interrupt_pin_ = GPIO_NUM_NC;
    std::atomic<uint32_t> interrupt_count_{0};
    QueueHandle_t interrupt_isr_queue_ = nullptr;
    TaskHandle_t interrupt_task_handle_ = nullptr;
    // Guards interrupt_callback_: SetInterruptCallback() is called from app init while
    // InterruptTask() (a separate task, started in the constructor) may already be running.
    std::mutex interrupt_callback_mutex_;
    InterruptCallback interrupt_callback_;
};

#endif
