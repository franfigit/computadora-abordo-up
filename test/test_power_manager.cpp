#include <cassert>
#include <cstdio>
#include <cstring>

#include "Config.h"
#include "PowerManager.h"
#include "RacingScheduler.h"

static void test_racing_scheduler_injects_atrv_after_5s_zero_rpm() {
    RacingScheduler scheduler(5000);
    scheduler.reset(1000);

    // At 1000 ms: engine running -> no ATRV
    scheduler.recordRpmSample(2200, true, 1000);
    assert(std::strcmp(scheduler.nextQuery(1100).command, "010C1\r") == 0);

    // Engine stops: 0 RPM at 2000 ms
    scheduler.recordRpmSample(0, true, 2000);
    // At 7000 ms (exactly 5000 ms elapsed, not > 5000 ms): still 01051 (coolant at 6000) / 010C1
    assert(std::strcmp(scheduler.nextQuery(6000).command, "01051\r") == 0);
    assert(std::strcmp(scheduler.nextQuery(7000).command, "010C1\r") == 0);

    // At 7001 ms (> 5000 ms of 0 RPM): injects ATRV
    const ScheduledQuery q1 = scheduler.nextQuery(7001);
    assert(q1.kind == NormalQueryKind::BATTERY);
    assert(std::strcmp(q1.command, "ATRV\r") == 0);

    // Immediately after at 7100 ms: back to 010C1
    assert(std::strcmp(scheduler.nextQuery(7100).command, "010C1\r") == 0);

    // Next ATRV injected every 5000 ms -> at 12001 ms
    assert(std::strcmp(scheduler.nextQuery(11001).command, "01051\r") == 0);  // coolant at 11001 (6000 + 5000)
    assert(std::strcmp(scheduler.nextQuery(12000).command, "010C1\r") == 0);
    const ScheduledQuery q2 = scheduler.nextQuery(12001);
    assert(q2.kind == NormalQueryKind::BATTERY);
    assert(std::strcmp(q2.command, "ATRV\r") == 0);

    std::printf("test_racing_scheduler_injects_atrv_after_5s_zero_rpm: PASS\n");
}

static void test_racing_scheduler_no_data_and_rpm_resume_resets_timer() {
    RacingScheduler scheduler(5000);
    scheduler.reset(0);

    // NO DATA (valid = false) at 1000 ms
    scheduler.recordRpmSample(0, false, 1000);
    // At 4000 ms (3000 ms elapsed): RPM resumes -> resets idle timer
    scheduler.recordRpmSample(1500, true, 4000);
    assert(std::strcmp(scheduler.nextQuery(4500).command, "010C1\r") == 0);
    // Coolant at 5000 ms
    assert(std::strcmp(scheduler.nextQuery(5000).command, "01051\r") == 0);
    // At 6500 ms (would have been > 5000 ms from 1000 ms if not reset): still 010C1
    assert(std::strcmp(scheduler.nextQuery(6500).command, "010C1\r") == 0);

    // NO DATA again at 7000 ms -> ATRV triggers at 12001 ms
    scheduler.recordRpmSample(0, false, 7000);
    assert(std::strcmp(scheduler.nextQuery(10000).command, "01051\r") == 0);
    assert(std::strcmp(scheduler.nextQuery(12000).command, "010C1\r") == 0);
    const ScheduledQuery q = scheduler.nextQuery(12001);
    assert(q.kind == NormalQueryKind::BATTERY);
    assert(std::strcmp(q.command, "ATRV\r") == 0);

    std::printf("test_racing_scheduler_no_data_and_rpm_resume_resets_timer: PASS\n");
}

