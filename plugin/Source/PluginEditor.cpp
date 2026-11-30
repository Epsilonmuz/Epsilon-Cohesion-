#include "PluginEditor.h"

namespace
{
const double kRmsWindows[] = { 0.05, 0.3, 1.0, 3.0 };
const double kSpans[] = { 2.0, 4.0, 10.0, 30.0 };

void styleCombo (juce::ComboBox& c)
{
    c.setColour (juce::ComboBox::backgroundColourId, theme::panel);
    c.setColour (juce::ComboBox::outlineColourId, theme::panelEdge);
    c.setColour (juce::ComboBox::textColourId, theme::ink);
    c.setColour (juce::ComboBox::arrowColourId, theme::inkDim);
}

void styleButton (juce::TextButton& b, bool toggle)
{
    b.setClickingTogglesState (toggle);
    b.setColour (juce::TextButton::buttonColourId, theme::panel);
    b.setColour (juce::TextButton::buttonOnColourId, theme::amber.withAlpha (0.25f));
    b.setColour (juce::TextButton::textColourOffId, theme::ink);
    b.setColour (juce::TextButton::textColourOnId, theme::amber);
    b.setColour (juce::ComboBox::outlineColourId, theme::panelEdge);
}
} // namespace

CohesionEditor::CohesionEditor (CohesionProcessor& p) : AudioProcessorEditor (p), proc (p), model (p)
{
    for (auto* v : std::initializer_list<juce::Component*> { &answers, &waveform, &levels, &correlation, &field })
        addAndMakeVisible (v);

    for (int i = 0; i < 4; ++i)
    {
        rmsWindow.addItem (juce::String (kRmsWindows[i] * 1000.0, 0) + " ms", i + 1);
        waveSpan.addItem (juce::String (kSpans[i], 0) + " s", i + 1);
    }
    rmsWindow.setTooltip ("Integration time for RMS and correlation (rectangular window, quantized to 64 samples).");
    waveSpan.setTooltip ("Time covered by the waveform history. Changing it restarts the history.");
    freeze.setTooltip ("Freeze the waveform view. Meters keep measuring.");
    resetPeaks.setTooltip ("Clear latched maximum, over and non-finite counters.");
    guideButton.setTooltip ("Show a plain-language explanation on every panel.");

    for (auto* c : { &rmsWindow, &waveSpan }) { styleCombo (*c); addAndMakeVisible (c); }
    styleButton (freeze, true);
    styleButton (resetPeaks, false);
    styleButton (guideButton, true);
    guideButton.setColour (juce::TextButton::buttonOnColourId, theme::teal.withAlpha (0.22f));
    guideButton.setColour (juce::TextButton::textColourOnId, theme::teal);
    addAndMakeVisible (freeze);
    addAndMakeVisible (resetPeaks);
    addAndMakeVisible (guideButton);
    for (auto* l : { &rmsLabel, &spanLabel })
    {
        l->setColour (juce::Label::textColourId, theme::inkDim);
        l->setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (l);
    }

    rmsWindow.onChange = [this] { model.setRmsWindowSeconds (kRmsWindows[juce::jlimit (0, 3, rmsWindow.getSelectedItemIndex())]); storeUiState(); };
    waveSpan.onChange = [this] { model.setWaveSpanSeconds (kSpans[juce::jlimit (0, 3, waveSpan.getSelectedItemIndex())]); storeUiState(); };
    freeze.onClick = [this] { model.setFrozen (freeze.getToggleState()); };
    resetPeaks.onClick = [this] { model.resetPeaks(); };
    guideButton.onClick = [this] {
        const bool on = guideButton.getToggleState();
        for (auto* v : std::initializer_list<SnapshotView*> { &answers, &waveform, &levels, &correlation, &field }) { v->guide = on; v->repaint(); }
    };

    restoreUiState();

    constrainer.setFixedAspectRatio ((double) kBaseWidth / kBaseHeight);
    constrainer.setSizeLimits (kBaseWidth * 3 / 4, kBaseHeight * 3 / 4, kBaseWidth * 2, kBaseHeight * 2);
    setConstrainer (&constrainer);
    setResizable (true, true);
    setSize (kBaseWidth, kBaseHeight);

    // 60 Hz tick; the waveform and the meters each repaint at 30 FPS on alternate
    // ticks so the OS never merges both dirty regions into one large repaint.
    startTimerHz (60);
}

