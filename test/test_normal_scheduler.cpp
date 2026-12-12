#include <cassert>
#include <iostream>
#include <string_view>

#include "NormalScheduler.h"

namespace {

void test_normal_scheduler_weighted_round_robin() {
    NormalScheduler sched;

    // Cycle 0: RPM -> COOLANT
    auto q0 = sched.nextQuery();
    assert(q0.kind == ObdQueryKind::RPM);
    assert(std::string_view(q0.command) == "010C1\r");

    auto q1 = sched.nextQuery();
    assert(q1.kind == ObdQueryKind::COOLANT);
    assert(std::string_view(q1.command) == "01051\r");

    // Cycle 1: RPM -> SPEED
    auto q2 = sched.nextQuery();
    assert(q2.kind == ObdQueryKind::RPM);
    assert(std::string_view(q2.command) == "010C1\r");

    auto q3 = sched.nextQuery();
    assert(q3.kind == ObdQueryKind::SPEED);
    assert(std::string_view(q3.command) == "010D1\r");

    // Cycle 2: RPM -> BATTERY (ATRV)
    auto q4 = sched.nextQuery();
    assert(q4.kind == ObdQueryKind::RPM);
    assert(std::string_view(q4.command) == "010C1\r");

    auto q5 = sched.nextQuery();
    assert(q5.kind == ObdQueryKind::BATTERY);
    assert(std::string_view(q5.command) == "ATRV\r");

    // Cycle 3: RPM -> MAP + IAT block
    auto q6 = sched.nextQuery();
    assert(q6.kind == ObdQueryKind::RPM);
    assert(std::string_view(q6.command) == "010C1\r");

    auto q7 = sched.nextQuery();
    assert(q7.kind == ObdQueryKind::MAP);
    assert(std::string_view(q7.command) == "010B1\r");

    auto q8 = sched.nextQuery();
    assert(q8.kind == ObdQueryKind::IAT);
    assert(std::string_view(q8.command) == "010F1\r");

    // Wraps back to RPM -> COOLANT
    auto q9 = sched.nextQuery();
    assert(q9.kind == ObdQueryKind::RPM);
    auto q10 = sched.nextQuery();
    assert(q10.kind == ObdQueryKind::COOLANT);

    // Reset restarts from RPM -> COOLANT
    sched.reset();
    assert(sched.nextQuery().kind == ObdQueryKind::RPM);
    assert(sched.nextQuery().kind == ObdQueryKind::COOLANT);
}

}  // namespace

int main() {
    test_normal_scheduler_weighted_round_robin();
    std::cout << "test_normal_scheduler_weighted_round_robin: PASS\n";
    return 0;
}
