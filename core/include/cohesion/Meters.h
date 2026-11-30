// Epsilon Cohesion — M1 transparent meters (consumer side).
//
// All meters are pure functions of the Frame stream produced by AnalysisTap.
// Time is derived from sample counts and the sample rate, never from wall-clock
// time, so the same audio always produces the same readings (deterministic tests,
// offline renders, and UI frame-rate independence).
//
// Memory is allocated in prepare(); update paths do not allocate.
#pragma once

#include "AnalysisTap.h"
#include "Units.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

namespace cohesion
{
inline constexpr double kSilenceFloorDbfs = -90.0; // mean power floor (DECISIONS D-006; review requested)
// ---------------------------------------------------------------------------
// Sliding window of frame statistics (shared by RMS and correlation).
// Window length is quantized to whole frames; effectiveSeconds() reports the
// actual integration time so the UI never shows a rounded-off claim.
// ---------------------------------------------------------------------------
class FrameWindow
{
public:
    void prepare (double newSampleRate, double maxWindowSeconds)
    {
        sampleRate = newSampleRate;
        const auto maxFrames = static_cast<std::size_t> (std::ceil (maxWindowSeconds * sampleRate / kFrameLength)) + 1;
        ring.assign (maxFrames, Entry {});
        setWindowSeconds (std::min (0.3, maxWindowSeconds));
    }

    void setWindowSeconds (double seconds) noexcept
    {
        const auto frames = static_cast<std::size_t> (std::lround (seconds * sampleRate / kFrameLength));
        windowFrames = std::clamp<std::size_t> (frames, 1, ring.size());
        reset();
    }

    double effectiveSeconds() const noexcept { return static_cast<double> (windowFrames) * kFrameLength / sampleRate; }

    void reset() noexcept
    {
        std::fill (ring.begin(), ring.end(), Entry {});
        head = filled = 0;
        sum = Entry {};
        dirty = true;
    }

    void push (const Frame& f) noexcept
    {
        Entry e;
        for (int c = 0; c < kMaxChannels; ++c)
        {
            e.sumSq[c] = f.ch[c].sumSquares;
            e.count[c] = static_cast<double> (f.numSamples - static_cast<std::int32_t> (f.ch[c].nonFinite));
        }
        e.cross = f.sumCross;
        e.paired = static_cast<double> (f.pairedSamples);
        for (int c = 0; c < kMaxChannels; ++c) e.peak[c] = f.ch[c].peak;

        ring[head] = e;
        head = (head + 1) % ring.size();
        if (filled < windowFrames) ++filled;
        dirty = true;
    }

    bool full() const noexcept { return filled == windowFrames; }
    double fillRatio() const noexcept { return static_cast<double> (filled) / static_cast<double> (windowFrames); }

    struct Entry
    {
        double sumSq[kMaxChannels] {};
        double count[kMaxChannels] {};
        double cross = 0.0;
        double paired = 0.0;
        float peak[kMaxChannels] {};   // max |x| (window total = max over entries)

        void add (const Entry& o) noexcept
        {
            for (int c = 0; c < kMaxChannels; ++c) { sumSq[c] += o.sumSq[c]; count[c] += o.count[c]; peak[c] = std::max (peak[c], o.peak[c]); }
            cross += o.cross; paired += o.paired;
        }
    };

