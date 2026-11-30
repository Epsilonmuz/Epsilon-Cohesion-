#include "Views.h"

using namespace cohesion;

// ---------------------------------------------------------------------------
// Waveform: min/max columns merged exactly into pixel columns.
// ---------------------------------------------------------------------------
void WaveformView::paint (juce::Graphics& g)
{
    const float s = scale;
    auto bounds = getLocalBounds().toFloat();
    theme::drawPanel (g, bounds, juce::String::fromUTF8 ("Stereo waveform  \xc2\xb7  sample min / max"), s);

    auto area = bounds.reduced (14.0f * s).withTrimmedTop (22.0f * s).withTrimmedLeft (18.0f * s);
    const int lanes = snap.channels >= 2 ? 2 : 1;
    const float laneH = area.getHeight() / (float) lanes;

    g.setFont (theme::numeric (10.5f * s));
    g.setColour (theme::inkDim);
    g.drawText (juce::String (snap.waveSpanSeconds, 1) + " s", bounds.reduced (14.0f * s, 10.0f * s).removeFromTop (16.0f * s),
                juce::Justification::topRight);

    const int px = juce::jmax (1, (int) area.getWidth());
    // Only the newest snap.waveColumns entries belong to the selected span.
    const auto n = juce::jlimit<size_t> (1, snap.wave.size(), snap.waveColumns);
    const auto* cols = snap.wave.data() + (snap.wave.size() - n);
    bool anyValid = false, anyOver = false, anyGap = false;

    for (int lane = 0; lane < lanes; ++lane)
    {
        const auto laneArea = juce::Rectangle<float> (area.getX(), area.getY() + laneH * (float) lane, area.getWidth(), laneH).reduced (0, 4.0f * s);
        const float mid = laneArea.getCentreY(), half = laneArea.getHeight() * 0.5f;

        // Grid: 0, ±0.5 (−6.02 dBFS), ±1.0 (0 dBFS)
        g.setColour (theme::grid);
        for (float v : { -0.5f, 0.5f })
            g.drawHorizontalLine ((int) (mid - v * half), laneArea.getX(), laneArea.getRight());
        g.setColour (theme::gridStrong);
        g.drawHorizontalLine ((int) mid, laneArea.getX(), laneArea.getRight());
        g.setColour (theme::inkDim);
        g.setFont (theme::ui (11.0f * s, true));
        g.drawText (lanes == 1 ? "M" : (lane == 0 ? "L" : "R"), juce::Rectangle<float> (area.getX() - 18.0f * s, mid - 8.0f * s, 14.0f * s, 16.0f * s),
                    juce::Justification::centredLeft);

        for (int x = 0; x < px; ++x)
        {
            const auto c0 = (size_t) x * n / (size_t) px, c1 = juce::jmax (c0 + 1, (size_t) (x + 1) * n / (size_t) px);
            float lo = 0, hi = 0; bool have = false, over = false, gap = false;
            for (auto c = c0; c < c1 && c < n; ++c)
            {
                const auto& col = cols[c];
                if (! col.valid) continue;
                gap = gap || col.gap;
                over = over || col.over[lane];
                if (! have) { lo = col.minimum[lane]; hi = col.maximum[lane]; have = true; }
                else { lo = juce::jmin (lo, col.minimum[lane]); hi = juce::jmax (hi, col.maximum[lane]); }
            }
            if (! have) continue;
            anyValid = true; anyOver = anyOver || over; anyGap = anyGap || gap;
            const float y0 = mid - juce::jlimit (-1.0f, 1.0f, hi) * half;
            const float y1 = mid - juce::jlimit (-1.0f, 1.0f, lo) * half;
            g.setColour (over ? theme::red : (lane == 0 ? theme::teal : theme::teal.brighter (0.25f)));
            g.fillRect (laneArea.getX() + (float) x, y0, 1.0f, juce::jmax (1.0f, y1 - y0));
            if (gap)
            {
                g.setColour (theme::amber);
                g.fillRect (laneArea.getX() + (float) x, laneArea.getBottom() - 3.0f * s, 1.0f, 3.0f * s);
            }
        }
    }

    // Text flags (never colour alone).
    juce::StringArray badges;
    if (snap.frozen) badges.add ("FROZEN");
    if (anyOver) badges.add ("OVER 0 dBFS IN VIEW");
    if (anyGap) badges.add ("ANALYSIS GAP MARKED");
    if (badges.size() > 0)
    {
        g.setFont (theme::ui (11.0f * s, true));
        g.setColour (anyOver ? theme::red : theme::amber);
        g.drawText (badges.joinIntoString (juce::String::fromUTF8 ("  \xc2\xb7  ")), bounds.reduced (14.0f * s, 10.0f * s).removeFromTop (16.0f * s).withTrimmedRight (60.0f * s),
                    juce::Justification::topRight);
    }
    if (! anyValid)
    {
        g.setColour (theme::inkFaint);
        g.setFont (theme::ui (13.0f * s));
        g.drawText ("No audio analysed yet. Play audio through this insert.", area, juce::Justification::centred);
    }
}