CohesionEditor::~CohesionEditor()
{
    stopTimer();
}

void CohesionEditor::restoreUiState()
{
    auto& ui = proc.uiState();
    const int r = (int) ui.getProperty ("rmsWindowIndex", 1);
    const int s = (int) ui.getProperty ("waveSpanIndex", 1);
    rmsWindow.setSelectedItemIndex (juce::jlimit (0, 3, r), juce::dontSendNotification);
    waveSpan.setSelectedItemIndex (juce::jlimit (0, 3, s), juce::dontSendNotification);
    model.setRmsWindowSeconds (kRmsWindows[juce::jlimit (0, 3, r)]);
    model.setWaveSpanSeconds (kSpans[juce::jlimit (0, 3, s)]);
}

void CohesionEditor::storeUiState()
{
    auto& ui = proc.uiState();
    ui.setProperty ("rmsWindowIndex", rmsWindow.getSelectedItemIndex(), nullptr);
    ui.setProperty ("waveSpanIndex", waveSpan.getSelectedItemIndex(), nullptr);
}

void CohesionEditor::timerCallback()
{
    const bool changed = model.update (juce::Time::getMillisecondCounterHiRes());
    const bool idleRefresh = (tick % 30) == 0; // keeps status text (e.g. "no input") current
    if (changed || idleRefresh)
    {
        if ((tick & 1u) == 0) { waveform.repaint(); field.repaint(); }
        else { answers.repaint(); levels.repaint(); correlation.repaint(); }
    }
    if (idleRefresh)
        repaint (getLocalBounds().removeFromBottom (juce::roundToInt (30.0f * scale)));
    ++tick;
}

void CohesionEditor::paint (juce::Graphics& g)
{
    const float s = scale;
    g.fillAll (theme::background);
    const auto& snap = model.snapshot();

    // ---- Header: EPSILON wordmark with wave underline, product name, mode chip ----
    auto header = getLocalBounds().toFloat().reduced (20.0f * s, 0).removeFromTop (64.0f * s);
    g.setColour (theme::ink);
    g.setFont (theme::ui (20.0f * s, true).withExtraKerningFactor (0.28f));
    auto word = header.removeFromLeft (132.0f * s);
    g.drawText ("EPSILON", word.withTrimmedBottom (14.0f * s), juce::Justification::bottomLeft);
    juce::Path wave;
    const float wy = word.getBottom() - 15.0f * s;
    wave.startNewSubPath (word.getX(), wy);
    for (int i = 1; i <= 48; ++i)
    {
        const float t = (float) i / 48.0f;
        wave.lineTo (word.getX() + t * 112.0f * s, wy + std::sin (t * juce::MathConstants<float>::twoPi * 2.0f) * 2.2f * s * (1.0f - t * 0.6f));
    }
    g.setColour (theme::teal);
    g.strokePath (wave, juce::PathStrokeType (1.4f * s));

    g.setColour (theme::inkDim);
    g.setFont (theme::ui (20.0f * s).withExtraKerningFactor (0.18f));
    g.drawText ("COHESION", header.removeFromLeft (150.0f * s).withTrimmedBottom (14.0f * s), juce::Justification::bottomLeft);

    auto chip = juce::Rectangle<float> (header.getX(), header.getBottom() - 42.0f * s, 200.0f * s, 24.0f * s);
    g.setColour (theme::teal.withAlpha (0.12f));
    g.fillRoundedRectangle (chip, 12.0f * s);
    g.setColour (theme::teal);
    g.drawRoundedRectangle (chip, 12.0f * s, 1.0f);
    g.setFont (theme::ui (11.0f * s, true));
    g.drawText (juce::String::fromUTF8 ("MONITOR  \xc2\xb7  BIT-IDENTICAL"), chip, juce::Justification::centred);

    // ---- Status bar: provenance and honesty flags ----
    auto status = getLocalBounds().toFloat().removeFromBottom (30.0f * s).reduced (20.0f * s, 0);
    g.setColour (theme::panelEdge);
    g.drawHorizontalLine ((int) status.getY(), 0.0f, (float) getWidth());
    g.setFont (theme::numeric (10.5f * s));

    juce::StringArray parts;
    parts.add (snap.sampleRate > 0 ? juce::String (snap.sampleRate / 1000.0, 1) + " kHz" : juce::String ("-- kHz"));
    parts.add (juce::String (snap.channels) + " ch");
    parts.add ("block " + juce::String (snap.blockSize));
    parts.add ("latency 0 smp");
    parts.add (snap.receivingAudio ? "receiving audio" : "no audio");
    g.setColour (theme::inkDim);
    g.drawText (parts.joinIntoString (juce::String::fromUTF8 ("   \xc2\xb7   ")), status, juce::Justification::centredLeft);

    juce::StringArray warnings;
    std::uint64_t nonFinite = snap.peak[0].nonFinite + snap.peak[1].nonFinite;
    if (snap.droppedFrames > 0) warnings.add ("ANALYSIS GAPS: " + juce::String ((juce::int64) snap.droppedFrames) + " frames");
    if (nonFinite > 0) warnings.add ("NON-FINITE INPUT: " + juce::String ((juce::int64) nonFinite) + " smp (passed through untouched)");
    g.setColour (warnings.isEmpty() ? theme::inkFaint : theme::amber);
    g.drawText (warnings.isEmpty() ? juce::String ("All traces measured from this instance's audio") : warnings.joinIntoString (juce::String::fromUTF8 ("   \xc2\xb7   ")),
                status, juce::Justification::centredRight);
}

