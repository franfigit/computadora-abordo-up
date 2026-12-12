#pragma once

#include <cstdint>

/**
 * Estimates the engaged gear on the VW MQ200 5-speed transmission from
 * RPM / speed_kmh with +-10% bands and a 250 ms out-of-band stability filter.
 */
class GearEstimator {
public:
    static constexpr uint16_t MIN_SPEED_KMH = 5;
    static constexpr uint16_t MIN_RPM = 600;
    static constexpr uint32_t OUT_OF_BAND_FILTER_MS = 250;

    static char rawGearFor(uint16_t rpm, uint16_t speed_kmh);
    static const char* gearLabel(char gear);

    char update(uint16_t rpm, uint16_t speed_kmh, uint32_t now_ms);
    char currentGear() const { return displayedGear_; }
    void reset();

private:
    char displayedGear_ = '-';
    bool outOfBandActive_ = false;
    uint32_t outOfBandSinceMs_ = 0;
};
