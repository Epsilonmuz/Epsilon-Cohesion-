// Epsilon Cohesion — views. Each view paints ONLY from AnalysisModel::Snapshot,
// i.e. from audio measured by this instance. No synthetic or decorative data.
#pragma once

#include "../AnalysisModel.h"
#include "Theme.h"

class SnapshotView : public juce::Component
{
public:
    explicit SnapshotView (const AnalysisModel::Snapshot& s) : snap (s) { setOpaque (false); }
    float scale = 1.0f;
    bool guide = false;   // Guide mode: plain-language explanation drawn over the panel

protected:
    // Draws the guide caption along the bottom of the panel when guide mode is on.
    void drawGuide (juce::Graphics&, juce::Rectangle<float> bounds, const juce::String& text) const;
    const AnalysisModel::Snapshot& snap;
};

// Four plain-language answers: Clipping, Punch, Mono, Width.
class AnswerBar final : public SnapshotView
{
public:
    using SnapshotView::SnapshotView;
    void paint (juce::Graphics&) override;
};

// Stereo waveform (exact min/max) with the phase lane underneath.
class WaveformView final : public SnapshotView
{
public:
    using SnapshotView::SnapshotView;
    void paint (juce::Graphics&) override;
};

// Peak/RMS meters with the punch (crest) bracket.
class LevelMeterView final : public SnapshotView
{
public:
    using SnapshotView::SnapshotView;
    void paint (juce::Graphics&) override;
    static constexpr double kTopDb = 6.0, kBottomDb = -60.0;
};

class CorrelationView final : public SnapshotView
{
public:
    using SnapshotView::SnapshotView;
    void paint (juce::Graphics&) override;
};

// Stereo field (vectorscope) from real decimated samples.
class StereoFieldView final : public SnapshotView
{
public:
    using SnapshotView::SnapshotView;
    void paint (juce::Graphics&) override;
};
