#include "ShiftLight.h"

namespace {
constexpr uint16_t RGB565_BLACK  = 0x0000;  // #000000
constexpr uint16_t RGB565_WHITE  = 0xFFFF;  // #FFFFFF
constexpr uint16_t RGB565_YELLOW = 0xFF20;  // #FFE600
constexpr uint16_t RGB565_RED    = 0xF800;  // #FF0000
}  // namespace

ShiftZone ShiftLightController::zoneForRpm(uint16_t rpm) {
    if (rpm >= Config::RPM_OVER_REV) {
        return ShiftZone::SHIFT_BLINK;
    }
    if (rpm >= Config::RPM_SHIFT_OPTIMAL) {
        return ShiftZone::SHIFT_SOLID;
    }
    if (rpm >= Config::RPM_PRE_ALERT) {
        return ShiftZone::PREP;
    }
    return ShiftZone::READY;
}

void ShiftLightController::reset() {
    hasState_ = false;
    currentZone_ = ShiftZone::READY;
    blinkOn_ = true;
    blinkPhaseStartMs_ = 0;
}

ShiftLightState ShiftLightController::update(uint16_t rpm, uint32_t nowMs) {
    const ShiftZone nextZone = zoneForRpm(rpm);
    bool changed = !hasState_ || (nextZone != currentZone_);

    if (nextZone != currentZone_ || !hasState_) {
        currentZone_ = nextZone;
        blinkOn_ = true;
        blinkPhaseStartMs_ = nowMs;
        hasState_ = true;
    } else if (currentZone_ == ShiftZone::SHIFT_BLINK &&
               (nowMs - blinkPhaseStartMs_) >= blinkHalfPeriodMs_) {
        blinkOn_ = !blinkOn_;
        blinkPhaseStartMs_ = nowMs;
        changed = true;
    }

    ShiftLightState out;
    out.zone = currentZone_;
    out.blinkOn = blinkOn_;
    out.backgroundChanged = changed;

    switch (currentZone_) {
        case ShiftZone::READY:
            out.bgColorRgb565 = RGB565_BLACK;
            out.fgColorRgb565 = RGB565_WHITE;
            out.label = "READY";
            break;
        case ShiftZone::PREP:
            out.bgColorRgb565 = RGB565_YELLOW;
            out.fgColorRgb565 = RGB565_BLACK;
            out.label = "PREP";
            break;
        case ShiftZone::SHIFT_SOLID:
            out.bgColorRgb565 = RGB565_RED;
            out.fgColorRgb565 = RGB565_WHITE;
            out.label = "SHIFT!";
            break;
        case ShiftZone::SHIFT_BLINK:
            out.bgColorRgb565 = blinkOn_ ? RGB565_RED : RGB565_BLACK;
            out.fgColorRgb565 = RGB565_WHITE;
            out.label = "SHIFT!";
            break;
    }

    return out;
}
