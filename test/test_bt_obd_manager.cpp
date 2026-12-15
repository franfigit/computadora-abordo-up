#include <cassert>
#include <iostream>

#include "BtObdManager.h"

namespace {

void test_transient_no_data_does_not_drop_rpm_to_zero() {
    VehicleDataStore store;
    BtObdManager mgr(store);
    const ScheduledQuery rpmQuery{ObdQueryKind::RPM, "010C1\r"};

    // 0x1AF8 = 6904 -> 1726 RPM
    mgr.applyTelemetryQuery(rpmQuery, "410C1AF8\r\n>", 100);
    assert(store.snapshot().rpm_raw == 1726);

    // 0x4650 = 18000 -> 4500 RPM (hard acceleration)
    mgr.applyTelemetryQuery(rpmQuery, "410C4650\r\n>", 200);
    assert(store.snapshot().rpm_raw == 4500);

    // Single transient NO DATA must hold last valid RPM instead of dropping to 0
    mgr.applyTelemetryQuery(rpmQuery, "NO DATA\r\n>", 300);
    assert(store.snapshot().rpm_raw == 4500);

    // Next valid frame resumes normally (0x4E20 = 20000 -> 5000 RPM)
    mgr.applyTelemetryQuery(rpmQuery, "410C4E20\r\n>", 400);
    assert(store.snapshot().rpm_raw == 5000);
}

void test_persistent_no_data_zeros_rpm_on_engine_off() {
    VehicleDataStore store;
    BtObdManager mgr(store);
    const ScheduledQuery rpmQuery{ObdQueryKind::RPM, "010C1\r"};

    // 0x0BB8 = 3000 -> 750 RPM
    mgr.applyTelemetryQuery(rpmQuery, "410C0BB8\r\n>", 100);
    assert(store.snapshot().rpm_raw == 750);

    // 1st and 2nd NO DATA: still holds 750 RPM
    mgr.applyTelemetryQuery(rpmQuery, "NO DATA\r\n>", 200);
    assert(store.snapshot().rpm_raw == 750);
    mgr.applyTelemetryQuery(rpmQuery, "NO DATA\r\n>", 300);
    assert(store.snapshot().rpm_raw == 750);

    // 3rd consecutive NO DATA: zeroes RPM (engine off)
    mgr.applyTelemetryQuery(rpmQuery, "NO DATA\r\n>", 400);
    assert(store.snapshot().rpm_raw == 0);

    // Recover and test UNABLE TO CONNECT x3
    mgr.applyTelemetryQuery(rpmQuery, "410C0BB8\r\n>", 500);
    assert(store.snapshot().rpm_raw == 750);
    mgr.applyTelemetryQuery(rpmQuery, "UNABLE TO CONNECT\r\n>", 600);
    assert(store.snapshot().rpm_raw == 750);
    mgr.applyTelemetryQuery(rpmQuery, "UNABLE TO CONNECT\r\n>", 700);
    assert(store.snapshot().rpm_raw == 750);
    mgr.applyTelemetryQuery(rpmQuery, "UNABLE TO CONNECT\r\n>", 800);
    assert(store.snapshot().rpm_raw == 0);
}

}  // namespace

int main() {
    test_transient_no_data_does_not_drop_rpm_to_zero();
    std::cout << "test_transient_no_data_does_not_drop_rpm_to_zero: PASS\n";
    test_persistent_no_data_zeros_rpm_on_engine_off();
    std::cout << "test_persistent_no_data_zeros_rpm_on_engine_off: PASS\n";
    return 0;
}