// ---------------------------------------------------------------------------
// Level meters: sample peak (ballistic bar + exact max) and RMS.
// ---------------------------------------------------------------------------
void LevelMeterView::paint (juce::Graphics& g)
{
    const float s = scale;
    auto bounds = getLocalBounds().toFloat();
    theme::drawPanel (g, bounds, juce::String::fromUTF8 ("Levels  \xc2\xb7  dBFS"), s);

    auto area = bounds.reduced (14.0f * s).withTrimmedTop (24.0f * s);
    auto readouts = area.removeFromBottom (92.0f * s);
    const int channels = juce::jmax (1, juce::jmin (snap.channels, 2));

    auto yFor = [&] (double db, juce::Rectangle<float> r) {
        const double t = (juce::jlimit (kBottomDb, kTopDb, db) - kBottomDb) / (kTopDb - kBottomDb);
        return r.getBottom() - (float) t * r.getHeight();
    };

    auto scaleArea = area.removeFromLeft (30.0f * s);
    const float colW = area.getWidth() / (float) channels;

    // Scale
    g.setFont (theme::numeric (9.5f * s));
    for (double db : { 6.0, 0.0, -6.0, -12.0, -18.0, -24.0, -36.0, -48.0, -60.0 })
    {
        const float y = yFor (db, area);
        g.setColour (juce::exactlyEqual (db, 0.0) ? theme::gridStrong : theme::grid);
        g.drawHorizontalLine ((int) y, area.getX(), area.getRight());
        g.setColour (juce::exactlyEqual (db, -18.0) ? theme::ink : theme::inkFaint);
        g.drawText (theme::formatDb (db, 0), scaleArea.withY (y - 6.0f * s).withHeight (12.0f * s), juce::Justification::centredRight);
    }

    for (int c = 0; c < channels; ++c)
    {
        auto col = area.withX (area.getX() + colW * (float) c).withWidth (colW).reduced (colW * 0.22f, 0);
        const auto& pk = snap.peak[(size_t) c];
        g.setColour (theme::background);
        g.fillRect (col);

        if (std::isfinite (pk.displayDb))
        {
            const float top = yFor (pk.displayDb, col), zero = yFor (0.0, col);
            g.setColour (theme::tealDeep);
            g.fillRect (col.withTop (juce::jmax (top, zero)));
            if (top < zero) { g.setColour (theme::red); g.fillRect (col.withTop (top).withBottom (zero)); }
        }
        if (snap.rms.valid && std::isfinite (snap.rms.dbfs[c]))
        {
            const float y = yFor (snap.rms.dbfs[c], col);
            g.setColour (theme::ink);
            g.fillRect (col.getX() - 3.0f * s, y - 1.0f * s, col.getWidth() + 6.0f * s, 2.0f * s);
        }
        if (pk.maxHold > 0.0f)
        {
            const float y = yFor (units::linearToDb (pk.maxHold), col);
            g.setColour (pk.overs > 0 ? theme::red : theme::amber);
            g.fillRect (col.getX(), y - 1.0f * s, col.getWidth(), 1.5f * s);
        }

        // Readouts
        auto r = readouts.withX (readouts.getX() + 30.0f * s + colW * (float) c).withWidth (colW).reduced (2.0f * s, 0);
        auto line = [&] (const juce::String& label, const juce::String& value, juce::Colour colour) {
            auto row = r.removeFromTop (17.0f * s);
            g.setColour (theme::inkFaint);
            g.setFont (theme::ui (9.5f * s, true));
            g.drawText (label, row.removeFromLeft (36.0f * s), juce::Justification::centredLeft);
            g.setColour (colour);
            g.setFont (theme::numeric (12.0f * s, true));
            g.drawText (value, row, juce::Justification::centredRight);
        };
        g.setColour (theme::inkDim);
        g.setFont (theme::ui (11.0f * s, true));
        g.drawText (channels == 1 ? "M" : (c == 0 ? "L" : "R"), r.removeFromTop (15.0f * s), juce::Justification::centred);
        line ("PEAK", theme::formatDb (pk.displayDb), theme::ink);
        line ("MAX", theme::formatDb (units::linearToDb (pk.maxHold)), pk.overs > 0 ? theme::red : theme::ink);
        line ("RMS", snap.rms.valid ? theme::formatDb (snap.rms.dbfs[c]) : juce::String ("--"), theme::ink);
        line ("OVERS", pk.overs > 0 ? juce::String ((juce::int64) pk.overs) + " OVER" : juce::String ("0"), pk.overs > 0 ? theme::red : theme::inkDim);
    }
}

