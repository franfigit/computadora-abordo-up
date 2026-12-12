#pragma once

#include <cstdint>

enum class NormalQueryKind : uint8_t {
    RPM = 0,
    COOLANT,
    SPEED,
    BATTERY,
    MAP,
    IAT
};

struct ScheduledQuery {
    NormalQueryKind kind;
    const char* command;
};

/**
 * Weighted round-robin scheduler for MODE_NORMAL:
 * Alternates 010C1 (RPM) every iteration with one secondary query rotating
 * across 01051 (coolant), 010D1 (speed), ATRV (battery), and 010B1+010F1 (MAP+IAT).
 */
class NormalScheduler {
public:
    ScheduledQuery nextQuery();
    void reset();

private:
    bool expectRpm_ = true;
    uint8_t secondaryIdx_ = 0;
    bool pendingIat_ = false;
};
