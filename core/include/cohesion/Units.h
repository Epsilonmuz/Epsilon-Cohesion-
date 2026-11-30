// Epsilon Cohesion — unit conventions.
//
// Every number shown to the user carries an explicit unit. These helpers are the
// single place where the conversions are defined, so that tests, UI and docs agree.
//
// Conventions (see docs/DECISIONS.md D-004 and D-005):
//   * dBFS RMS uses the PEAK-NORMALIZED convention: 20*log10(rms), where a
//     full-scale sine (peak 1.0) reads -3.01 dBFS RMS. This is NOT the AES17
//     "+3 dB" convention. Spec vector: -20 dBFS peak sine -> -23.01 dBFS RMS.
//   * Analog reference: -18 dBFS RMS == +4 dBu == 1.228 Vrms, V = 0.775 * 10^(dBu/20).
//     Used only by circuit models (M2+). Nothing in M1 reports volts.
#pragma once

#include <cmath>
#include <limits>

namespace cohesion::units
{
// Linear amplitude below which a level is reported as "-inf" rather than a number.
inline constexpr double kLevelFloorLinear = 1.0e-10; // -200 dB

inline double linearToDb (double linear) noexcept
{
    return linear > kLevelFloorLinear ? 20.0 * std::log10 (linear)
                                      : -std::numeric_limits<double>::infinity();
}

inline double powerToDb (double meanSquare) noexcept
{
    return meanSquare > kLevelFloorLinear * kLevelFloorLinear ? 10.0 * std::log10 (meanSquare)
                                                              : -std::numeric_limits<double>::infinity();
}

inline double dbToLinear (double db) noexcept { return std::pow (10.0, db / 20.0); }

// ---- Analog calibration (M2+, documented here so the constants have one home) ----
inline constexpr double kDbuReferenceVrms   = 0.7745966692414834; // sqrt(0.6) V: 0 dBu
inline constexpr double kCalibrationDbfsRms = -18.0;              // == +4 dBu
inline constexpr double kCalibrationDbu     = 4.0;

inline double dbuToVrms (double dBu) noexcept { return kDbuReferenceVrms * std::pow (10.0, dBu / 20.0); }

inline double dbfsRmsToDbu (double dbfsRms) noexcept
{
    return dbfsRms - kCalibrationDbfsRms + kCalibrationDbu;
}
} // namespace cohesion::units
