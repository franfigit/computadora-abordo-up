#pragma once

#include <cstdint>

#include "Config.h"
#include "PowerManager.h"
#include "VehicleData.h"

enum class ButtonGesture : uint8_t {
    NONE = 0,
    SHORT_PRESS = 1,
    DOUBLE_TAP = 2,
    LONG_PRESS = 3
};

/**
 * Pure C++ state machine for single-button gesture recognition:
 * - Debounce (default 50 ms)
 * - Short press (< 400 ms, emitted after 350 ms double-tap window expires)
 * - Double-tap (< 350 ms between clicks)
 * - Long press (> 900 ms, emitted on hold without triggering short/double on release)
 */
class ButtonGestureEngine {
public:
    struct Timings {
        uint32_t debounceMs = Config::BTN_DEBOUNCE_MS;
        uint32_t shortPressMaxMs = Config::BTN_SHORT_PRESS_MAX_MS;
        uint32_t doubleTapWindowMs = Config::BTN_DOUBLE_TAP_WINDOW_MS;
        uint32_t longPressMs = Config::BTN_LONG_PRESS_MS;
    };

    ButtonGestureEngine() = default;
    explicit ButtonGestureEngine(Timings timings) : timings_(timings) {}

    ButtonGesture update(bool rawPressed, uint32_t nowMs);

private:
    Timings timings_{};
    bool lastRawPressed_ = false;
    bool debouncedPressed_ = false;
    uint32_t lastRawChangeMs_ = 0;
    uint32_t pressStartMs_ = 0;
    uint32_t lastReleaseMs_ = 0;
    bool pendingSingleTap_ = false;
    bool longPressEmitted_ = false;
    bool ignoreUntilRelease_ = false;
};

/**
 * Hardware wrapper around ButtonGestureEngine for GPIO 27 (INPUT_PULLUP).
 */
class ButtonManager {
public:
    ButtonManager() = default;

    void begin();
    ButtonGesture poll(uint32_t nowMs);
    ButtonGesture update(bool rawPressed, uint32_t nowMs) {
        return engine_.update(rawPressed, nowMs);
    }

    /**
     * Applies a recognized gesture to VehicleData and PowerManager.
     * Returns true if the display static layout should be invalidated.
     */
    static bool applyGesture(ButtonGesture gesture, VehicleData& data, PowerManager& power);

private:
    ButtonGestureEngine engine_{};
};