    // Window totals, summed directly over the window's entries (no running
    // subtraction: a single huge value, e.g. 1e30 from a broken upstream plugin,
    // cannot leave a cancellation residue behind once it exits the window).
    // O(window) per call; called once per UI frame (<= 9000 entries at 192 kHz / 3 s).
    const Entry& totals() const noexcept
    {
        if (dirty)
        {
            sum = Entry {};
            for (std::size_t k = 0; k < filled; ++k)
                sum.add (ring[(head + ring.size() - 1 - k) % ring.size()]);
            dirty = false;
        }
        return sum;
    }

private:
    std::vector<Entry> ring;
    std::size_t windowFrames = 1, head = 0, filled = 0;
    double sampleRate = 48000.0;
    mutable Entry sum;
    mutable bool dirty = true;
};

// ---------------------------------------------------------------------------
// RMS (peak-normalized dBFS, see Units.h).
// ---------------------------------------------------------------------------
struct RmsReading
{
    bool valid = false;          // false until the window has any finite samples
    double meanSquare[kMaxChannels] {};
    double dbfs[kMaxChannels] { -std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity() };
    double windowSeconds = 0.0;
    bool windowFull = false;     // false while the window is still filling after a reset
    float windowPeak[kMaxChannels] {};  // max |x| inside the same window (linear)
    // Crest factor over the window: 20*log10(max channel peak / sqrt(mean channel power)).
    // Undefined (valid=false) below the silence floor.
    bool crestValid = false;
    double crestDb = 0.0;
};

inline void computeCrest (RmsReading& r, int channels) noexcept
{
    const int nc = std::min (channels, kMaxChannels);
    double power = 0.0, peak = 0.0;
    for (int c = 0; c < nc; ++c) { power += r.meanSquare[c]; peak = std::max (peak, static_cast<double> (r.windowPeak[c])); }
    power /= std::max (1, nc);
    const double floorPower = units::dbToLinear (kSilenceFloorDbfs) * units::dbToLinear (kSilenceFloorDbfs);
    r.crestValid = r.valid && power >= floorPower && peak > 0.0;
    r.crestDb = r.crestValid ? 20.0 * std::log10 (peak / std::sqrt (power)) : 0.0;
}

inline RmsReading readRms (const FrameWindow& w, int channels) noexcept
{
    RmsReading r;
    r.windowSeconds = w.effectiveSeconds();
    r.windowFull = w.full();
    const auto& t = w.totals();
    for (int c = 0; c < std::min (channels, kMaxChannels); ++c)
    {
        if (t.count[c] < 0.5) continue;
        r.valid = true;
        r.meanSquare[c] = std::max (0.0, t.sumSq[c] / t.count[c]);
        r.dbfs[c] = units::powerToDb (r.meanSquare[c]);
        r.windowPeak[c] = t.peak[c];
    }
    computeCrest (r, channels);
    return r;
}


// ---------------------------------------------------------------------------
// Stereo correlation and mono fold-down.
//   r = sum(LR) / sqrt(sum(LL) * sum(RR))     (normalized, broadband in M1)
//   Mono fold-down M = (L+R)/2. Reported as the power of M relative to the mean
//   channel power: 0 dB for identical channels, -3.01 dB for one-sided signals,
//   -inf for perfect cancellation.
// Silence is "undefined", never a misleading 0.
// ---------------------------------------------------------------------------
enum class CorrelationStatus
{
    valid,
    silent,           // both channels below the silence floor
    oneChannelSilent, // correlation undefined; mono fold-down still reported
    monoInput,        // single-channel bus
    noData
};



struct CorrelationReading
{
    CorrelationStatus status = CorrelationStatus::noData;
    double correlation = 0.0;        // meaningful only when status == valid
    double monoFoldDownDb = 0.0;     // meaningful when status is valid or oneChannelSilent
    double sideToTotal = 0.0;        // S power / (M power + S power), 0..1
};

inline CorrelationReading readCorrelation (const FrameWindow& w, int channels) noexcept
{
    CorrelationReading r;
    if (channels < 2) { r.status = CorrelationStatus::monoInput; return r; }

    const auto& t = w.totals();
    if (t.paired < 0.5) return r;

    // Use paired sums only: L and R powers over the same samples as the cross term.
    // (Frames carry per-channel sums over finite samples; when no non-finite samples
    // occurred these coincide with the paired sums. Non-finite input is flagged in the UI.)
    const double n = t.paired;
    const double pl = std::max (0.0, t.sumSq[0] / std::max (1.0, t.count[0]));
    const double pr = std::max (0.0, t.sumSq[1] / std::max (1.0, t.count[1]));
    const double cross = t.cross / n;

    const double floorPower = units::dbToLinear (kSilenceFloorDbfs) * units::dbToLinear (kSilenceFloorDbfs);
    const bool lQuiet = pl < floorPower, rQuiet = pr < floorPower;

    if (lQuiet && rQuiet) { r.status = CorrelationStatus::silent; return r; }

    const double meanChannel = 0.5 * (pl + pr);
    const double mid = std::max (0.0, 0.25 * (pl + pr + 2.0 * cross));
    const double side = std::max (0.0, 0.25 * (pl + pr - 2.0 * cross));
    r.monoFoldDownDb = units::powerToDb (mid / meanChannel);
    r.sideToTotal = (mid + side) > 0.0 ? side / (mid + side) : 0.0;

    if (lQuiet || rQuiet) { r.status = CorrelationStatus::oneChannelSilent; return r; }

    r.correlation = std::clamp (cross / std::sqrt (pl * pr), -1.0, 1.0);
    r.status = CorrelationStatus::valid;
    return r;
}

// ---------------------------------------------------------------------------
// Sample peak meter.
// Display ballistics: instant attack, linear-in-dB release of 20 dB / 1.7 s
// (IEC 60268-18 style digital PPM release; DECISIONS D-007, review requested).
// The latched maximum and over count are exact sample values, never ballistic.
// ---------------------------------------------------------------------------
class PeakMeter
{
public:
    void prepare (double newSampleRate) noexcept { sampleRate = newSampleRate; resetAll(); }

    void resetHold() noexcept
    {
        for (auto& c : chan) { c.maxHold = 0.0f; c.overs = 0; c.nonFinite = 0; }
    }

    void resetAll() noexcept
    {
        for (auto& c : chan) c = Channel {};
    }

    void push (const Frame& f) noexcept
    {
        const double dt = static_cast<double> (f.numSamples) / sampleRate;
        const double releaseDb = kReleaseDbPerSecond * dt;
        for (int c = 0; c < std::min<int> (f.numChannels, kMaxChannels); ++c)
        {
            auto& m = chan[c];
            const double framePeakDb = units::linearToDb (f.ch[c].peak);
            m.displayDb = std::max (framePeakDb, std::isfinite (m.displayDb) ? m.displayDb - releaseDb : m.displayDb);
            if (m.displayDb < kDisplayFloorDb) m.displayDb = -std::numeric_limits<double>::infinity();
            m.maxHold = std::max (m.maxHold, f.ch[c].peak);
            m.overs += f.ch[c].overs;
            m.nonFinite += f.ch[c].nonFinite;
        }
    }

    struct Channel
    {
        double displayDb = -std::numeric_limits<double>::infinity(); // ballistic, dBFS (sample peak)
        float maxHold = 0.0f;                                          // exact latched |x| max, linear
        std::uint64_t overs = 0;                                       // samples above 0 dBFS since reset
        std::uint64_t nonFinite = 0;                                   // NaN/Inf samples since reset
    };

    const Channel& channel (int c) const noexcept { return chan[std::clamp (c, 0, kMaxChannels - 1)]; }

    static constexpr double kReleaseDbPerSecond = 20.0 / 1.7;
    static constexpr double kDisplayFloorDb = -120.0;

private:
    double sampleRate = 48000.0;
    Channel chan[kMaxChannels] {};
};
} // namespace cohesion
