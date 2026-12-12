#include "AutoRacingSwitcher.h"

void AutoRacingSwitcher::reset() {
    autoActivated_ = false;
    suppressAutoEnter_ = false;
    belowExitRpm_ = false;
    belowExitStartMs_ = 0;
}

void AutoRacingSwitcher::notifyManualModeChange(OperatingMode newMode) {
    autoActivated_ = false;
    belowExitRpm_ = false;
    belowExitStartMs_ = 0;
    suppressAutoEnter_ = (newMode == OperatingMode::MODE_NORMAL);
}

bool AutoRacingSwitcher::update(uint16_t rpm, bool obdConnected, uint32_t nowMs, OperatingMode& mode) {
    if (!enabled_ || !obdConnected) {
        belowExitRpm_ = false;
        return false;
    }

    if (mode == OperatingMode::MODE_NORMAL) {
        if (rpm <= enterRpm_) {
            suppressAutoEnter_ = false;
        }
        if (!suppressAutoEnter_ && rpm > enterRpm_) {
            mode = OperatingMode::MODE_RACING;
            autoActivated_ = true;
            belowExitRpm_ = false;
            return true;
        }
        return false;
    }

    // MODE_RACING: only auto-exit if we auto-entered
    if (!autoActivated_) {
        belowExitRpm_ = false;
        return false;
    }

    if (rpm < exitRpm_) {
        if (!belowExitRpm_) {
            belowExitRpm_ = true;
            belowExitStartMs_ = nowMs;
            return false;
        }
        if ((nowMs - belowExitStartMs_) >= exitHoldMs_) {
            mode = OperatingMode::MODE_NORMAL;
            autoActivated_ = false;
            belowExitRpm_ = false;
            return true;
        }
    } else {
        belowExitRpm_ = false;
    }

    return false;
}
