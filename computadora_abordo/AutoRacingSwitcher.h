#pragma once

#include <cstdint>

#include "Config.h"
#include "VehicleData.h"

/**
 * Optional RPM-based MODE_NORMAL <-> MODE_RACING switcher:
 * - Enters MODE_RACING when RPM > 4200
 * - Returns to MODE_NORMAL after 4000 ms continuously below 2500 RPM
 * - Respects manual long-press overrides
 */
class AutoRacingSwitcher {
public:
    explicit AutoRacingSwitcher(bool enabled = Config::AUTO_RACING_ENABLED,
                                uint16_t enterRpm = Config::AUTO_RACING_ENTER_RPM,
                                uint16_t exitRpm = Config::AUTO_RACING_EXIT_RPM,
                                uint32_t exitHoldMs = Config::AUTO_RACING_EXIT_HOLD_MS)
        : enabled_(enabled),
          enterRpm_(enterRpm),
          exitRpm_(exitRpm),
          exitHoldMs_(exitHoldMs) {}

    /**
     * Evaluates RPM and elapsed time, updating `mode` if an automatic switch occurs.
     * Returns true if `mode` changed.
     */
    bool update(uint16_t rpm, bool obdConnected, uint32_t nowMs, OperatingMode& mode);

    /**
     * Notifies the switcher of a manual long-press mode change so it does not
     * immediately fight the user's choice.
     */
    void notifyManualModeChange(OperatingMode newMode);

    void reset();

private:
    bool enabled_;
    uint16_t enterRpm_;
    uint16_t exitRpm_;
    uint32_t exitHoldMs_;
    bool autoActivated_ = false;
    bool suppressAutoEnter_ = false;
    bool belowExitRpm_ = false;
    uint32_t belowExitStartMs_ = 0;
};
