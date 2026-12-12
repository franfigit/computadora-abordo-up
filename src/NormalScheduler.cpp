#include "NormalScheduler.h"

void NormalScheduler::reset() {
    expectRpm_ = true;
    secondaryIdx_ = 0;
    pendingIat_ = false;
}

ScheduledQuery NormalScheduler::nextQuery() {
    if (pendingIat_) {
        pendingIat_ = false;
        expectRpm_ = true;
        secondaryIdx_ = 0;
        return ScheduledQuery{ObdQueryKind::IAT, "010F1\r"};
    }

    if (expectRpm_) {
        expectRpm_ = false;
        return ScheduledQuery{ObdQueryKind::RPM, "010C1\r"};
    }

    expectRpm_ = true;
    switch (secondaryIdx_) {
        case 0:
            secondaryIdx_ = 1;
            return ScheduledQuery{ObdQueryKind::COOLANT, "01051\r"};
        case 1:
            secondaryIdx_ = 2;
            return ScheduledQuery{ObdQueryKind::SPEED, "010D1\r"};
        case 2:
            secondaryIdx_ = 3;
            return ScheduledQuery{ObdQueryKind::BATTERY, "ATRV\r"};
        default:
            pendingIat_ = true;
            expectRpm_ = false;
            return ScheduledQuery{ObdQueryKind::MAP, "010B1\r"};
    }
}
