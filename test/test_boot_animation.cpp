#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "BootAnimation.h"
#include "Config.h"

namespace {

void test_easing_and_color_scaling() {
    assert(std::fabs(BootAnimation::easeOutCubic(0.0f) - 0.0f) < 1e-5f);
    assert(std::fabs(BootAnimation::easeOutCubic(1.0f) - 1.0f) < 1e-5f);
    assert(BootAnimation::easeOutCubic(0.5f) > 0.5f);  // Fast start, slow finish
    assert(std::fabs(BootAnimation::easeOutCubic(-1.0f) - 0.0f) < 1e-5f);
    assert(std::fabs(BootAnimation::easeOutCubic(2.0f) - 1.0f) < 1e-5f);

    assert(std::fabs(BootAnimation::easeInOutCubic(0.0f) - 0.0f) < 1e-5f);
    assert(std::fabs(BootAnimation::easeInOutCubic(0.5f) - 0.5f) < 1e-5f);
    assert(std::fabs(BootAnimation::easeInOutCubic(1.0f) - 1.0f) < 1e-5f);
    assert(BootAnimation::easeInOutCubic(0.25f) < 0.25f);
    assert(BootAnimation::easeInOutCubic(0.75f) > 0.75f);

    // RGB565 scaling preserves black & full brightness and dims proportionally
    assert(BootAnimation::scaleRgb565(0xFFFF, 0.0f) == 0x0000);
    assert(BootAnimation::scaleRgb565(0xFFFF, 1.0f) == 0xFFFF);
    assert(BootAnimation::scaleRgb565(0x07FF, 0.0f) == 0x0000);  // Cyan -> black
    assert(BootAnimation::scaleRgb565(0x07FF, 1.0f) == 0x07FF);  // Cyan -> full cyan
    const uint16_t halfWhite = BootAnimation::scaleRgb565(0xFFFF, 0.5f);
    assert(halfWhite > 0x0000 && halfWhite < 0xFFFF);

    // Gear progression across sweep
    assert(BootAnimation::sweepGearForFactor(0.0f) == 'N');
    assert(BootAnimation::sweepGearForFactor(0.10f) == '1');
    assert(BootAnimation::sweepGearForFactor(0.30f) == '2');
    assert(BootAnimation::sweepGearForFactor(0.50f) == '3');
    assert(BootAnimation::sweepGearForFactor(0.70f) == '4');
    assert(BootAnimation::sweepGearForFactor(1.0f) == '5');

    std::printf("test_easing_and_color_scaling: PASS\n");
}

void test_boot_animation_phases_and_gauge_sweep_curve() {
    BootAnimation anim;
    assert(!anim.isDone());
    assert(std::strcmp(Config::BOOT_BRAND_TEXT, "FAIROX") == 0);
    assert(std::strcmp(Config::BOOT_BRAND_TAGLINE, "TECHNOLOGIES") == 0);

    const uint32_t t0 = 1000;  // Non-zero start time verifies relative elapsed math
    const uint32_t holdStart = t0 + Config::BOOT_SPLASH_REVEAL_MS;
    const uint32_t wipeStart = holdStart + Config::BOOT_SPLASH_HOLD_MS;
    const uint32_t sweepStart = wipeStart + Config::BOOT_WIPE_MS;
    const uint32_t peakStart = sweepStart + Config::BOOT_SWEEP_UP_MS;
    const uint32_t downStart = peakStart + Config::BOOT_SWEEP_HOLD_MS;
    const uint32_t doneStart = t0 + Config::BOOT_TOTAL_DURATION_MS;

    // 1. SPLASH_REVEAL
    const BootFrame f0 = anim.update(t0);
    assert(f0.phase == BootPhase::SPLASH_REVEAL);
    assert(std::fabs(f0.phaseProgress - 0.0f) < 1e-4f);

    const BootFrame fRevealMid = anim.update(t0 + Config::BOOT_SPLASH_REVEAL_MS / 2);
    assert(fRevealMid.phase == BootPhase::SPLASH_REVEAL);
    assert(fRevealMid.phaseProgress > 0.4f && fRevealMid.phaseProgress < 0.6f);

    // 2. SPLASH_HOLD
    const BootFrame fHold = anim.update(holdStart);
    assert(fHold.phase == BootPhase::SPLASH_HOLD);
    assert(std::fabs(fHold.phaseProgress - 0.0f) < 1e-4f);

    // 3. TRANSITION_WIPE
    const BootFrame fWipe = anim.update(wipeStart + Config::BOOT_WIPE_MS / 2);
    assert(fWipe.phase == BootPhase::TRANSITION_WIPE);
    assert(fWipe.phaseProgress > 0.4f && fWipe.phaseProgress < 0.6f);

    // 4. GAUGE_SWEEP: starts at 0, climbs to peak MAX, holds peak, returns to 0
    const BootFrame fSweep0 = anim.update(sweepStart);
    assert(fSweep0.phase == BootPhase::GAUGE_SWEEP);
    assert(fSweep0.rpm == 0);
    assert(fSweep0.gear == 'N');
    assert(fSweep0.coolantTempC == 0);
    assert(std::fabs(fSweep0.batteryV - 0.0f) < 1e-4f);
    assert(fSweep0.speedKmh == 0);
    assert(std::fabs(fSweep0.fuelKml - 0.0f) < 1e-4f);

    const BootFrame fSweepMidUp = anim.update(sweepStart + Config::BOOT_SWEEP_UP_MS / 2);
    assert(fSweepMidUp.phase == BootPhase::GAUGE_SWEEP);
    assert(fSweepMidUp.rpm > 2500 && fSweepMidUp.rpm < 4000);

    const BootFrame fSweepPeak = anim.update(peakStart + Config::BOOT_SWEEP_HOLD_MS / 2);
    assert(fSweepPeak.phase == BootPhase::GAUGE_SWEEP);
    assert(std::fabs(fSweepPeak.sweepFactor - 1.0f) < 1e-4f);
    assert(fSweepPeak.rpm == Config::BOOT_SWEEP_MAX_RPM);
    assert(fSweepPeak.gear == '5');
    assert(fSweepPeak.coolantTempC == Config::BOOT_SWEEP_MAX_COOLANT_C);
    assert(std::fabs(fSweepPeak.batteryV - Config::BOOT_SWEEP_MAX_BATTERY_V) < 1e-4f);
    assert(fSweepPeak.speedKmh == Config::BOOT_SWEEP_MAX_SPEED_KMH);
    assert(std::fabs(fSweepPeak.fuelKml - Config::BOOT_SWEEP_MAX_FUEL_KML) < 1e-4f);

    const BootFrame fSweepEnd = anim.update(downStart + Config::BOOT_SWEEP_DOWN_MS - 1);
    assert(fSweepEnd.phase == BootPhase::GAUGE_SWEEP);
    assert(fSweepEnd.sweepFactor < 0.05f);
    assert(fSweepEnd.rpm < 100);
    assert(fSweepEnd.gear == 'N');

    // 5. DONE
    assert(!anim.isDone());
    const BootFrame fDone = anim.update(doneStart);
    assert(fDone.phase == BootPhase::DONE);
    assert(anim.isDone());

    // Subsequent calls remain DONE
    const BootFrame fAfter = anim.update(doneStart + 5000);
    assert(fAfter.phase == BootPhase::DONE);

    std::printf("test_boot_animation_phases_and_gauge_sweep_curve: PASS\n");
}

void test_skip_and_reset() {
    BootAnimation anim;
    assert(anim.update(500).phase == BootPhase::SPLASH_REVEAL);
    anim.skip();
    assert(anim.isDone());
    assert(anim.update(510).phase == BootPhase::DONE);

    anim.reset();
    assert(!anim.isDone());
    const BootFrame fRestart = anim.update(2000);
    assert(fRestart.phase == BootPhase::SPLASH_REVEAL);
    assert(std::fabs(fRestart.phaseProgress - 0.0f) < 1e-4f);

    std::printf("test_skip_and_reset: PASS\n");
}

}  // namespace

int main() {
    test_easing_and_color_scaling();
    test_boot_animation_phases_and_gauge_sweep_curve();
    test_skip_and_reset();
    return 0;
}
