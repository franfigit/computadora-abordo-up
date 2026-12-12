#pragma once

#include <cstdint>

#include "Config.h"
#include "NormalScheduler.h"
#include "VehicleData.h"

/**
 * Low-latency scheduler for MODE_RACING:
 * Polls 010C1 (RPM) continuously and injects 01051 (coolant) every 5000 ms
 * for the thermal watchdog.
 */
class RacingScheduler {
public:
    explicit RacingScheduler(uint32_t coolantIntervalMs = Config::RACING_COOLANT_INTERVAL_MS)
        : coolantIntervalMs_(coolantIntervalMs) {}

    ScheduledQuery nextQuery(uint32_t nowMs);
    void reset(uint32_t nowMs = 0);

    static uint8_t evaluateOverheat(int16_t coolantTempC, uint8_t currentFlags);

private:
    uint32_t coolantIntervalMs_;
    uint32_t lastCoolantMs_ = 0;
};
