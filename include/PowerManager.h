#pragma once

#include <cstdint>

#include "Config.h"

enum class BrightnessMode : uint8_t {
    DAY = 0,
    NIGHT = 1
};

/**
 * Controls the ST7789 backlight via LEDC PWM on GPIO 15 (5 kHz, 8-bit)
 * and holds pure C++ Day (100% / 255) <-> Night (25% / 64) state.
 */
class PowerManager {
public:
    PowerManager() = default;

    void begin();
    BrightnessMode toggleBrightness();
    void setBrightnessMode(BrightnessMode mode);

    BrightnessMode brightnessMode() const { return mode_; }
    uint8_t dutyCycle() const {
        return (mode_ == BrightnessMode::DAY) ? Config::PWM_DUTY_DAY
                                              : Config::PWM_DUTY_NIGHT;
    }

private:
    void applyBrightness();

    BrightnessMode mode_ = BrightnessMode::DAY;
    bool initialized_ = false;
};
