// Epsilon Cohesion — min/max decimated waveform history.
//
// Each column covers exactly `samplesPerColumn` input samples and stores the true
// minimum and maximum of those samples (no averaging, no smoothing), so a drawn
// column always contains every sample peak that occurred in its time span.
// Columns are built from Frames: samplesPerColumn is a whole number of frames.
//
// The ring is preallocated; push() and copyLatest() never allocate.
#pragma once

#include "AnalysisTap.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace cohesion
{
struct WaveColumn
{
    float minimum[kMaxChannels] {};
    float maximum[kMaxChannels] {};
    bool over[kMaxChannels] {};     // a sample above 0 dBFS occurred in this column
    bool valid = false;             // false for never-written slots
    bool gap = false;               // analysis frames were dropped inside this column
    // Per-column sums for the phase lane (correlation over exactly this column's samples).
    double sumSq[kMaxChannels] {};
    double sumCross = 0.0;
    std::int32_t paired = 0;
};

// Correlation over one column; returns false when undefined (silence below the
// -90 dBFS floor, one channel silent, or no paired samples).
inline bool columnCorrelation (const WaveColumn& col, double& r) noexcept
{
    if (! col.valid || col.paired <= 0) return false;
    const double n = static_cast<double> (col.paired);
    const double pl = col.sumSq[0] / n, pr = col.sumSq[1] / n;
    const double floorPower = 1.0e-9; // -90 dBFS mean power, matches kSilenceFloorDbfs
    if (pl < floorPower || pr < floorPower) return false;
    r = std::clamp (col.sumCross / std::sqrt (col.sumSq[0] * col.sumSq[1]), -1.0, 1.0);
    return true;
}

class WaveformRing
{
public:
    void prepare (std::size_t capacityColumns, int framesEachColumn)
    {
        columns.assign (std::max<std::size_t> (capacityColumns, 1), WaveColumn {});
        setFramesPerColumn (framesEachColumn);
    }

    void setFramesPerColumn (int frames) noexcept
    {
        framesPerColumn = std::max (frames, 1);
        clear();
    }

    int samplesPerColumn() const noexcept { return framesPerColumn * kFrameLength; }
    std::size_t capacity() const noexcept { return columns.size(); }
    std::uint64_t columnsWritten() const noexcept { return written; }

    void clear() noexcept
    {
        std::fill (columns.begin(), columns.end(), WaveColumn {});
        head = 0; written = 0; framesInColumn = 0; pending = WaveColumn {};
        expectedFrame = 0; haveExpected = false;
    }

    void push (const Frame& f) noexcept
    {
        const bool gapHere = haveExpected && f.index != expectedFrame;
        expectedFrame = f.index + 1;
        haveExpected = true;

        for (int c = 0; c < std::min<int> (f.numChannels, kMaxChannels); ++c)
        {
            const auto& s = f.ch[c];
            const bool any = s.nonFinite < static_cast<std::uint32_t> (f.numSamples);
            if (! any) continue;
            if (! hasData[c]) { pending.minimum[c] = s.minimum; pending.maximum[c] = s.maximum; hasData[c] = true; }
            else
            {
                pending.minimum[c] = std::min (pending.minimum[c], s.minimum);
                pending.maximum[c] = std::max (pending.maximum[c], s.maximum);
            }
            pending.over[c] = pending.over[c] || s.overs > 0;
        }
        pending.gap = pending.gap || gapHere;
        if (f.numChannels == 2 && f.ch[0].nonFinite == 0 && f.ch[1].nonFinite == 0)
        {
            pending.sumSq[0] += f.ch[0].sumSquares;
            pending.sumSq[1] += f.ch[1].sumSquares;
            pending.sumCross += f.sumCross;
            pending.paired += f.pairedSamples;
        }

        if (++framesInColumn == framesPerColumn)
        {
            pending.valid = true;
            columns[head] = pending;
            head = (head + 1) % columns.size();
            ++written;
            pending = WaveColumn {};
            hasData[0] = hasData[1] = false;
            framesInColumn = 0;
        }
    }

    // Copies the newest `count` columns, oldest first, into dest (caller-owned,
    // at least `count` long). Slots never written come back with valid == false.
    void copyLatest (WaveColumn* dest, std::size_t count) const noexcept
    {
        count = std::min (count, columns.size());
        const std::size_t start = (head + columns.size() - count) % columns.size();
        for (std::size_t i = 0; i < count; ++i)
            dest[i] = columns[(start + i) % columns.size()];
    }

private:
    std::vector<WaveColumn> columns;
    std::size_t head = 0;
    std::uint64_t written = 0;
    int framesPerColumn = 1, framesInColumn = 0;
    WaveColumn pending {};
    bool hasData[kMaxChannels] {};
    std::uint64_t expectedFrame = 0;
    bool haveExpected = false;
};
} // namespace cohesion
