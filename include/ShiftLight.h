#pragma once

#include <cstdint>

#include "Config.h"

enum class ShiftZone : uint8_t {
    READY = 0,       // < 5200 RPM: black #000000
    PREP = 1,        // 5200-5699 RPM: yellow #FFE600
    SHIFT_SOLID = 2, // 5700-5999 RPM: solid red #FF0000
    SHIFT_BLINK = 3  // >= 6000 RPM: 10 Hz blinking red #FF0000 / #000000
};

struct ShiftLightState {
    ShiftZone zone = ShiftZone::READY;
    bool blinkOn = true;
    uint16_t bgColorRgb565 = 0x0000;
    uint16_t fgColorRgb565 = 0xFFFF;
    const char* label = "READY";
    bool backgroundChanged = false;
};

/**
 * Pure C++ Shift-Light zone & 10 Hz blink state machine.
 * Tracks zone and blink-phase transitions so SPI background/text redraws
 * only happen when the zone or blink phase actually changes.
 */
class ShiftLightController {
public:
    explicit ShiftLightController(uint32_t blinkHalfPeriodMs = Config::SHIFT_BLINK_HALF_PERIOD_MS)
        : blinkHalfPeriodMs_(blinkHalfPeriodMs) {}

    ShiftLightState update(uint16_t rpm, uint32_t nowMs);
    void reset();

    static ShiftZone zoneForRpm(uint16_t rpm);

private:
    uint32_t blinkHalfPeriodMs_;
    bool hasState_ = false;
    ShiftZone currentZone_ = ShiftZone::READY;
    bool blinkOn_ = true;
    uint32_t blinkPhaseStartMs_ = 0;
};
