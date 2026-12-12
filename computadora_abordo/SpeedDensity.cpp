#include "SpeedDensity.h"

namespace SpeedDensity {

FuelResult compute(uint16_t rpm, uint16_t map_kpa, int16_t iat_c, uint16_t speed_kmh) {
    FuelResult res;
    const float temp_k = static_cast<float>(iat_c) + 273.15f;
    if (rpm == 0 || map_kpa == 0 || temp_k <= 0.0f) {
        return res;
    }

    const float cycles_per_sec = static_cast<float>(rpm) / 120.0f;
    const float air_density_g_l =
        (static_cast<float>(map_kpa) * AIR_MOLAR_MASS_G_MOL) /
        (GAS_CONSTANT_J_MOL_K * temp_k);

    res.air_mass_gs = cycles_per_sec * ENGINE_DISPLACEMENT_L * VOLUMETRIC_EFFICIENCY * air_density_g_l;
    res.fuel_lh = (res.air_mass_gs * 3600.0f) / (STOICHIOMETRIC_AFR * FUEL_DENSITY_G_PER_L);

    if (speed_kmh < STOPPED_SPEED_KMH || res.fuel_lh <= MIN_FUEL_LH_FOR_KML) {
        res.show_lh = true;
        res.fuel_kml = 0.0f;
    } else {
        res.show_lh = false;
        res.fuel_kml = static_cast<float>(speed_kmh) / res.fuel_lh;
    }

    return res;
}

}  // namespace SpeedDensity
