#include <cassert>
#include <cstring>
#include <iostream>

#include "GearEstimator.h"

namespace {

void test_mq200_gear_bands_and_guards() {
    // Stopped / low RPM guards -> '-'
    assert(GearEstimator::rawGearFor(800, 0) == '-');
    assert(GearEstimator::rawGearFor(800, 4) == '-');
    assert(GearEstimator::rawGearFor(599, 20) == '-');

    // 1ra: 124 - 152 (e.g. 2760 RPM / 20 km/h = 138)
    assert(GearEstimator::rawGearFor(2760, 20) == '1');
    assert(std::strcmp(GearEstimator::gearLabel('1'), "1ra") == 0);

    // 2da: 67 - 83 (e.g. 3000 RPM / 40 km/h = 75)
    assert(GearEstimator::rawGearFor(3000, 40) == '2');
    assert(std::strcmp(GearEstimator::gearLabel('2'), "2da") == 0);

    // 3ra: 46 - 56 (e.g. 3060 RPM / 60 km/h = 51)
    assert(GearEstimator::rawGearFor(3060, 60) == '3');
    assert(std::strcmp(GearEstimator::gearLabel('3'), "3ra") == 0);

    // 4ta: 34 - 42 (e.g. 3040 RPM / 80 km/h = 38)
    assert(GearEstimator::rawGearFor(3040, 80) == '4');
    assert(std::strcmp(GearEstimator::gearLabel('4'), "4ta") == 0);

    // 5ta: 28 - 34 (e.g. 3100 RPM / 100 km/h = 31)
    assert(GearEstimator::rawGearFor(3100, 100) == '5');
    assert(std::strcmp(GearEstimator::gearLabel('5'), "5ta") == 0);

    // Out-of-band (clutch pressed: 900 RPM at 60 km/h -> R = 15)
    assert(GearEstimator::rawGearFor(900, 60) == '-');
    assert(std::strcmp(GearEstimator::gearLabel('-'), "-") == 0);
}

void test_gear_stability_filter_250ms() {
    GearEstimator estimator;

    // Establish 3ra (3060 RPM @ 60 km/h -> R = 51)
    assert(estimator.update(3060, 60, 1000) == '3');

    // Clutch pressed while moving (900 RPM @ 60 km/h -> R = 15, out of band)
    // Must hold '3' for < 250 ms
    assert(estimator.update(900, 60, 1100) == '3');
    assert(estimator.update(900, 60, 1349) == '3');

    // At >= 250 ms out-of-band, transitions to '-'
    assert(estimator.update(900, 60, 1350) == '-');

    // Re-engaging 4ta (3040 RPM @ 80 km/h -> R = 38) updates immediately
    assert(estimator.update(3040, 80, 1400) == '4');

    // Brief out-of-band glitch (100 ms) followed by valid gear resets the 250 ms timer
    assert(estimator.update(900, 60, 1500) == '4');
    assert(estimator.update(3040, 80, 1600) == '4');
    assert(estimator.update(900, 60, 1700) == '4');
    assert(estimator.update(900, 60, 1949) == '4');
    assert(estimator.update(900, 60, 1950) == '-');

    // Low speed / low RPM guard transitions immediately to '-'
    assert(estimator.update(2760, 20, 2000) == '1');
    assert(estimator.update(800, 3, 2010) == '-');
}

}  // namespace

int main() {
    test_mq200_gear_bands_and_guards();
    std::cout << "test_mq200_gear_bands_and_guards: PASS\n";
    test_gear_stability_filter_250ms();
    std::cout << "test_gear_stability_filter_250ms: PASS\n";
    return 0;
}
