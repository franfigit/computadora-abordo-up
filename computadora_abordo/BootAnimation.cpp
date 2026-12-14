#include "BootAnimation.h"

#include <cmath>

namespace {

float clamp01(float t) {
    if (t <= 0.0f) {
        return 0.0f;
    }
    if (t >= 1.0f) {
        return 1.0f;
    }
    return t;
}

}  // namespace

void BootAnimation::reset() {
    started_ = false;
    done_ = false;
    startMs_ = 0;
}

void BootAnimation::skip() {
    started_ = true;
    done_ = true;
}

float BootAnimation::easeOutCubic(float t) {
    const float c = clamp01(t);
    const float inv = 1.0f - c;
    return 1.0f - (inv * inv * inv);
}

float BootAnimation::easeInOutCubic(float t) {
    const float c = clamp01(t);
    if (c < 0.5f) {
        return 4.0f * c * c * c;
    }
    const float f = (-2.0f * c) + 2.0f;
    return 1.0f - ((f * f * f) * 0.5f);
}

uint16_t BootAnimation::scaleRgb565(uint16_t color, float factor) {
    const float s = clamp01(factor);
    const uint16_t r = static_cast<uint16_t>(std::lround(((color >> 11) & 0x1FU) * s));
    const uint16_t g = static_cast<uint16_t>(std::lround(((color >> 5) & 0x3FU) * s));
    const uint16_t b = static_cast<uint16_t>(std::lround((color & 0x1FU) * s));
    return static_cast<uint16_t>(((r & 0x1FU) << 11) | ((g & 0x3FU) << 5) | (b & 0x1FU));
}

char BootAnimation::sweepGearForFactor(float factor) {
    const float c = clamp01(factor);
    if (c < 0.05f) {
        return 'N';
    }
    if (c < 0.24f) {
        return '1';
    }
    if (c < 0.44f) {
        return '2';
    }
    if (c < 0.64f) {
        return '3';
    }
    if (c < 0.84f) {
        return '4';
    }
    return '5';
}

BootFrame BootAnimation::update(uint32_t nowMs) {
    BootFrame frame;
    if (done_) {
        frame.phase = BootPhase::DONE;
        frame.phaseProgress = 1.0f;
        return frame;
    }

    if (!started_) {
        started_ = true;
        startMs_ = nowMs;
    }

    const uint32_t elapsed = nowMs - startMs_;
    constexpr uint32_t kHoldStart = Config::BOOT_SPLASH_REVEAL_MS;
    constexpr uint32_t kWipeStart = kHoldStart + Config::BOOT_SPLASH_HOLD_MS;
    constexpr uint32_t kSweepStart = kWipeStart + Config::BOOT_WIPE_MS;
    constexpr uint32_t kDoneStart = kSweepStart + Config::BOOT_SWEEP_TOTAL_MS;

    if (elapsed < kHoldStart) {
        frame.phase = BootPhase::SPLASH_REVEAL;
        frame.phaseProgress = static_cast<float>(elapsed) / static_cast<float>(Config::BOOT_SPLASH_REVEAL_MS);
        return frame;
    }

    if (elapsed < kWipeStart) {
        frame.phase = BootPhase::SPLASH_HOLD;
        frame.phaseProgress =
            static_cast<float>(elapsed - kHoldStart) / static_cast<float>(Config::BOOT_SPLASH_HOLD_MS);
        return frame;
    }

    if (elapsed < kSweepStart) {
        frame.phase = BootPhase::TRANSITION_WIPE;
        frame.phaseProgress =
            static_cast<float>(elapsed - kWipeStart) / static_cast<float>(Config::BOOT_WIPE_MS);
        return frame;
    }

    if (elapsed < kDoneStart) {
        frame.phase = BootPhase::GAUGE_SWEEP;
        const uint32_t sweepElapsed = elapsed - kSweepStart;
        frame.phaseProgress =
            static_cast<float>(sweepElapsed) / static_cast<float>(Config::BOOT_SWEEP_TOTAL_MS);

        float factor = 0.0f;
        if (sweepElapsed < Config::BOOT_SWEEP_UP_MS) {
            const float upT =
                static_cast<float>(sweepElapsed) / static_cast<float>(Config::BOOT_SWEEP_UP_MS);
            factor = easeInOutCubic(upT);
        } else if (sweepElapsed < (Config::BOOT_SWEEP_UP_MS + Config::BOOT_SWEEP_HOLD_MS)) {
            factor = 1.0f;
        } else {
            const uint32_t downElapsed =
                sweepElapsed - Config::BOOT_SWEEP_UP_MS - Config::BOOT_SWEEP_HOLD_MS;
            const float downT =
                static_cast<float>(downElapsed) / static_cast<float>(Config::BOOT_SWEEP_DOWN_MS);
            factor = 1.0f - easeInOutCubic(downT);
        }

        frame.sweepFactor = clamp01(factor);
        frame.rpm = static_cast<uint16_t>(
            std::lround(frame.sweepFactor * static_cast<float>(Config::BOOT_SWEEP_MAX_RPM)));
        frame.gear = sweepGearForFactor(frame.sweepFactor);
        frame.coolantTempC = static_cast<int16_t>(
            std::lround(frame.sweepFactor * static_cast<float>(Config::BOOT_SWEEP_MAX_COOLANT_C)));
        frame.batteryV = frame.sweepFactor * Config::BOOT_SWEEP_MAX_BATTERY_V;
        frame.speedKmh = static_cast<uint16_t>(
            std::lround(frame.sweepFactor * static_cast<float>(Config::BOOT_SWEEP_MAX_SPEED_KMH)));
        frame.fuelKml = frame.sweepFactor * Config::BOOT_SWEEP_MAX_FUEL_KML;
        return frame;
    }

    done_ = true;
    frame.phase = BootPhase::DONE;
    frame.phaseProgress = 1.0f;
    return frame;
}
