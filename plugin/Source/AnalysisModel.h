// Epsilon Cohesion — message-thread analysis model.
//
// Single consumer of the processor's Frame queue. Owns the meters and waveform
// history and produces an immutable Snapshot for the views. Views never touch the
// queue or the meters directly, so paint() cannot race with analysis.
// All buffers are allocated in the constructor / prepare(); update() does not allocate.
#pragma once

#include "PluginProcessor.h"

#include "cohesion/Meters.h"
#include "cohesion/WaveformRing.h"

#include <array>

class AnalysisModel
{
public:
    static constexpr std::size_t kWaveColumns = 2048;   // fixed resolution over the chosen span
    static constexpr std::size_t kMaxFramesPerUpdate = 1 << 15;

    struct Snapshot
    {
        // Provenance: every value below is measured from this instance's audio.
        double sampleRate = 0.0;
        int channels = 0;
        int blockSize = 0;
        std::uint64_t framesAnalysed = 0;
        std::uint64_t droppedFrames = 0;   // queue overflow since attach (honest gap count)
        bool receivingAudio = false;       // frames arrived within the last 250 ms

        cohesion::RmsReading rms;
        cohesion::CorrelationReading correlation;
        std::array<cohesion::PeakMeter::Channel, cohesion::kMaxChannels> peak {};

        double waveSpanSeconds = 0.0;
        std::size_t waveColumns = kWaveColumns; // newest columns of `wave` that cover the span
        std::array<cohesion::WaveColumn, kWaveColumns> wave {};
        bool frozen = false;
    };

    explicit AnalysisModel (CohesionProcessor& p) : proc (p)
    {
        window.prepare (192000.0, 3.0); // sized for the worst case; re-prepared on rate change
        wave.prepare (kWaveColumns, 1);
        proc.setConsumerAttached (true);
    }

    ~AnalysisModel() { proc.setConsumerAttached (false); }

    void setRmsWindowSeconds (double s) { rmsWindow = s; window.setWindowSeconds (s); }
    void setWaveSpanSeconds (double s) { waveSpan = s; configureWave(); }
    void setFrozen (bool f) { snap.frozen = f; }
    void resetPeaks() { peak.resetHold(); }
    double rmsWindowSeconds() const { return rmsWindow; }
    double waveSpanSeconds() const { return waveSpan; }

    // Message thread, called from the editor timer. Returns true if anything changed.
    bool update (double nowMs)
    {
        const auto generation = proc.resetGeneration();
        if (generation != seenGeneration)
        {
            // Producer restarted (attach, prepareToPlay): discard stale frames and state.
            seenGeneration = generation;
            proc.tap().frames().drain();
            overflowBase = proc.tap().frames().overflows();
            rate = 0.0; // force re-prepare on the first new frame
            framesAnalysed = 0;
        }

        const double hostRate = proc.currentSampleRate();
        if (hostRate > 0.0 && std::abs (hostRate - rate) > 1.0e-6)
        {
            rate = hostRate;
            window.prepare (rate, 3.0);
            window.setWindowSeconds (rmsWindow);
            peak.prepare (rate);
            configureWave();
        }

        cohesion::Frame f;
        std::size_t n = 0;
        while (n < kMaxFramesPerUpdate && proc.tap().frames().pop (f))
        {
            ++n;
            channels = f.numChannels;
            window.push (f);
            peak.push (f);
            if (! snap.frozen) wave.push (f);
        }
        framesAnalysed += n;
        if (n > 0) lastDataMs = nowMs;

        snap.sampleRate = rate;
        snap.channels = channels;
        snap.blockSize = proc.currentBlockSize();
        snap.framesAnalysed = framesAnalysed;
        snap.droppedFrames = proc.tap().frames().overflows() - overflowBase;
        snap.receivingAudio = nowMs - lastDataMs < 250.0;
        snap.rms = cohesion::readRms (window, channels);
        snap.correlation = cohesion::readCorrelation (window, channels);
        for (int c = 0; c < cohesion::kMaxChannels; ++c) snap.peak[(size_t) c] = peak.channel (c);
        snap.waveColumns = activeColumns;
        snap.waveSpanSeconds = static_cast<double> (wave.samplesPerColumn()) * static_cast<double> (activeColumns) / std::max (rate, 1.0);
        if (! snap.frozen) wave.copyLatest (snap.wave.data(), kWaveColumns);
        return n > 0;
    }

    const Snapshot& snapshot() const noexcept { return snap; }

private:
    void configureWave()
    {
        // Smallest whole number of frames per column that fits the span into the
        // ring, then exactly as many columns as the span needs (span error < 1 column).
        const double framesTotal = waveSpan * std::max (rate, 1.0) / cohesion::kFrameLength;
        const int framesPerColumn = std::max (1, static_cast<int> (std::ceil (framesTotal / kWaveColumns)));
        activeColumns = std::clamp<std::size_t> (static_cast<std::size_t> (std::lround (framesTotal / framesPerColumn)), 1, kWaveColumns);
        wave.setFramesPerColumn (framesPerColumn);
    }

    CohesionProcessor& proc;
    cohesion::FrameWindow window;
    cohesion::PeakMeter peak;
    cohesion::WaveformRing wave;
    double rate = 0.0, rmsWindow = 0.3, waveSpan = 4.0, lastDataMs = -1.0e9;
    int channels = 0;
    std::size_t activeColumns = kWaveColumns;
    std::uint32_t seenGeneration = 0xffffffffu;
    std::uint64_t overflowBase = 0, framesAnalysed = 0;
    Snapshot snap;
};
