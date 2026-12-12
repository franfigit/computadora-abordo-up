#include <cassert>
#include <cmath>
#include <iostream>

#include "SpeedDensity.h"

namespace {

void test_speed_density_cruising_calculation() {
    // 2500 RPM, 55 kPa MAP, 25 C IAT (298.15 K), 80 km/h
    // m_air = (2500/120)*0.999*0.85 * (55*28.97)/(8.314*298.15) ~= 11.3713 g/s
    // fuel_lh = (11.3713 * 3600) / (14.7 * 745) ~= 3.7380 L/h
    // fuel_kml = 80 / 3.7380 ~= 21.402 km/L
    const SpeedDensity::FuelResult res = SpeedDensity::compute(2500, 55, 25, 80);
    assert(!res.show_lh);
    assert(std::fabs(res.air_mass_gs - 11.3713f) < 0.02f);
    assert(std::fabs(res.fuel_lh - 3.7380f) < 0.02f);
    assert(std::fabs(res.fuel_kml - 21.402f) < 0.05f);
}

void test_speed_density_stopped_and_low_flow_guards() {
    // Stopped (speed < 5 km/h): switches to L/h and clears km/L
    const SpeedDensity::FuelResult idle = SpeedDensity::compute(800, 32, 30, 3);
    assert(idle.show_lh);
    assert(idle.fuel_lh > 0.5f && idle.fuel_lh < 1.0f);
    assert(idle.fuel_kml == 0.0f);

    // Very low flow (L/h <= 0.05) even when moving: switches to L/h guard
    const SpeedDensity::FuelResult coasting = SpeedDensity::compute(100, 5, 40, 20);
    assert(coasting.fuel_lh <= 0.05f);
    assert(coasting.show_lh);
    assert(coasting.fuel_kml == 0.0f);

    // Zero RPM or zero MAP: zero consumption, show_lh = true
    const SpeedDensity::FuelResult engine_off = SpeedDensity::compute(0, 100, 25, 0);
    assert(engine_off.show_lh);
    assert(engine_off.fuel_lh == 0.0f);
    assert(engine_off.fuel_kml == 0.0f);
}

}  // namespace

int main() {
    test_speed_density_cruising_calculation();
    std::cout << "test_speed_density_cruising_calculation: PASS\n";
    test_speed_density_stopped_and_low_flow_guards();
    std::cout << "test_speed_density_stopped_and_low_flow_guards: PASS\n";
    return 0;
}
