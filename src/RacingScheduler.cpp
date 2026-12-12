#include "RacingScheduler.h"

ScheduledQuery RacingScheduler::nextQuery(uint32_t nowMs) {
    if ((nowMs - lastCoolantMs_) >= coolantIntervalMs_) {
        lastCoolantMs_ = nowMs;
        return ScheduledQuery{NormalQueryKind::COOLANT, "01051\r"};
    }
    if (idleActive_ &&
        (nowMs - idleSinceMs_) > idleAtrvTriggerMs_ &&
        (nowMs - lastAtrvMs_) >= idleAtrvIntervalMs_) {
        lastAtrvMs_ = nowMs;
        return ScheduledQuery{NormalQueryKind::BATTERY, "ATRV\r"};
    }
    return ScheduledQuery{NormalQueryKind::RPM, "010C1\r"};
}

void RacingScheduler::recordRpmSample(uint16_t rpm, bool valid, uint32_t nowMs) {
    if (valid && rpm > 0) {
        idleActive_ = false;
        idleSinceMs_ = 0;
        lastAtrvMs_ = 0;
        return;
    }
    if (!idleActive_) {
        idleActive_ = true;
        idleSinceMs_ = nowMs;
        lastAtrvMs_ = nowMs;
    }
}

void RacingScheduler::reset(uint32_t nowMs) {
    lastCoolantMs_ = nowMs;
    idleActive_ = false;
    idleSinceMs_ = nowMs;
    lastAtrvMs_ = nowMs;
}

uint8_t RacingScheduler::evaluateOverheat(int16_t coolantTempC, uint8_t currentFlags) {
    if (coolantTempC >= Config::COOLANT_OVERHEAT_C) {
        return static_cast<uint8_t>(currentFlags | ALERT_OVERHEAT);
    }
    return static_cast<uint8_t>(currentFlags & static_cast<uint8_t>(~ALERT_OVERHEAT));
}
