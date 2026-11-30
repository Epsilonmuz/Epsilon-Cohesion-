// Epsilon Cohesion — ideal inverting summing amplifier (REFERENCE ONLY).
//
// Status: EXPERIMENTAL / reference model. Not connected to the audio path.
// Purpose: the mathematically ideal baseline that later finite-gain, bandwidth,
// slew and rail-limited models (M2) are measured against. It is a generic
// topology, not a model of any commercial summing product.
//
//   Vout = -Rf * sum_i ( Vi / Ri )                (ideal op-amp, virtual ground)
//   With restorePolarity, the result is negated again (a unity inverting stage).
//
// Accumulation is double precision with Neumaier compensated summation, which
// keeps results permutation-invariant to within a few ulps (tested).
#pragma once

#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <vector>

namespace cohesion::circuit
{
class IdealInvertingSummer
{
public:
    // inputResistances in ohms (each > 0), feedbackResistance in ohms (> 0).
    IdealInvertingSummer (std::vector<double> inputResistances, double feedbackResistance, bool restorePolarity)
        : conductances (inputResistances.size()), rf (feedbackResistance), restore (restorePolarity)
    {
        if (! (rf > 0.0) || ! std::isfinite (rf))
            throw std::invalid_argument ("feedback resistance must be finite and > 0");
        for (std::size_t i = 0; i < inputResistances.size(); ++i)
        {
            const double r = inputResistances[i];
            if (! (r > 0.0) || ! std::isfinite (r))
                throw std::invalid_argument ("input resistances must be finite and > 0");
            conductances[i] = 1.0 / r;
        }
    }

    std::size_t numInputs() const noexcept { return conductances.size(); }

    // Voltage gain from input i to the output (including polarity).
    double gainOf (std::size_t i) const noexcept { return sign() * rf * conductances[i]; }

    // volts.size() must equal numInputs(). Pure function; no state.
    double process (const double* volts) const noexcept
    {
        double sum = 0.0, compensation = 0.0;
        for (std::size_t i = 0; i < conductances.size(); ++i)
        {
            const double term = volts[i] * conductances[i];
            const double t = sum + term;
            compensation += std::abs (sum) >= std::abs (term) ? (sum - t) + term : (term - t) + sum;
            sum = t;
        }
        return sign() * rf * (sum + compensation);
    }

private:
    double sign() const noexcept { return restore ? 1.0 : -1.0; }

    std::vector<double> conductances;
    double rf;
    bool restore;
};

// Calibration helpers for test signals (Issue #1): -18 dBFS RMS == +4 dBu.
// A sine's peak voltage is its RMS voltage times sqrt(2).
namespace calibration
{
    inline double sineRmsVolts (double dbfsRms)
    {
        return 0.7745966692414834 * std::pow (10.0, (dbfsRms + 18.0 + 4.0) / 20.0);
    }
    inline double sinePeakVolts (double dbfsRms) { return std::sqrt (2.0) * sineRmsVolts (dbfsRms); }
} // namespace calibration
} // namespace cohesion::circuit
