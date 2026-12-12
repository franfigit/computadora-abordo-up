#include "ButtonManager.h"

#ifdef ARDUINO
#include <Arduino.h>
#endif

ButtonGesture ButtonGestureEngine::update(bool rawPressed, uint32_t nowMs) {
    if (rawPressed != lastRawPressed_) {
        lastRawPressed_ = rawPressed;
        lastRawChangeMs_ = nowMs;
    }

    if (rawPressed != debouncedPressed_ && (nowMs - lastRawChangeMs_) >= timings_.debounceMs) {
        debouncedPressed_ = rawPressed;
        if (debouncedPressed_) {
            // Transition: released -> pressed
            if (pendingSingleTap_ && (nowMs - lastReleaseMs_) < timings_.doubleTapWindowMs) {
                pendingSingleTap_ = false;
                ignoreUntilRelease_ = true;
                return ButtonGesture::DOUBLE_TAP;
            }
            pressStartMs_ = nowMs;
            longPressEmitted_ = false;
            ignoreUntilRelease_ = false;
        } else {
            // Transition: pressed -> released
            if (ignoreUntilRelease_) {
                ignoreUntilRelease_ = false;
            } else if (!longPressEmitted_) {
                const uint32_t heldMs = nowMs - pressStartMs_;
                if (heldMs < timings_.shortPressMaxMs) {
                    pendingSingleTap_ = true;
                    lastReleaseMs_ = nowMs;
                }
            }
            longPressEmitted_ = false;
        }
    }

    if (debouncedPressed_ && !ignoreUntilRelease_ && !longPressEmitted_) {
        if ((nowMs - pressStartMs_) > timings_.longPressMs) {
            longPressEmitted_ = true;
            pendingSingleTap_ = false;
            return ButtonGesture::LONG_PRESS;
        }
    }

    if (!debouncedPressed_ && pendingSingleTap_ && !rawPressed) {
        if ((nowMs - lastReleaseMs_) >= timings_.doubleTapWindowMs) {
            pendingSingleTap_ = false;
            return ButtonGesture::SHORT_PRESS;
        }
    }

    return ButtonGesture::NONE;
}

bool ButtonManager::applyGesture(ButtonGesture gesture, VehicleData& data, PowerManager& power) {
    switch (gesture) {
        case ButtonGesture::SHORT_PRESS:
            if (data.current_mode == OperatingMode::MODE_NORMAL) {
                data.normal_subview = (data.normal_subview == NormalSubView::VIEW_TRIP)
                                          ? NormalSubView::VIEW_DIAG
                                          : NormalSubView::VIEW_TRIP;
                return true;
            }
            return false;
        case ButtonGesture::DOUBLE_TAP:
            power.toggleBrightness();
            return false;
        case ButtonGesture::LONG_PRESS:
            data.current_mode = (data.current_mode == OperatingMode::MODE_NORMAL)
                                    ? OperatingMode::MODE_RACING
                                    : OperatingMode::MODE_NORMAL;
            return true;
        case ButtonGesture::NONE:
        default:
            return false;
    }
}

#ifdef ARDUINO
void ButtonManager::begin() {
    pinMode(Config::PIN_BTN, INPUT_PULLUP);
}

ButtonGesture ButtonManager::poll(uint32_t nowMs) {
    const bool rawPressed = (digitalRead(Config::PIN_BTN) == LOW);
    return engine_.update(rawPressed, nowMs);
}
#endif
