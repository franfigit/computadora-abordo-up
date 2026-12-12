#pragma once

#include <cstdint>

#include "Config.h"

enum class BrightnessMode : uint8_t {
    DAY = 0,
    NIGHT = 1
};

enum class EngineOffState : uint8_t {
    NORMAL = 0,
    DIMMED_10 = 1,
    SLEEP_REQUESTED = 2
};

/**
 * Controls the ST7789 backlight via LEDC PWM on GPIO 15 (5 kHz, 8-bit),
 * holds pure C++ Day (100% / 255) <-> Night (25% / 64) state,
 * and manages engine-off voltage-drop dimming (30 s) and Deep Sleep (60 s).
 */
class PowerManager {
public:
    PowerManager() = default;

    void begin();
    BrightnessMode toggleBrightness();
    void setBrightnessMode(BrightnessMode mode);
    void updateEngineOffState(float batteryVoltageV, uint32_t nowMs);
    void enterDeepSleep();

    BrightnessMode brightnessMode() const { return mode_; }
    EngineOffState engineOffState() const { return engineOffState_; }
    bool shouldEnterDeepSleep() const { return engineOffState_ == EngineOffState::SLEEP_REQUESTED; }
    uint8_t dutyCycle() const;

private:
    void applyBrightness();

    BrightnessMode mode_ = BrightnessMode::DAY;
    EngineOffState engineOffState_ = EngineOffState::NORMAL;
    bool initialized_ = false;
    bool lowVoltageActive_ = false;
    uint32_t lowVoltageSinceMs_ = 0;
};
