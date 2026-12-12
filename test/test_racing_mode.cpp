#include <cassert>
#include <iostream>
#include <string_view>

#include "AutoRacingSwitcher.h"
#include "RacingScheduler.h"
#include "ShiftLight.h"
#include "VehicleData.h"

namespace {

void test_racing_scheduler_continuous_rpm_and_5s_coolant_injection() {
    RacingScheduler sched;
    sched.reset(1000);

    // Continuous 010C1 RPM polling before 5000 ms has elapsed
    auto q0 = sched.nextQuery(1000);
    assert(q0.kind == NormalQueryKind::RPM);
    assert(std::string_view(q0.command) == "010C1\r");

    auto q1 = sched.nextQuery(3500);
    assert(q1.kind == NormalQueryKind::RPM);
    assert(std::string_view(q1.command) == "010C1\r");

    auto q2 = sched.nextQuery(5999);
    assert(q2.kind == NormalQueryKind::RPM);
    assert(std::string_view(q2.command) == "010C1\r");

    // At 5000 ms elapsed (1000 + 5000 = 6000), inject 01051 coolant
    auto q3 = sched.nextQuery(6000);
    assert(q3.kind == NormalQueryKind::COOLANT);
    assert(std::string_view(q3.command) == "01051\r");

    // Immediately after injection, resume continuous 010C1
    auto q4 = sched.nextQuery(6050);
    assert(q4.kind == NormalQueryKind::RPM);
    assert(std::string_view(q4.command) == "010C1\r");

    // Next coolant injection at 6000 + 5000 = 11000 ms
    auto q5 = sched.nextQuery(11000);
    assert(q5.kind == NormalQueryKind::COOLANT);
    assert(std::string_view(q5.command) == "01051\r");
}

void test_thermal_watchdog_raises_and_clears_overheat_at_103c() {
    assert(RacingScheduler::evaluateOverheat(102, ALERT_NONE) == ALERT_NONE);
    assert((RacingScheduler::evaluateOverheat(103, ALERT_NONE) & ALERT_OVERHEAT) != 0);
    assert((RacingScheduler::evaluateOverheat(110, ALERT_NONE) & ALERT_OVERHEAT) != 0);
    assert(RacingScheduler::evaluateOverheat(102, ALERT_OVERHEAT) == ALERT_NONE);
}

void test_shift_light_zones_and_transition_only_redraws() {
    ShiftLightController sl;

    // First update at 3000 RPM -> READY (black #000000), backgroundChanged = true
    auto s0 = sl.update(3000, 100);
    assert(s0.zone == ShiftZone::READY);
    assert(s0.bgColorRgb565 == 0x0000);
    assert(s0.fgColorRgb565 == 0xFFFF);
    assert(std::string_view(s0.label) == "READY");
    assert(s0.backgroundChanged == true);

    // Stay in READY at 5199 RPM -> backgroundChanged = false
    auto s1 = sl.update(5199, 116);
    assert(s1.zone == ShiftZone::READY);
    assert(s1.backgroundChanged == false);

    // Enter PREP at 5200 RPM -> yellow #FFE600 (0xFF20), black text, backgroundChanged = true
    auto s2 = sl.update(5200, 132);
    assert(s2.zone == ShiftZone::PREP);
    assert(s2.bgColorRgb565 == 0xFF20);
    assert(s2.fgColorRgb565 == 0x0000);
    assert(std::string_view(s2.label) == "PREP");
    assert(s2.backgroundChanged == true);

    // Stay in PREP at 5699 RPM -> backgroundChanged = false
    auto s3 = sl.update(5699, 148);
    assert(s3.zone == ShiftZone::PREP);
    assert(s3.backgroundChanged == false);

    // Enter SHIFT_SOLID at 5700 RPM -> solid red #FF0000 (0xF800), white text
    auto s4 = sl.update(5700, 164);
    assert(s4.zone == ShiftZone::SHIFT_SOLID);
    assert(s4.bgColorRgb565 == 0xF800);
    assert(s4.fgColorRgb565 == 0xFFFF);
    assert(std::string_view(s4.label) == "SHIFT!");
    assert(s4.backgroundChanged == true);

    // Stay in SHIFT_SOLID at 5999 RPM -> backgroundChanged = false
    auto s5 = sl.update(5999, 180);
    assert(s5.zone == ShiftZone::SHIFT_SOLID);
    assert(s5.backgroundChanged == false);
}

void test_shift_light_over_rev_10hz_blink_every_50ms() {
    ShiftLightController sl;

    // Enter SHIFT_BLINK at 6000 RPM, t = 1000 -> red on, backgroundChanged = true
    auto b0 = sl.update(6000, 1000);
    assert(b0.zone == ShiftZone::SHIFT_BLINK);
    assert(b0.blinkOn == true);
    assert(b0.bgColorRgb565 == 0xF800);
    assert(std::string_view(b0.label) == "SHIFT!");
    assert(b0.backgroundChanged == true);

    // At t = 1049 (49 ms elapsed) -> no blink toggle yet
    auto b1 = sl.update(6100, 1049);
    assert(b1.zone == ShiftZone::SHIFT_BLINK);
    assert(b1.blinkOn == true);
    assert(b1.bgColorRgb565 == 0xF800);
    assert(b1.backgroundChanged == false);

    // At t = 1050 (50 ms elapsed) -> toggles off to black #000000, backgroundChanged = true
    auto b2 = sl.update(6100, 1050);
    assert(b2.zone == ShiftZone::SHIFT_BLINK);
    assert(b2.blinkOn == false);
    assert(b2.bgColorRgb565 == 0x0000);
    assert(b2.fgColorRgb565 == 0xFFFF);
    assert(b2.backgroundChanged == true);

    // At t = 1100 (another 50 ms) -> toggles back on to red #FF0000, backgroundChanged = true
    auto b3 = sl.update(6200, 1100);
    assert(b3.zone == ShiftZone::SHIFT_BLINK);
    assert(b3.blinkOn == true);
    assert(b3.bgColorRgb565 == 0xF800);
    assert(b3.backgroundChanged == true);

    // Dropping below 6000 RPM returns to SHIFT_SOLID (solid red) cleanly
    auto b4 = sl.update(5800, 1116);
    assert(b4.zone == ShiftZone::SHIFT_SOLID);
    assert(b4.blinkOn == true);
    assert(b4.bgColorRgb565 == 0xF800);
    assert(b4.backgroundChanged == true);
}

void test_auto_racing_switcher_thresholds_and_manual_override() {
    // Disabled switcher never changes mode
    {
        AutoRacingSwitcher disabled(false);
        OperatingMode mode = OperatingMode::MODE_NORMAL;
        assert(!disabled.update(5000, true, 1000, mode));
        assert(mode == OperatingMode::MODE_NORMAL);
    }

    // Enabled switcher: > 4200 enters Racing; < 2500 for 4000 ms returns to Normal
    AutoRacingSwitcher sw(true);
    OperatingMode mode = OperatingMode::MODE_NORMAL;

    assert(!sw.update(4200, true, 1000, mode));
    assert(mode == OperatingMode::MODE_NORMAL);

    assert(sw.update(4201, true, 1100, mode));
    assert(mode == OperatingMode::MODE_RACING);

    // Below 2500 for 3999 ms -> still MODE_RACING
    assert(!sw.update(2499, true, 2000, mode));
    assert(!sw.update(2499, true, 5999, mode));
    assert(mode == OperatingMode::MODE_RACING);

    // Dipping back >= 2500 resets the 4000 ms exit timer
    assert(!sw.update(2500, true, 6000, mode));
    assert(!sw.update(2000, true, 7000, mode));
    assert(!sw.update(2000, true, 10999, mode));
    assert(mode == OperatingMode::MODE_RACING);

    // Full 4000 ms below 2500 -> returns to MODE_NORMAL
    assert(sw.update(2000, true, 11000, mode));
    assert(mode == OperatingMode::MODE_NORMAL);

    // Manual override: entering Racing manually at low RPM is not auto-exited
    mode = OperatingMode::MODE_RACING;
    sw.notifyManualModeChange(OperatingMode::MODE_RACING);
    assert(!sw.update(1500, true, 12000, mode));
    assert(!sw.update(1500, true, 20000, mode));
    assert(mode == OperatingMode::MODE_RACING);

    // Manual override: exiting Racing manually while RPM > 4200 suppresses re-entry until RPM <= 4200
    mode = OperatingMode::MODE_NORMAL;
    sw.notifyManualModeChange(OperatingMode::MODE_NORMAL);
    assert(!sw.update(4800, true, 21000, mode));
    assert(mode == OperatingMode::MODE_NORMAL);

    // Once RPM drops <= 4200, auto-entry is re-armed
    assert(!sw.update(4000, true, 22000, mode));
    assert(sw.update(4300, true, 23000, mode));
    assert(mode == OperatingMode::MODE_RACING);
}

}  // namespace

int main() {
    test_racing_scheduler_continuous_rpm_and_5s_coolant_injection();
    std::cout << "test_racing_scheduler_continuous_rpm_and_5s_coolant_injection: PASS\n";
    test_thermal_watchdog_raises_and_clears_overheat_at_103c();
    std::cout << "test_thermal_watchdog_raises_and_clears_overheat_at_103c: PASS\n";
    test_shift_light_zones_and_transition_only_redraws();
    std::cout << "test_shift_light_zones_and_transition_only_redraws: PASS\n";
    test_shift_light_over_rev_10hz_blink_every_50ms();
    std::cout << "test_shift_light_over_rev_10hz_blink_every_50ms: PASS\n";
    test_auto_racing_switcher_thresholds_and_manual_override();
    std::cout << "test_auto_racing_switcher_thresholds_and_manual_override: PASS\n";
    return 0;
}
