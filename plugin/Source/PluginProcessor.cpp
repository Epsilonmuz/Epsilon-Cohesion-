#include "PluginProcessor.h"
#include "PluginEditor.h"

CohesionProcessor::CohesionProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
}

bool CohesionProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    // Pass-through requires identical layouts; analysis covers mono and stereo.
    return in == out && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void CohesionProcessor::prepareToPlay (double sampleRate, int)
{
    sampleRateHz.store (sampleRate, std::memory_order_relaxed);
    setLatencySamples (0);
    // Host guarantees processBlock is not running during prepareToPlay; the reset
    // itself happens on the audio thread at the next block, to keep a single writer.
    resetRequested.store (true, std::memory_order_release);
}

void CohesionProcessor::setConsumerAttached (bool attached) noexcept
{
    if (attached)
        resetRequested.store (true, std::memory_order_release);
    consumerAttached.store (attached, std::memory_order_release);
}

template <typename Sample>
void CohesionProcessor::observe (const juce::AudioBuffer<Sample>& buffer) noexcept
{
    const int numSamples = buffer.getNumSamples();
    lastBlockSize.store (numSamples, std::memory_order_relaxed);

    if (resetRequested.exchange (false, std::memory_order_acq_rel))
    {
        analysisTap.reset (getTotalNumInputChannels());
        producerResets.fetch_add (1, std::memory_order_acq_rel);
    }

    if (! consumerAttached.load (std::memory_order_acquire) || numSamples <= 0)
        return;

    // Reads only. ScopedNoDenormals changes FP flags for this thread's arithmetic
    // in the tap; it cannot alter the samples, which are never written.
    juce::ScopedNoDenormals noDenormals;
    analysisTap.process (buffer.getArrayOfReadPointers(), juce::jmin (buffer.getNumChannels(), getTotalNumInputChannels()), numSamples);
}

void CohesionProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    observe (buffer); // Monitor: buffer untouched => bit-identical output.
}

void CohesionProcessor::processBlock (juce::AudioBuffer<double>& buffer, juce::MidiBuffer&)
{
    observe (buffer);
}

void CohesionProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::ValueTree state ("EpsilonCohesion");
    state.setProperty ("version", JucePlugin_VersionString, nullptr);
    state.appendChild (ui.createCopy(), nullptr);
    juce::MemoryOutputStream out (dest, false);
    state.writeToStream (out);
}

void CohesionProcessor::setStateInformation (const void* data, int size)
{
    const auto state = juce::ValueTree::readFromData (data, static_cast<size_t> (size));
    if (! state.hasType ("EpsilonCohesion"))
        return;
    const auto savedUi = state.getChildWithName ("CohesionUI");
    if (savedUi.isValid())
        ui.copyPropertiesFrom (savedUi, nullptr);
}

juce::AudioProcessorEditor* CohesionProcessor::createEditor()
{
    return new CohesionEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new CohesionProcessor();
}
