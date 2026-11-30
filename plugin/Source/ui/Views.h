// Epsilon Cohesion — M1 views. Each view paints ONLY from AnalysisModel::Snapshot,
// i.e. from audio measured by this instance. No synthetic or decorative data.
#pragma once

#include "../AnalysisModel.h"
#include "Theme.h"

class SnapshotView : public juce::Component
{
public:
    explicit SnapshotView (const AnalysisModel::Snapshot& s) : snap (s) { setOpaque (false); }
    float scale = 1.0f;

protected:
    const AnalysisModel::Snapshot& snap;
};

class WaveformView final : public SnapshotView
{
public:
    using SnapshotView::SnapshotView;
    void paint (juce::Graphics&) override;
};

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