// ---------------------------------------------------------------------------
// Correlation and mono fold-down.
// ---------------------------------------------------------------------------
void CorrelationView::paint (juce::Graphics& g)
{
    const float s = scale;
    auto bounds = getLocalBounds().toFloat();
    theme::drawPanel (g, bounds, juce::String::fromUTF8 ("Stereo correlation  \xc2\xb7  mono fold-down"), s);

    auto area = bounds.reduced (16.0f * s).withTrimmedTop (24.0f * s);
    const auto& c = snap.correlation;

    auto bar = area.removeFromTop (34.0f * s).reduced (0, 9.0f * s);
    g.setColour (theme::background);
    g.fillRoundedRectangle (bar, 3.0f * s);
    g.setFont (theme::numeric (9.5f * s));
    for (double v : { -1.0, -0.5, 0.0, 0.5, 1.0 })
    {
        const float x = bar.getX() + (float) ((v + 1.0) * 0.5) * bar.getWidth();
        g.setColour (juce::exactlyEqual (v, 0.0) ? theme::gridStrong : theme::grid);
        g.drawVerticalLine ((int) x, bar.getY() - 4.0f * s, bar.getBottom() + 4.0f * s);
        g.setColour (theme::inkFaint);
        g.drawText (v > 0 ? "+" + juce::String (v, 1) : (v < 0 ? juce::String::fromUTF8 ("\xe2\x88\x92") + juce::String (-v, 1) : juce::String ("0")),
                    juce::Rectangle<float> (x - 20.0f * s, bar.getBottom() + 3.0f * s, 40.0f * s, 12.0f * s), juce::Justification::centred);
    }

    juce::String headline, detail;
    juce::Colour headlineColour = theme::ink;
    switch (c.status)
    {
        case CorrelationStatus::valid:
        {
            const float x = bar.getX() + (float) ((c.correlation + 1.0) * 0.5) * bar.getWidth();
            const bool risk = c.correlation < 0.0;
            g.setColour (risk ? theme::amber : theme::teal);
            g.fillRoundedRectangle (x - 2.5f * s, bar.getY() - 5.0f * s, 5.0f * s, bar.getHeight() + 10.0f * s, 2.0f * s);
            headline = (c.correlation >= 0 ? "+" : juce::String::fromUTF8 ("\xe2\x88\x92")) + juce::String (std::abs (c.correlation), 2);
            if (risk) { headlineColour = theme::amber; detail = "Negative correlation: risk, not proof of a defect. Audition in mono."; }
            break;
        }
        case CorrelationStatus::silent:           headline = "Undefined"; detail = juce::String ("Silence (below ") + juce::String ((int) kSilenceFloorDbfs) + " dBFS)."; headlineColour = theme::inkDim; break;
        case CorrelationStatus::oneChannelSilent: headline = "Undefined"; detail = "One channel is silent."; headlineColour = theme::inkDim; break;
        case CorrelationStatus::monoInput:        headline = "Mono bus"; detail = "Correlation needs two channels."; headlineColour = theme::inkDim; break;
        case CorrelationStatus::noData:           headline = "No data"; headlineColour = theme::inkFaint; break;
    }

    area.removeFromTop (16.0f * s);
    auto row = area.removeFromTop (30.0f * s);
    g.setColour (headlineColour);
    g.setFont (theme::numeric (24.0f * s, true));
    g.drawText (headline, row.removeFromLeft (row.getWidth() * 0.45f), juce::Justification::centredLeft);

    const bool foldValid = c.status == CorrelationStatus::valid || c.status == CorrelationStatus::oneChannelSilent;
    g.setFont (theme::ui (10.0f * s, true));
    g.setColour (theme::inkFaint);
    auto fold = row.removeFromLeft (row.getWidth() * 0.5f);
    g.drawText ("MONO (L+R)/2", fold.removeFromTop (12.0f * s), juce::Justification::centredLeft);
    g.drawText ("SIDE SHARE", row.removeFromTop (12.0f * s), juce::Justification::centredLeft);
    g.setFont (theme::numeric (13.0f * s, true));
    g.setColour (theme::ink);
    g.drawText (foldValid ? theme::formatDb (c.monoFoldDownDb, 2) + " dB" : juce::String ("--"), fold, juce::Justification::centredLeft);
    g.drawText (foldValid ? juce::String (c.sideToTotal * 100.0, 1) + " %" : juce::String ("--"), row, juce::Justification::centredLeft);

    g.setFont (theme::ui (11.0f * s));
    g.setColour (headlineColour == theme::amber ? theme::amber : theme::inkDim);
    g.drawFittedText (detail, area.removeFromTop (30.0f * s).toNearestInt(), juce::Justification::topLeft, 2);

    g.setColour (theme::inkFaint);
    g.setFont (theme::ui (10.0f * s));
    g.drawText ("Broadband, " + juce::String (snap.rms.windowSeconds * 1000.0, 0) + " ms window" + (snap.rms.windowFull ? "" : " (filling)"),
                area.removeFromBottom (14.0f * s), juce::Justification::bottomLeft);
}
