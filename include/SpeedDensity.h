#pragma once

#include <cstdint>

namespace SpeedDensity {

constexpr float ENGINE_DISPLACEMENT_L = 0.999f;
constexpr float VOLUMETRIC_EFFICIENCY = 0.85f;
constexpr float STOICHIOMETRIC_AFR    = 14.7f;
constexpr float FUEL_DENSITY_G_PER_L  = 745.0f;
constexpr float AIR_MOLAR_MASS_G_MOL  = 28.97f;
constexpr float GAS_CONSTANT_J_MOL_K  = 8.314f;
constexpr uint16_t STOPPED_SPEED_KMH  = 5;
constexpr float MIN_FUEL_LH_FOR_KML   = 0.05f;

struct FuelResult {
    float air_mass_gs = 0.0f;
    float fuel_lh = 0.0f;
    float fuel_kml = 0.0f;
    bool show_lh = true;
};

/**
 * Computes Speed-Density air mass flow (g/s), hourly fuel consumption (L/h),
 * and instantaneous economy (km/L) for the VW 1.0 MPI EA211 (no MAF).
 * Sets show_lh = true and fuel_kml = 0.0f when speed < 5 km/h or L/h <= 0.05.
 */
FuelResult compute(uint16_t rpm, uint16_t map_kpa, int16_t iat_c, uint16_t speed_kmh);

}  // namespace SpeedDensity
