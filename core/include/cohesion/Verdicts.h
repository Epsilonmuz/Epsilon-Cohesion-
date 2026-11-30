// Epsilon Cohesion — plain-language answers for the Answer Bar.
//
// Each answer is a pure function of measured readings. Only two answers carry a
// severity (clipping, mono). Punch and width are DESCRIPTIVE words with no
// good/bad judgement: there is no validated "correct" crest factor or width
// for music (handoff §04: avoid a universal score until validated).
// Thresholds are proposals for review (docs/DECISIONS.md D-017).
#pragma once

#include "Meters.h"

#include <cstdint>

namespace cohesion::verdict
{
enum class Level
{
    none,     // no signal / undefined
    info,     // descriptive, no judgement
    good,     // no issue detected
    notice,   // worth a listen
    risk,     // amber: likely issue, confirm by ear
    overload  // red: confirmed over 0 dBFS
};

struct Answer
{
    Level level = Level::none;
    const char* word = "--";
};

// Clipping: exact sample counts, no guessing.
inline Answer clipping (std::uint64_t overs, float maxHold) noexcept
{
    if (overs > 0) return { Level::overload, "Over 0 dBFS" };
    if (maxHold <= 0.0f) return { Level::none, "No signal" };
    if (maxHold >= 0.891251f) return { Level::notice, "Near 0 dBFS" }; // within 1 dB of full scale
    return { Level::good, "Clean" };
}

// Punch: crest factor (peak / RMS over the RMS window). Descriptive.
inline Answer punch (const RmsReading& r) noexcept
{
    if (! r.crestValid) return { Level::none, "Silence" };
    const double c = r.crestDb;
    if (c >= 14.0) return { Level::info, "Very dynamic" };
    if (c >= 10.0) return { Level::info, "Open" };
    if (c >= 7.0) return { Level::info, "Moderate" };
    if (c >= 4.0) return { Level::info, "Dense" };
    return { Level::info, "Very dense" };
}

// Mono compatibility: correlation and mono fold-down together.
inline Answer mono (const CorrelationReading& c) noexcept
{
    switch (c.status)
    {
        case CorrelationStatus::monoInput:        return { Level::good, "Mono source" };
        case CorrelationStatus::silent:           return { Level::none, "Silence" };
        case CorrelationStatus::noData:           return { Level::none, "No data" };
        case CorrelationStatus::oneChannelSilent: return { Level::notice, "One side only" };
        case CorrelationStatus::valid:            break;
    }
    if (c.correlation < 0.0) return { Level::risk, "Phase risk" };
    if (c.correlation < 0.3 || c.monoFoldDownDb < -3.0) return { Level::notice, "Check in mono" };
    return { Level::good, "Mono-safe" };
}

// Width: share of energy in the side signal. Descriptive.
inline Answer width (const CorrelationReading& c) noexcept
{
    if (c.status == CorrelationStatus::monoInput) return { Level::info, "Mono" };
    if (c.status != CorrelationStatus::valid && c.status != CorrelationStatus::oneChannelSilent) return { Level::none, "--" };
    const double s = c.sideToTotal;
    if (s < 0.05) return { Level::info, "Narrow" };
    if (s < 0.20) return { Level::info, "Focused" };
    if (s < 0.40) return { Level::info, "Wide" };
    return { Level::info, "Very wide" };
}
} // namespace cohesion::verdict