static void test_power_manager_30s_dim_and_60s_deep_sleep() {
    PowerManager power;
    power.begin();
    assert(power.dutyCycle() == Config::PWM_DUTY_DAY);
    assert(power.engineOffState() == EngineOffState::NORMAL);
    assert(!power.shouldEnterDeepSleep());

    // Uninitialized 0.0 V must NOT start engine-off countdown
    power.updateEngineOffState(0.0f, 0);
    power.updateEngineOffState(0.0f, 35000);
    assert(power.dutyCycle() == Config::PWM_DUTY_DAY);
    assert(!power.shouldEnterDeepSleep());

    // Voltage drops below 12.6 V at t = 10000 ms
    power.updateEngineOffState(12.2f, 10000);
    assert(power.dutyCycle() == Config::PWM_DUTY_DAY);
    assert(power.engineOffState() == EngineOffState::NORMAL);

    // At 29999 ms elapsed (t = 39999 ms): still normal Day brightness
    power.updateEngineOffState(12.1f, 39999);
    assert(power.dutyCycle() == Config::PWM_DUTY_DAY);
    assert(power.engineOffState() == EngineOffState::NORMAL);

    // At 30000 ms elapsed (t = 40000 ms): dims to 10%
    power.updateEngineOffState(12.1f, 40000);
    assert(power.engineOffState() == EngineOffState::DIMMED_10);
    assert(power.dutyCycle() == Config::PWM_DUTY_DIM_10);
    assert(!power.shouldEnterDeepSleep());

    // At 59999 ms elapsed (t = 69999 ms): still dimmed, not sleeping yet
    power.updateEngineOffState(11.9f, 69999);
    assert(power.engineOffState() == EngineOffState::DIMMED_10);
    assert(!power.shouldEnterDeepSleep());

    // At 60000 ms elapsed (t = 70000 ms): requests Deep Sleep
    power.updateEngineOffState(11.9f, 70000);
    assert(power.engineOffState() == EngineOffState::SLEEP_REQUESTED);
    assert(power.shouldEnterDeepSleep());
    assert(power.dutyCycle() == 0);

    std::printf("test_power_manager_30s_dim_and_60s_deep_sleep: PASS\n");
}

static void test_power_manager_voltage_recovery_resets_timer_and_restores_brightness() {
    PowerManager power;
    power.begin();
    power.setBrightnessMode(BrightnessMode::NIGHT);
    assert(power.dutyCycle() == Config::PWM_DUTY_NIGHT);

    // Drop below 12.6 V at t = 1000 ms, reach 30 s dim at t = 31000 ms
    power.updateEngineOffState(12.4f, 1000);
    power.updateEngineOffState(12.4f, 31000);
    assert(power.engineOffState() == EngineOffState::DIMMED_10);
    assert(power.dutyCycle() == Config::PWM_DUTY_DIM_10);

    // Voltage recovers to >= 12.6 V at t = 35000 ms -> restores Night brightness & resets timer
    power.updateEngineOffState(12.6f, 35000);
    assert(power.engineOffState() == EngineOffState::NORMAL);
    assert(power.dutyCycle() == Config::PWM_DUTY_NIGHT);
    assert(!power.shouldEnterDeepSleep());

    // Dropping again at t = 40000 ms must require a full 30 s (not resume from 30 s)
    power.updateEngineOffState(12.3f, 40000);
    power.updateEngineOffState(12.3f, 69999);
    assert(power.engineOffState() == EngineOffState::NORMAL);
    assert(power.dutyCycle() == Config::PWM_DUTY_NIGHT);

    power.updateEngineOffState(12.3f, 70000);
    assert(power.engineOffState() == EngineOffState::DIMMED_10);
    assert(power.dutyCycle() == Config::PWM_DUTY_DIM_10);

    std::printf("test_power_manager_voltage_recovery_resets_timer_and_restores_brightness: PASS\n");
}

int main() {
    test_racing_scheduler_injects_atrv_after_5s_zero_rpm();
    test_racing_scheduler_no_data_and_rpm_resume_resets_timer();
    test_power_manager_30s_dim_and_60s_deep_sleep();
    test_power_manager_voltage_recovery_resets_timer_and_restores_brightness();
    return 0;
}