void CohesionEditor::resized()
{
    scale = (float) getWidth() / (float) kBaseWidth;
    const float s = scale;
    for (auto* v : std::initializer_list<SnapshotView*> { &answers, &waveform, &levels, &correlation, &field }) v->scale = s;

    auto area = getLocalBounds().reduced (juce::roundToInt (20.0f * s), 0);
    auto header = area.removeFromTop (juce::roundToInt (64.0f * s));
    area.removeFromBottom (juce::roundToInt (40.0f * s));

    // Controls on the right of the header.
    auto controls = header.removeFromBottom (juce::roundToInt (40.0f * s)).removeFromTop (juce::roundToInt (26.0f * s));
    const auto w = [s] (float v) { return juce::roundToInt (v * s); };
    guideButton.setBounds (controls.removeFromRight (w (92)));
    controls.removeFromRight (w (8));
    resetPeaks.setBounds (controls.removeFromRight (w (104)));
    controls.removeFromRight (w (8));
    freeze.setBounds (controls.removeFromRight (w (80)));
    controls.removeFromRight (w (16));
    waveSpan.setBounds (controls.removeFromRight (w (76)));
    spanLabel.setBounds (controls.removeFromRight (w (60)));
    controls.removeFromRight (w (8));
    rmsWindow.setBounds (controls.removeFromRight (w (90)));
    rmsLabel.setBounds (controls.removeFromRight (w (84)));
    for (auto* l : { &rmsLabel, &spanLabel }) l->setFont (theme::ui (12.0f * s));

    // Answer bar: the first thing the eye lands on.
    answers.setBounds (area.removeFromTop (w (100)));
    area.removeFromTop (w (12));

    auto right = area.removeFromRight (w (300));
    area.removeFromRight (w (12));
    auto bottom = area.removeFromBottom (w (168));
    area.removeFromBottom (w (12));
    correlation.setBounds (bottom);
    field.setBounds (right.removeFromBottom (w (168)));
    right.removeFromBottom (w (12));
    levels.setBounds (right);
    waveform.setBounds (area);
}
