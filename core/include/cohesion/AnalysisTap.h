// Epsilon Cohesion — audio-thread analysis tap.
//
// The tap READS the host buffer and never writes it. It reduces audio into fixed
// size Frames (kFrameLength samples) holding sufficient statistics for every M1
// meter: per-channel min / max / |peak| / sum of squares, the L*R cross sum,
// over and non-finite counts. Frames go to the UI/analysis side through a
// preallocated SPSC queue.
//
// Properties that the tests pin down:
//   * Block-size independence: identical frames whatever the host block partition.
//   * O(1) per sample, no allocation, no locks, no syscalls (push may drop on overflow).
//   * Non-finite samples (NaN/Inf) are counted and excluded from the statistics;
//     the host audio itself is untouched (Monitor must stay bit-identical).
#pragma once

#include "SpscQueue.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace cohesion
{
inline constexpr int kMaxChannels = 2;
inline constexpr int kFrameLength = 64; // samples per frame (1.45 ms @ 44.1 kHz, 0.33 ms @ 192 kHz)
inline constexpr int kPointsPerFrame = 4; // raw sample pairs kept per frame for the stereo-field view (every 16th sample)

struct ChannelStats
{
    float minimum = 0.0f;     // most negative finite sample
    float maximum = 0.0f;     // most positive finite sample
    float peak = 0.0f;        // max |x| over finite samples
    double sumSquares = 0.0;  // sum of x^2 (double accumulation)
    std::uint32_t overs = 0;     // samples with |x| > 1.0 (above 0 dBFS)
    std::uint32_t nonFinite = 0; // NaN / Inf samples (excluded from the above)
};

struct Frame
{
    std::uint64_t index = 0;   // running frame counter since the last reset (gap detection)
    std::int32_t numSamples = 0;
    std::int32_t numChannels = 0;
    ChannelStats ch[kMaxChannels] {};
    double sumCross = 0.0;     // sum of L*R over samples where both are finite
    std::int32_t pairedSamples = 0; // samples counted in sumCross
    float points[kPointsPerFrame][kMaxChannels] {}; // actual samples (non-finite -> 0), for the stereo field
};

class AnalysisTap
{
public:
    explicit AnalysisTap (std::size_t queueFrames = 32768) : queue (queueFrames) {}

    // Producer thread only. Touches producer-side state (never the queue), so a
    // consumer may keep popping concurrently; it should discard pre-reset frames
    // (Frame::index restarts at 0) — see plugin AnalysisModel.
    void reset (int channels) noexcept
    {
        numChannels = std::clamp (channels, 1, kMaxChannels);
        nextIndex = 0;
        startFrame();
    }

    // Audio thread. channelData[c] points to numSamples readable floats.
    template <typename Sample>
    void process (const Sample* const* channelData, int channels, int numSamples) noexcept
    {
        const int nc = std::min (channels, numChannels);
        for (int i = 0; i < numSamples; ++i)
        {
            bool allFinite = true;
            double v[kMaxChannels] {};
            for (int c = 0; c < nc; ++c)
            {
                const double x = static_cast<double> (channelData[c][i]);
                auto& s = current.ch[c];
                if (! std::isfinite (x))
                {
                    ++s.nonFinite;
                    allFinite = false;
                    continue;
                }
                const float xf = static_cast<float> (x);
                if (! seen[c]) { s.minimum = s.maximum = xf; seen[c] = true; }
                else { s.minimum = std::min (s.minimum, xf); s.maximum = std::max (s.maximum, xf); }
                const double a = std::abs (x);
                s.peak = std::max (s.peak, static_cast<float> (a));
                s.sumSquares += x * x;
                if (a > 1.0) ++s.overs;
                v[c] = x;
            }
            if (current.numSamples % (kFrameLength / kPointsPerFrame) == 0)
            {
                const int k = current.numSamples / (kFrameLength / kPointsPerFrame);
                for (int c = 0; c < nc; ++c)
                {
                    const double x = static_cast<double> (channelData[c][i]);
                    current.points[k][c] = std::isfinite (x) ? static_cast<float> (x) : 0.0f;
                }
            }
            if (nc == 2 && allFinite)
            {
                current.sumCross += v[0] * v[1];
                ++current.pairedSamples;
            }
            if (++current.numSamples == kFrameLength)
            {
                queue.push (current);
                startFrame();
            }
        }
    }

    SpscQueue<Frame>& frames() noexcept { return queue; }
    // Producer thread only (not synchronised); consumers use Frame::numChannels.
    int channels() const noexcept { return numChannels; }

private:
    void startFrame() noexcept
    {
        current = Frame {};
        current.index = nextIndex++;
        current.numChannels = numChannels;
        seen[0] = seen[1] = false;
    }

    SpscQueue<Frame> queue;
    Frame current {};
    bool seen[kMaxChannels] {};
    int numChannels = 2;
    std::uint64_t nextIndex = 0;
};
} // namespace cohesion
