#pragma once

#include <cstdint>

#include "Config.h"

enum class BootPhase : uint8_t {
    SPLASH_REVEAL = 0,
    SPLASH_HOLD = 1,
    TRANSITION_WIPE = 2,
    GAUGE_SWEEP = 3,
    DONE = 4
};

struct BootFrame {
    BootPhase phase = BootPhase::SPLASH_REVEAL;
    float phaseProgress = 0.0f;  // Normalized [0.0, 1.0] within current phase
    float sweepFactor = 0.0f;    // Normalized [0.0, 1.0] (0 -> 1 -> 0 during GAUGE_SWEEP)
    uint16_t rpm = 0;
    char gear = 'N';
    int16_t coolantTempC = 0;
    float batteryV = 0.0f;
    uint16_t speedKmh = 0;
    float fuelKml = 0.0f;
};

/**
 * Pure C++ state machine driving the startup animation:
 *   1) SPLASH_REVEAL   ("FAIROX" fade-in + expanding cyan framing lines)
 *   2) SPLASH_HOLD     (3-zone green/yellow/red racing progress bar)
 *   3) TRANSITION_WIPE (cyan horizontal scanline wipe into Normal dashboard)
 *   4) GAUGE_SWEEP     (automotive instrument cluster needle sweep 0 -> MAX -> 0)
 *   5) DONE            (handoff to live telemetry)
 */
class BootAnimation {
public:
    BootAnimation() = default;

    void reset();
    void skip();
    bool isDone() const { return done_; }

    BootFrame update(uint32_t nowMs);

    static float easeOutCubic(float t);
    static float easeInOutCubic(float t);
    static uint16_t scaleRgb565(uint16_t color, float factor);
    static char sweepGearForFactor(float factor);

private:
    bool started_ = false;
    bool done_ = false;
    uint32_t startMs_ = 0;
};
