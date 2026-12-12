#include "RacingScheduler.h"

ScheduledQuery RacingScheduler::nextQuery(uint32_t nowMs) {
    if ((nowMs - lastCoolantMs_) >= coolantIntervalMs_) {
        lastCoolantMs_ = nowMs;
        return ScheduledQuery{NormalQueryKind::COOLANT, "01051\r"};
    }
    return ScheduledQuery{NormalQueryKind::RPM, "010C1\r"};
}

void RacingScheduler::reset(uint32_t nowMs) {
    lastCoolantMs_ = nowMs;
}

uint8_t RacingScheduler::evaluateOverheat(int16_t coolantTempC, uint8_t currentFlags) {
    if (coolantTempC >= Config::COOLANT_OVERHEAT_C) {
        return static_cast<uint8_t>(currentFlags | ALERT_OVERHEAT);
    }
    return static_cast<uint8_t>(currentFlags & static_cast<uint8_t>(~ALERT_OVERHEAT));
}
