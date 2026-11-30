#pragma once

#include "AnalysisModel.h"
#include "PluginProcessor.h"
#include "ui/Views.h"

class CohesionEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit CohesionEditor (CohesionProcessor&);
    ~CohesionEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int kBaseWidth = 1120, kBaseHeight = 660;

    // Test hook: drain analysis and repaint synchronously (used by headless tests).
    void pumpAnalysisForTest (double nowMs) { model.update (nowMs); }
    const AnalysisModel::Snapshot& snapshotForTest() const { return model.snapshot(); }

private:
    void timerCallback() override;
    void restoreUiState();
    void storeUiState();

    CohesionProcessor& proc;
    AnalysisModel model;
    WaveformView waveform { model.snapshot() };
    LevelMeterView levels { model.snapshot() };
    CorrelationView correlation { model.snapshot() };

    juce::ComboBox rmsWindow, waveSpan;
    juce::TextButton freeze { "Freeze" }, resetPeaks { "Reset peaks" };
    juce::Label rmsLabel { {}, "RMS window" }, spanLabel { {}, "History" };

    juce::ComponentBoundsConstrainer constrainer;
    unsigned tick = 0;
    float scale = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CohesionEditor)
};
