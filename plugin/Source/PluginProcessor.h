// Epsilon Cohesion — audio processor (M1: Monitor mode only).
//
// Monitor contract (handoff §01/§03, Issue #1):
//   * The host buffer is never written: output is bit-identical to input for
//     float AND double processing (double is handled natively so the wrapper
//     never round-trips 64-bit audio through float).
//   * Zero added latency, zero tail.
//   * The audio callback only reads samples into AnalysisTap (no allocation,
//     no locks, no logging). Everything else happens on the message thread.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "cohesion/AnalysisTap.h"

#include <atomic>

class CohesionProcessor final : public juce::AudioProcessor
{
public:
    CohesionProcessor();

    // ---- AudioProcessor ----
    const juce::String getName() const override { return JucePlugin_Name; }
    void prepareToPlay (double sampleRate, int maximumExpectedSamplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlock (juce::AudioBuffer<double>&, juce::MidiBuffer&) override;
    bool supportsDoublePrecisionProcessing() const override { return true; }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- Analysis link (message thread <-> audio thread) ----
    cohesion::AnalysisTap& tap() noexcept { return analysisTap; }

    // Message thread: attach/detach the single consumer (the editor's model).
    // Attaching requests a producer-side reset; the consumer must ignore frames
    // until resetGeneration() changes (see AnalysisModel).
    void setConsumerAttached (bool attached) noexcept;
    std::uint32_t resetGeneration() const noexcept { return producerResets.load (std::memory_order_acquire); }

    double currentSampleRate() const noexcept { return sampleRateHz.load (std::memory_order_relaxed); }
    int currentBlockSize() const noexcept { return lastBlockSize.load (std::memory_order_relaxed); }

    // UI preferences persisted with the session (no automatable parameters in M1).
    juce::ValueTree& uiState() noexcept { return ui; }

private:
    template <typename Sample>
    void observe (const juce::AudioBuffer<Sample>&) noexcept;

    cohesion::AnalysisTap analysisTap { 32768 };
    std::atomic<bool> consumerAttached { false };
    std::atomic<bool> resetRequested { false };
    std::atomic<std::uint32_t> producerResets { 0 };
    std::atomic<double> sampleRateHz { 48000.0 };
    std::atomic<int> lastBlockSize { 0 };

    juce::ValueTree ui { "CohesionUI" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CohesionProcessor)
};
