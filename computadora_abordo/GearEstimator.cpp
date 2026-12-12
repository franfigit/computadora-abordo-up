#include "GearEstimator.h"

namespace {

struct GearBand {
    char gear;
    float min_ratio;
    float max_ratio;
};

constexpr GearBand kMq200Bands[] = {
    {'1', 124.0f, 152.0f},
    {'2', 67.0f, 83.0f},
    {'3', 46.0f, 56.0f},
    {'4', 34.0f, 42.0f},
    {'5', 28.0f, 34.0f},
};

}  // namespace

char GearEstimator::rawGearFor(uint16_t rpm, uint16_t speed_kmh) {
    if (speed_kmh < MIN_SPEED_KMH || rpm < MIN_RPM) {
        return '-';
    }

    const float ratio = static_cast<float>(rpm) / static_cast<float>(speed_kmh);
    for (const GearBand& band : kMq200Bands) {
        if (ratio >= band.min_ratio && ratio <= band.max_ratio) {
            return band.gear;
        }
    }
    return '-';
}

const char* GearEstimator::gearLabel(char gear) {
    switch (gear) {
        case '1': return "1ra";
        case '2': return "2da";
        case '3': return "3ra";
        case '4': return "4ta";
        case '5': return "5ta";
        default:  return "-";
    }
}

void GearEstimator::reset() {
    displayedGear_ = '-';
    outOfBandActive_ = false;
    outOfBandSinceMs_ = 0;
}

char GearEstimator::update(uint16_t rpm, uint16_t speed_kmh, uint32_t now_ms) {
    if (speed_kmh < MIN_SPEED_KMH || rpm < MIN_RPM) {
        reset();
        return displayedGear_;
    }

    const char raw = rawGearFor(rpm, speed_kmh);
    if (raw != '-') {
        displayedGear_ = raw;
        outOfBandActive_ = false;
        return displayedGear_;
    }

    if (displayedGear_ == '-') {
        outOfBandActive_ = false;
        return displayedGear_;
    }

    if (!outOfBandActive_) {
        outOfBandActive_ = true;
        outOfBandSinceMs_ = now_ms;
    } else if ((now_ms - outOfBandSinceMs_) >= OUT_OF_BAND_FILTER_MS) {
        displayedGear_ = '-';
        outOfBandActive_ = false;
    }

    return displayedGear_;
}
