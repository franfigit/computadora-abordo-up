#include <cassert>
#include <iostream>

#include "ButtonManager.h"
#include "PowerManager.h"
#include "VehicleData.h"

namespace {

void test_short_press_after_debounce_and_double_tap_window() {
    ButtonGestureEngine engine;

    // Idle
    assert(engine.update(false, 0) == ButtonGesture::NONE);

    // Raw press at t=100, must debounce for 50 ms
    assert(engine.update(true, 100) == ButtonGesture::NONE);
    assert(engine.update(true, 149) == ButtonGesture::NONE);
    assert(engine.update(true, 150) == ButtonGesture::NONE);  // Debounced press at t=150

    // Release at t=250 (100 ms press < 400 ms), must debounce for 50 ms
    assert(engine.update(false, 250) == ButtonGesture::NONE);
    assert(engine.update(false, 299) == ButtonGesture::NONE);
    assert(engine.update(false, 300) == ButtonGesture::NONE);  // Debounced release at t=300

    // Still within 350 ms double-tap window -> must NOT emit SHORT_PRESS yet
    assert(engine.update(false, 649) == ButtonGesture::NONE);

    // At t=650 (350 ms after debounced release at 300) -> emits SHORT_PRESS
    assert(engine.update(false, 650) == ButtonGesture::SHORT_PRESS);

    // Subsequent idle polls emit NONE
    assert(engine.update(false, 700) == ButtonGesture::NONE);
}

void test_debounce_rejects_short_glitches() {
    ButtonGestureEngine engine;

    // 30 ms bounce (< 50 ms) should be ignored completely
    assert(engine.update(true, 100) == ButtonGesture::NONE);
    assert(engine.update(true, 129) == ButtonGesture::NONE);
    assert(engine.update(false, 130) == ButtonGesture::NONE);
    assert(engine.update(false, 600) == ButtonGesture::NONE);
}

void test_double_tap_within_350ms_window() {
    ButtonGestureEngine engine;

    // First click: press at t=100 (debounced 150), release at t=220 (debounced 270)
    assert(engine.update(true, 100) == ButtonGesture::NONE);
    assert(engine.update(true, 150) == ButtonGesture::NONE);
    assert(engine.update(false, 220) == ButtonGesture::NONE);
    assert(engine.update(false, 270) == ButtonGesture::NONE);

    // Second click within 350 ms of debounced release (t=270 + 180 = 450, debounced at 500 -> delta 230 < 350)
    assert(engine.update(true, 450) == ButtonGesture::NONE);
    assert(engine.update(true, 500) == ButtonGesture::DOUBLE_TAP);

    // Releasing the second click must NOT emit SHORT_PRESS or another DOUBLE_TAP
    assert(engine.update(false, 580) == ButtonGesture::NONE);
    assert(engine.update(false, 630) == ButtonGesture::NONE);
    assert(engine.update(false, 1200) == ButtonGesture::NONE);
}

void test_long_press_over_900ms_and_clean_release() {
    ButtonGestureEngine engine;

    // Press at t=1000 -> debounced press at t=1050
    assert(engine.update(true, 1000) == ButtonGesture::NONE);
    assert(engine.update(true, 1050) == ButtonGesture::NONE);

    // At 900 ms held (t=1950), not yet (> 900 ms)
    assert(engine.update(true, 1950) == ButtonGesture::NONE);

    // At 901 ms held (t=1951) -> emits LONG_PRESS immediately while held
    assert(engine.update(true, 1951) == ButtonGesture::LONG_PRESS);

    // Holding longer does NOT re-emit LONG_PRESS
    assert(engine.update(true, 2200) == ButtonGesture::NONE);

    // Releasing after LONG_PRESS must NOT emit SHORT_PRESS or DOUBLE_TAP
    assert(engine.update(false, 2300) == ButtonGesture::NONE);
    assert(engine.update(false, 2350) == ButtonGesture::NONE);
    assert(engine.update(false, 3000) == ButtonGesture::NONE);
}

void test_medium_hold_dead_zone_400_to_900ms_emits_nothing() {
    ButtonGestureEngine engine;

    // Press at t=100 -> debounced at t=150
    assert(engine.update(true, 100) == ButtonGesture::NONE);
    assert(engine.update(true, 150) == ButtonGesture::NONE);

    // Release at t=600 -> debounced at t=650 (500 ms held: >= 400 and <= 900)
    assert(engine.update(false, 600) == ButtonGesture::NONE);
    assert(engine.update(false, 650) == ButtonGesture::NONE);
    assert(engine.update(false, 1200) == ButtonGesture::NONE);
}

void test_power_manager_brightness_day_and_night_toggle() {
    PowerManager power;

    // Defaults to DAY (100% -> 255)
    assert(power.brightnessMode() == BrightnessMode::DAY);
    assert(power.dutyCycle() == 255);

    // Toggle -> NIGHT (25% -> 64)
    assert(power.toggleBrightness() == BrightnessMode::NIGHT);
    assert(power.brightnessMode() == BrightnessMode::NIGHT);
    assert(power.dutyCycle() == 64);

    // Toggle back -> DAY (100% -> 255)
    assert(power.toggleBrightness() == BrightnessMode::DAY);
    assert(power.brightnessMode() == BrightnessMode::DAY);
    assert(power.dutyCycle() == 255);
}

void test_gesture_dispatch_mode_subview_and_brightness() {
    VehicleData data;
    PowerManager power;

    assert(data.current_mode == OperatingMode::MODE_NORMAL);
    assert(data.normal_subview == NormalSubView::VIEW_TRIP);

    // SHORT_PRESS in MODE_NORMAL toggles VIEW_TRIP <-> VIEW_DIAG and requests redraw
    assert(ButtonManager::applyGesture(ButtonGesture::SHORT_PRESS, data, power) == true);
    assert(data.normal_subview == NormalSubView::VIEW_DIAG);
    assert(ButtonManager::applyGesture(ButtonGesture::SHORT_PRESS, data, power) == true);
    assert(data.normal_subview == NormalSubView::VIEW_TRIP);

    // DOUBLE_TAP toggles brightness in MODE_NORMAL without changing mode/subview
    assert(ButtonManager::applyGesture(ButtonGesture::DOUBLE_TAP, data, power) == false);
    assert(power.brightnessMode() == BrightnessMode::NIGHT);
    assert(data.current_mode == OperatingMode::MODE_NORMAL);

    // LONG_PRESS toggles MODE_NORMAL -> MODE_RACING and requests redraw
    assert(ButtonManager::applyGesture(ButtonGesture::LONG_PRESS, data, power) == true);
    assert(data.current_mode == OperatingMode::MODE_RACING);

    // SHORT_PRESS in MODE_RACING does NOT toggle Normal sub-view
    assert(ButtonManager::applyGesture(ButtonGesture::SHORT_PRESS, data, power) == false);
    assert(data.normal_subview == NormalSubView::VIEW_TRIP);

    // DOUBLE_TAP still toggles brightness in MODE_RACING
    assert(ButtonManager::applyGesture(ButtonGesture::DOUBLE_TAP, data, power) == false);
    assert(power.brightnessMode() == BrightnessMode::DAY);

    // LONG_PRESS toggles MODE_RACING -> MODE_NORMAL
    assert(ButtonManager::applyGesture(ButtonGesture::LONG_PRESS, data, power) == true);
    assert(data.current_mode == OperatingMode::MODE_NORMAL);
}

}  // namespace

int main() {
    test_short_press_after_debounce_and_double_tap_window();
    std::cout << "test_short_press_after_debounce_and_double_tap_window: PASS\n";
    test_debounce_rejects_short_glitches();
    std::cout << "test_debounce_rejects_short_glitches: PASS\n";
    test_double_tap_within_350ms_window();
    std::cout << "test_double_tap_within_350ms_window: PASS\n";
    test_long_press_over_900ms_and_clean_release();
    std::cout << "test_long_press_over_900ms_and_clean_release: PASS\n";
    test_medium_hold_dead_zone_400_to_900ms_emits_nothing();
    std::cout << "test_medium_hold_dead_zone_400_to_900ms_emits_nothing: PASS\n";
    test_power_manager_brightness_day_and_night_toggle();
    std::cout << "test_power_manager_brightness_day_and_night_toggle: PASS\n";
    test_gesture_dispatch_mode_subview_and_brightness();
    std::cout << "test_gesture_dispatch_mode_subview_and_brightness: PASS\n";
    return 0;
}
