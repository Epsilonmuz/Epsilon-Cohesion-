#include "Views.h"

using namespace cohesion;
namespace v = cohesion::verdict;

namespace
{
juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }
const juce::String dot = juce::String::fromUTF8 ("  \xc2\xb7  ");
const juce::String minus = juce::String::fromUTF8 ("\xe2\x88\x92");

juce::Colour levelColour (v::Level l)
{
    switch (l)
    {
        case v::Level::good:     return theme::teal;
        case v::Level::notice:   return theme::amber.withMultipliedSaturation (0.55f).brighter (0.2f);
        case v::Level::risk:     return theme::amber;
        case v::Level::overload: return theme::red;
        case v::Level::info:     return theme::ink;
        case v::Level::none:     break;
    }
    return theme::inkFaint;
}

// Shape carries the severity too (never colour alone):
// good = circle + tick, notice = circle + "!", risk = triangle + "!",
// overload = octagon + "!", info = three bars, none = dashed ring.
void drawLevelIcon (juce::Graphics& g, v::Level l, juce::Rectangle<float> r)
{
    const auto c = levelColour (l);
    const float w = r.getWidth(), stroke = juce::jmax (1.5f, w * 0.09f);
    g.setColour (c);
    auto bang = [&] {
        g.fillRect (r.getCentreX() - stroke * 0.5f, r.getY() + w * 0.30f, stroke, w * 0.32f);
        g.fillEllipse (r.getCentreX() - stroke * 0.6f, r.getY() + w * 0.70f, stroke * 1.2f, stroke * 1.2f);
    };
    switch (l)
    {
        case v::Level::good:
        {
            g.drawEllipse (r.reduced (stroke * 0.5f), stroke);
            juce::Path p;
            p.startNewSubPath (r.getX() + w * 0.28f, r.getY() + w * 0.52f);
            p.lineTo (r.getX() + w * 0.44f, r.getY() + w * 0.68f);
            p.lineTo (r.getX() + w * 0.73f, r.getY() + w * 0.34f);
            g.strokePath (p, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            break;
        }
        case v::Level::notice:
            g.drawEllipse (r.reduced (stroke * 0.5f), stroke);
            bang();
            break;
        case v::Level::risk:
        {
            juce::Path t;
            t.addTriangle (r.getCentreX(), r.getY() + stroke, r.getRight() - stroke * 0.5f, r.getBottom() - stroke * 0.5f,
                           r.getX() + stroke * 0.5f, r.getBottom() - stroke * 0.5f);
            g.strokePath (t, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            bang();
            break;
        }
        case v::Level::overload:
        {
            juce::Path o;
            const float cx = r.getCentreX(), cy = r.getCentreY(), rad = w * 0.5f - stroke * 0.5f;
            for (int i = 0; i < 8; ++i)
            {
                const float a = juce::MathConstants<float>::pi * (0.125f + (float) i * 0.25f);
                if (i == 0) o.startNewSubPath (cx + rad * std::cos (a), cy + rad * std::sin (a));
                else o.lineTo (cx + rad * std::cos (a), cy + rad * std::sin (a));
            }
            o.closeSubPath();
            g.fillPath (o);
            g.setColour (theme::background);
            g.fillRect (cx - stroke * 0.5f, r.getY() + w * 0.26f, stroke, w * 0.32f);
            g.fillEllipse (cx - stroke * 0.6f, r.getY() + w * 0.66f, stroke * 1.2f, stroke * 1.2f);
            break;
        }
        case v::Level::info:
            for (int i = 0; i < 3; ++i)
            {
                const float bh = w * (0.3f + 0.2f * (float) i);
                g.fillRoundedRectangle (r.getX() + w * (0.14f + 0.26f * (float) i), r.getBottom() - bh, w * 0.18f, bh, stroke * 0.4f);
            }
            break;
        case v::Level::none:
        {
            const float dash[] = { stroke * 1.4f, stroke * 1.4f };
            juce::Path e; e.addEllipse (r.reduced (stroke * 0.5f));
            juce::Path d; juce::PathStrokeType (stroke).createDashedStroke (d, e, dash, 2);
            g.fillPath (d);
            break;
        }
    }
}

juce::String signedFixed (double x, int decimals)
{
    const auto s = juce::String (std::abs (x), decimals);
    if (s.getDoubleValue() < 0.5 * std::pow (10.0, -decimals)) return s;
    return (x < 0 ? minus : juce::String ("+")) + s;
}
} // namespace

void SnapshotView::drawGuide (juce::Graphics& g, juce::Rectangle<float> bounds, const juce::String& text) const
{
    if (! guide) return;
    const float s = scale;
    auto band = bounds.reduced (8.0f * s).removeFromBottom (46.0f * s);
    g.setColour (juce::Colour (0xff232a33));
    g.fillRoundedRectangle (band, 6.0f * s);
    g.setColour (theme::teal.withAlpha (0.7f));
    g.drawRoundedRectangle (band, 6.0f * s, 1.0f);
    g.setColour (theme::ink);
    g.setFont (theme::ui (12.0f * s));
    g.drawFittedText (text, band.reduced (10.0f * s, 4.0f * s).toNearestInt(), juce::Justification::centredLeft, 2, 0.9f);
}

// ---------------------------------------------------------------------------
// Answer bar
// ---------------------------------------------------------------------------
void AnswerBar::paint (juce::Graphics& g)
{
    const float s = scale;
    auto bounds = getLocalBounds().toFloat();
    const float gap = 10.0f * s, cw = (bounds.getWidth() - 3.0f * gap) / 4.0f;

    const auto& pk = snap.peak;
    const auto& rms = snap.rms;
    const auto& cr = snap.correlation;
    const int nc = juce::jmax (1, juce::jmin (snap.channels, 2));
    float maxHold = 0.0f; std::uint64_t overs = 0;
    for (int c = 0; c < nc; ++c) { maxHold = juce::jmax (maxHold, pk[(size_t) c].maxHold); overs += pk[(size_t) c].overs; }
    const double maxDb = units::linearToDb (maxHold);

    struct Card { const char* question; v::Answer a; juce::String detail; const char* help; };
    const bool foldOk = cr.status == CorrelationStatus::valid || cr.status == CorrelationStatus::oneChannelSilent;
    const Card cards[4] = {
        { "Clipping?", v::clipping (overs, maxHold),
          maxHold > 0 ? "max " + theme::formatDb (maxDb) + " dBFS" + dot
                            + (overs > 0 ? juce::String ((juce::int64) overs) + " over" : "headroom " + theme::formatDb (-maxDb) + " dB")
                      : juce::String ("waiting for audio"),
          "Exact sample peak since reset. Over = a sample above 0 dBFS." },
        { "Punch", v::punch (rms),
          rms.crestValid ? "crest " + juce::String (rms.crestDb, 1) + " dB" + dot + "peak vs RMS" : juce::String ("--"),
          "Peak minus RMS over the RMS window. Higher = more transient life. Descriptive, not a grade." },
        { "Mono-safe?", v::mono (cr),
          cr.status == CorrelationStatus::valid
              ? "corr " + signedFixed (cr.correlation, 2) + dot + "mono " + theme::formatDb (cr.monoFoldDownDb, 1) + " dB"
              : (foldOk ? "mono " + theme::formatDb (cr.monoFoldDownDb, 1) + " dB" : juce::String ("--")),
          "Correlation + level lost when summed to mono. Amber means listen in mono, not that it is wrong." },
        { "Width", v::width (cr),
          foldOk ? "side " + juce::String (cr.sideToTotal * 100.0, 1) + " %" : juce::String ("--"),
          "Share of energy in the sides (L-R). Descriptive, not a grade." },
    };

    for (int i = 0; i < 4; ++i)
    {
        const auto& c = cards[i];
        auto r = juce::Rectangle<float> (bounds.getX() + (cw + gap) * (float) i, bounds.getY(), cw, bounds.getHeight());
        const auto col = levelColour (c.a.level);
        const bool alert = c.a.level == v::Level::risk || c.a.level == v::Level::overload;

        g.setColour (alert ? theme::panel.interpolatedWith (col, 0.10f) : theme::panel);
        g.fillRoundedRectangle (r, 10.0f * s);
        g.setColour (alert ? col : theme::panelEdge);
        g.drawRoundedRectangle (r.reduced (0.5f), 10.0f * s, alert ? 1.5f : 1.0f);

        auto inner = r.reduced (14.0f * s, 10.0f * s);
        g.setColour (theme::inkDim);
        g.setFont (theme::ui (12.5f * s, true));
        g.drawText (c.question, inner.removeFromTop (18.0f * s), juce::Justification::centredLeft);

        auto row = inner.removeFromTop (40.0f * s);
        drawLevelIcon (g, c.a.level, row.removeFromLeft (30.0f * s).withSizeKeepingCentre (26.0f * s, 26.0f * s));
        row.removeFromLeft (10.0f * s);
        g.setColour (col);
        g.setFont (theme::ui (24.0f * s, true));
        g.drawFittedText (u8 (c.a.word), row.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);

        g.setColour (theme::inkDim);
        g.setFont (theme::numeric (11.5f * s));
        g.drawFittedText (c.detail, inner.removeFromTop (18.0f * s).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);

        if (guide)
        {
            g.setColour (juce::Colour (0xff232a33));
            g.fillRoundedRectangle (r.reduced (2.0f), 9.0f * s);
            g.setColour (theme::ink);
            g.setFont (theme::ui (12.0f * s));
            g.drawFittedText (juce::String (c.question) + "\n" + c.help, r.reduced (12.0f * s, 8.0f * s).toNearestInt(),
                              juce::Justification::centredLeft, 4, 0.85f);
        }
    }
}

// ---------------------------------------------------------------------------
// Waveform + phase lane
// ---------------------------------------------------------------------------
void WaveformView::paint (juce::Graphics& g)
{
    const float s = scale;
    auto bounds = getLocalBounds().toFloat();
    theme::drawPanel (g, bounds, u8 ("Waveform  \xc2\xb7  phase lane"), s);

    auto area = bounds.reduced (14.0f * s).withTrimmedTop (22.0f * s).withTrimmedLeft (34.0f * s);
    auto lane = area.removeFromBottom (22.0f * s);
    area.removeFromBottom (8.0f * s);
    const int lanes = snap.channels >= 2 ? 2 : 1;
    const float laneH = area.getHeight() / (float) lanes;

    g.setFont (theme::numeric (10.5f * s));
    g.setColour (theme::inkDim);
    g.drawText (juce::String (snap.waveSpanSeconds, 1) + " s", bounds.reduced (14.0f * s, 10.0f * s).removeFromTop (16.0f * s),
                juce::Justification::topRight);

    const int px = juce::jmax (1, (int) area.getWidth());
    const auto n = juce::jlimit<size_t> (1, snap.wave.size(), snap.waveColumns);
    const auto* cols = snap.wave.data() + (snap.wave.size() - n);
    bool anyValid = false, anyOver = false, anyGap = false;
    // Phase-dip counting is debounced so pixel flicker is not reported as many dips:
    // a dip must span >= 1.5 % of the view; dips separated by < 1 % merge.
    int negativeRuns = 0;
    int runLength = 0, gapLength = 0;
    bool inRun = false, runCounted = false;

    for (int li = 0; li < lanes; ++li)
    {
        const auto laneArea = juce::Rectangle<float> (area.getX(), area.getY() + laneH * (float) li, area.getWidth(), laneH).reduced (0, 4.0f * s);
        const float mid = laneArea.getCentreY(), half = laneArea.getHeight() * 0.5f;
        g.setColour (theme::grid);
        for (float y : { -0.5f, 0.5f }) g.drawHorizontalLine ((int) (mid - y * half), laneArea.getX(), laneArea.getRight());
        g.setColour (theme::gridStrong);
        g.drawHorizontalLine ((int) mid, laneArea.getX(), laneArea.getRight());
        g.setColour (theme::inkDim);
        g.setFont (theme::ui (12.0f * s, true));
        g.drawText (lanes == 1 ? "M" : (li == 0 ? "L" : "R"), juce::Rectangle<float> (area.getX() - 30.0f * s, mid - 8.0f * s, 20.0f * s, 16.0f * s),
                    juce::Justification::centredRight);

        for (int x = 0; x < px; ++x)
        {
            const auto c0 = (size_t) x * n / (size_t) px, c1 = juce::jmax (c0 + 1, (size_t) (x + 1) * n / (size_t) px);
            float lo = 0, hi = 0;
            bool have = false, over = false, gap = false;
            for (auto c = c0; c < c1 && c < n; ++c)
            {
                const auto& col = cols[c];
                if (! col.valid) continue;
                gap = gap || col.gap;
                over = over || col.over[li];
                if (! have) { lo = col.minimum[li]; hi = col.maximum[li]; have = true; }
                else { lo = juce::jmin (lo, col.minimum[li]); hi = juce::jmax (hi, col.maximum[li]); }
            }
            if (! have) continue;
            anyValid = true; anyOver = anyOver || over; anyGap = anyGap || gap;
            const float y0 = mid - juce::jlimit (-1.0f, 1.0f, hi) * half, y1 = mid - juce::jlimit (-1.0f, 1.0f, lo) * half;
            g.setColour (over ? theme::red : (li == 0 ? theme::teal : theme::teal.brighter (0.25f)));
            g.fillRect (laneArea.getX() + (float) x, y0, 1.0f, juce::jmax (1.0f, y1 - y0));
            if (gap)
            {
                g.setColour (theme::amber);
                g.fillRect (laneArea.getX() + (float) x, laneArea.getBottom() - 3.0f * s, 1.0f, 3.0f * s);
            }
        }
    }

    // Phase lane: correlation of exactly the samples in each pixel's time span.
    g.setColour (theme::background);
    g.fillRoundedRectangle (lane, 3.0f * s);
    g.setColour (theme::inkDim);
    g.setFont (theme::ui (10.5f * s, true));
    g.drawText ("Phase", juce::Rectangle<float> (lane.getX() - 34.0f * s, lane.getY(), 30.0f * s, lane.getHeight()), juce::Justification::centredRight);
    if (lanes == 2)
    {
        for (int x = 0; x < px; ++x)
        {
            const auto c0 = (size_t) x * n / (size_t) px, c1 = juce::jmax (c0 + 1, (size_t) (x + 1) * n / (size_t) px);
            WaveColumn merged;
            for (auto c = c0; c < c1 && c < n; ++c)
            {
                const auto& col = cols[c];
                if (! col.valid) continue;
                merged.valid = true;
                merged.sumSq[0] += col.sumSq[0];
                merged.sumSq[1] += col.sumSq[1];
                merged.sumCross += col.sumCross;
                merged.paired += col.paired;
            }
            double r = 0.0;
            const bool defined = columnCorrelation (merged, r);
            const bool negative = defined && r < 0.0;
            {
                const int minRun = juce::jmax (3, px * 15 / 1000), maxGap = juce::jmax (2, px / 100);
                if (negative)
                {
                    if (! inRun) { inRun = true; runLength = 0; runCounted = false; }
                    runLength += 1 + (gapLength <= maxGap ? gapLength : 0);
                    gapLength = 0;
                    if (! runCounted && runLength >= minRun) { ++negativeRuns; runCounted = true; }
                }
                else if (inRun && ++gapLength > maxGap)
                {
                    inRun = false; gapLength = 0;
                }
            }
            if (! defined) continue;
            const float fx = lane.getX() + (float) x;
            if (r >= 0.3)      g.setColour (theme::teal.withAlpha (0.25f + 0.6f * (float) r));
            else if (r >= 0.0) g.setColour (theme::amber.withAlpha (0.35f));
            else               g.setColour (theme::amber);
            const float h = lane.getHeight() * (r >= 0.0 ? (0.35f + 0.65f * (float) r) : 1.0f);
            g.fillRect (fx, lane.getBottom() - h, 1.0f, h);
            if (negative) // tick above the lane: shape, not only colour
            {
                g.setColour (theme::amber);
                g.fillRect (fx, lane.getY() - 3.0f * s, 1.0f, 3.0f * s);
            }
        }
    }
    else
    {
        g.setColour (theme::inkFaint);
        g.drawText ("Mono track: no phase to compare", lane, juce::Justification::centred);
    }

    juce::StringArray badges;
    if (snap.frozen) badges.add ("FROZEN");
    if (anyOver) badges.add ("OVER 0 dBFS IN VIEW");
    if (negativeRuns > 0) badges.add (juce::String (negativeRuns) + (negativeRuns == 1 ? " PHASE DIP" : " PHASE DIPS"));
    if (anyGap) badges.add ("ANALYSIS GAP");
    if (badges.size() > 0)
    {
        g.setFont (theme::ui (11.0f * s, true));
        g.setColour (anyOver ? theme::red : theme::amber);
        g.drawText (badges.joinIntoString (dot), bounds.reduced (14.0f * s, 10.0f * s).removeFromTop (16.0f * s).withTrimmedRight (60.0f * s),
                    juce::Justification::topRight);
    }
    if (! anyValid)
    {
        g.setColour (theme::inkFaint);
        g.setFont (theme::ui (13.0f * s));
        g.drawText ("No audio analysed yet. Play audio through this insert.", area, juce::Justification::centred);
    }
    drawGuide (g, bounds, u8 ("Top: every sample peak over time (red = over 0 dBFS). Phase lane: tall teal = in phase, low amber = weak, "
                              "full amber with a tick = L and R working against each other at that moment."));
}

// ---------------------------------------------------------------------------
// Levels with punch bracket
// ---------------------------------------------------------------------------
void LevelMeterView::paint (juce::Graphics& g)
{
    const float s = scale;
    auto bounds = getLocalBounds().toFloat();
    theme::drawPanel (g, bounds, u8 ("Levels  \xc2\xb7  dBFS"), s);

    auto area = bounds.reduced (14.0f * s).withTrimmedTop (24.0f * s);
    auto readouts = area.removeFromBottom (92.0f * s);
    const int channels = juce::jmax (1, juce::jmin (snap.channels, 2));
    auto yFor = [&] (double db, juce::Rectangle<float> r) {
        const double t = (juce::jlimit (kBottomDb, kTopDb, db) - kBottomDb) / (kTopDb - kBottomDb);
        return r.getBottom() - (float) t * r.getHeight();
    };
    auto scaleArea = area.removeFromLeft (30.0f * s);
    const float colW = area.getWidth() / (float) channels;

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
        auto colArea = area.withX (area.getX() + colW * (float) c).withWidth (colW);
        auto col = colArea.withTrimmedLeft (colW * 0.14f).withWidth (colW * 0.40f);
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

            // Punch bracket: window peak down to RMS, labelled with its size in dB.
            if (snap.rms.windowPeak[c] > 0.0f)
            {
                const double peakDb = units::linearToDb (snap.rms.windowPeak[c]);
                const float yp = yFor (peakDb, col), bx = col.getRight() + 8.0f * s;
                g.setColour (theme::inkDim);
                g.drawLine (bx, yp, bx, y, 1.2f * s);
                g.drawLine (bx - 4.0f * s, yp, bx, yp, 1.2f * s);
                g.drawLine (bx - 4.0f * s, y, bx, y, 1.2f * s);
                g.setFont (theme::numeric (10.0f * s, true));
                g.setColour (theme::ink);
                g.drawText (juce::String (peakDb - snap.rms.dbfs[c], 1),
                            juce::Rectangle<float> (bx + 3.0f * s, (yp + y) * 0.5f - 7.0f * s, 36.0f * s, 14.0f * s), juce::Justification::centredLeft);
            }
        }
        if (pk.maxHold > 0.0f)
        {
            const float y = yFor (units::linearToDb (pk.maxHold), col);
            g.setColour (pk.overs > 0 ? theme::red : theme::amber);
            g.fillRect (col.getX(), y - 1.0f * s, col.getWidth(), 1.5f * s);
        }

        auto r = readouts.withX (readouts.getX() + 30.0f * s + colW * (float) c).withWidth (colW).reduced (2.0f * s, 0);
        auto line = [&] (const juce::String& label, const juce::String& value, juce::Colour colour) {
            auto row = r.removeFromTop (17.0f * s);
            g.setColour (theme::inkFaint);
            g.setFont (theme::ui (9.5f * s, true));
            g.drawText (label, row.removeFromLeft (38.0f * s), juce::Justification::centredLeft);
            g.setColour (colour);
            g.setFont (theme::numeric (12.0f * s, true));
            g.drawText (value, row.withTrimmedRight (6.0f * s), juce::Justification::centredRight);
        };
        g.setColour (theme::inkDim);
        g.setFont (theme::ui (11.0f * s, true));
        g.drawText (channels == 1 ? "M" : (c == 0 ? "L" : "R"), r.removeFromTop (15.0f * s), juce::Justification::centred);
        line ("PEAK", theme::formatDb (pk.displayDb), theme::ink);
        line ("MAX", theme::formatDb (units::linearToDb (pk.maxHold)), pk.overs > 0 ? theme::red : theme::ink);
        line ("RMS", snap.rms.valid ? theme::formatDb (snap.rms.dbfs[c]) : juce::String ("--"), theme::ink);
        line ("OVERS", pk.overs > 0 ? juce::String ((juce::int64) pk.overs) + " OVER" : juce::String ("0"), pk.overs > 0 ? theme::red : theme::inkDim);
    }
    drawGuide (g, bounds, u8 ("Bar = sample peak, white line = RMS, tick = max since reset. Bracket = punch: peak minus RMS, in dB."));
}

// ---------------------------------------------------------------------------
// Correlation
// ---------------------------------------------------------------------------
void CorrelationView::paint (juce::Graphics& g)
{
    const float s = scale;
    auto bounds = getLocalBounds().toFloat();
    theme::drawPanel (g, bounds, u8 ("Stereo correlation  \xc2\xb7  mono fold-down"), s);
    auto area = bounds.reduced (16.0f * s).withTrimmedTop (22.0f * s);
    const auto& c = snap.correlation;

    auto bar = area.removeFromTop (30.0f * s).reduced (0, 8.0f * s);
    g.setColour (theme::background);
    g.fillRoundedRectangle (bar, 3.0f * s);
    g.setColour (theme::amber.withAlpha (0.08f)); // below 0 is the risk zone
    g.fillRect (bar.withWidth (bar.getWidth() * 0.5f));
    g.setFont (theme::numeric (9.5f * s));
    for (double x : { -1.0, -0.5, 0.0, 0.5, 1.0 })
    {
        const float px = bar.getX() + (float) ((x + 1.0) * 0.5) * bar.getWidth();
        g.setColour (juce::exactlyEqual (x, 0.0) ? theme::gridStrong : theme::grid);
        g.drawVerticalLine ((int) px, bar.getY() - 4.0f * s, bar.getBottom() + 4.0f * s);
        g.setColour (theme::inkFaint);
        g.drawText (x > 0 ? "+" + juce::String (x, 1) : (x < 0 ? minus + juce::String (-x, 1) : juce::String ("0")),
                    juce::Rectangle<float> (px - 20.0f * s, bar.getBottom() + 3.0f * s, 40.0f * s, 12.0f * s), juce::Justification::centred);
    }

    juce::String headline, detail;
    juce::Colour headlineColour = theme::ink;
    switch (c.status)
    {
        case CorrelationStatus::valid:
        {
            const float px = bar.getX() + (float) ((c.correlation + 1.0) * 0.5) * bar.getWidth();
            const bool risk = c.correlation < 0.0;
            g.setColour (risk ? theme::amber : theme::teal);
            g.fillRoundedRectangle (px - 2.5f * s, bar.getY() - 5.0f * s, 5.0f * s, bar.getHeight() + 10.0f * s, 2.0f * s);
            headline = signedFixed (c.correlation, 2);
            if (risk) { headlineColour = theme::amber; detail = "Negative: risk, not proof of a defect. Listen in mono."; }
            break;
        }
        case CorrelationStatus::silent:           headline = "Undefined"; detail = "Silence (below " + minus + "90 dBFS)."; headlineColour = theme::inkDim; break;
        case CorrelationStatus::oneChannelSilent: headline = "Undefined"; detail = "One channel is silent."; headlineColour = theme::inkDim; break;
        case CorrelationStatus::monoInput:        headline = "Mono bus"; detail = "Correlation needs two channels."; headlineColour = theme::inkDim; break;
        case CorrelationStatus::noData:           headline = "No data"; headlineColour = theme::inkFaint; break;
    }

    area.removeFromTop (14.0f * s);
    auto row = area.removeFromTop (30.0f * s);
    g.setColour (headlineColour);
    g.setFont (theme::numeric (24.0f * s, true));
    g.drawText (headline, row.removeFromLeft (row.getWidth() * 0.42f), juce::Justification::centredLeft);
    const bool foldValid = c.status == CorrelationStatus::valid || c.status == CorrelationStatus::oneChannelSilent;
    auto fold = row.removeFromLeft (row.getWidth() * 0.5f);
    g.setFont (theme::ui (10.0f * s, true));
    g.setColour (theme::inkFaint);
    g.drawText ("MONO (L+R)/2", fold.removeFromTop (12.0f * s), juce::Justification::centredLeft);
    g.drawText ("SIDE SHARE", row.removeFromTop (12.0f * s), juce::Justification::centredLeft);
    g.setFont (theme::numeric (13.0f * s, true));
    g.setColour (theme::ink);
    g.drawText (foldValid ? theme::formatDb (c.monoFoldDownDb, 2) + " dB" : juce::String ("--"), fold, juce::Justification::centredLeft);
    g.drawText (foldValid ? juce::String (c.sideToTotal * 100.0, 1) + " %" : juce::String ("--"), row, juce::Justification::centredLeft);

    g.setFont (theme::ui (11.0f * s));
    g.setColour (headlineColour == theme::amber ? theme::amber : theme::inkDim);
    g.drawFittedText (detail, area.removeFromTop (20.0f * s).toNearestInt(), juce::Justification::topLeft, 1);
    g.setColour (theme::inkFaint);
    g.setFont (theme::ui (10.0f * s));
    g.drawText ("Broadband, " + juce::String (snap.rms.windowSeconds * 1000.0, 0) + " ms window" + (snap.rms.windowFull ? "" : " (filling)"),
                area.removeFromBottom (14.0f * s), juce::Justification::bottomLeft);
    drawGuide (g, bounds, u8 ("+1 = identical L/R (mono), 0 = unrelated (very wide), below 0 = L and R cancel. "
                              "Mono fold-down = level lost on a single speaker."));
}

// ---------------------------------------------------------------------------
// Stereo field
// ---------------------------------------------------------------------------
void StereoFieldView::paint (juce::Graphics& g)
{
    const float s = scale;
    auto bounds = getLocalBounds().toFloat();
    theme::drawPanel (g, bounds, "Stereo field", s);
    auto area = bounds.reduced (14.0f * s).withTrimmedTop (22.0f * s);
    const float k = juce::jmin (area.getWidth(), area.getHeight()) * 0.46f;
    const float cx = area.getCentreX(), cy = area.getCentreY();

    // Diamond = full scale. Vertical = mid (mono), horizontal = side (anti-phase).
    juce::Path diamond;
    diamond.startNewSubPath (cx, cy - k);
    diamond.lineTo (cx + k, cy);
    diamond.lineTo (cx, cy + k);
    diamond.lineTo (cx - k, cy);
    diamond.closeSubPath();
    g.setColour (theme::background);
    g.fillPath (diamond);
    g.setColour (theme::grid);
    g.strokePath (diamond, juce::PathStrokeType (1.0f));
    g.drawLine (cx, cy - k, cx, cy + k, 1.0f);
    g.drawLine (cx - k, cy, cx + k, cy, 1.0f);
    g.setColour (theme::inkFaint);
    g.setFont (theme::ui (10.0f * s, true));
    g.drawText ("M", juce::Rectangle<float> (cx - 10.0f * s, cy - k - 14.0f * s, 20.0f * s, 12.0f * s), juce::Justification::centred);
    g.drawText ("L", juce::Rectangle<float> (cx - k * 0.5f - 24.0f * s, cy - k * 0.5f - 14.0f * s, 14.0f * s, 12.0f * s), juce::Justification::centred);
    g.drawText ("R", juce::Rectangle<float> (cx + k * 0.5f + 10.0f * s, cy - k * 0.5f - 14.0f * s, 14.0f * s, 12.0f * s), juce::Justification::centred);

    const auto n = snap.fieldCount;
    if (n == 0 || snap.channels < 2)
    {
        g.drawText (snap.channels == 1 ? "Mono track" : "No data", area, juce::Justification::centredBottom);
    }
    else
    {
        const float dotSize = juce::jmax (1.5f, 1.6f * s);
        for (std::size_t i = 0; i < n; ++i)
        {
            const float l = snap.field[i][0], r = snap.field[i][1];
            const float x = juce::jlimit (-1.0f, 1.0f, (r - l) * 0.5f), y = juce::jlimit (-1.0f, 1.0f, (l + r) * 0.5f);
            const float age = (float) i / (float) n; // older points fade
            g.setColour (theme::teal.withAlpha (0.12f + 0.6f * age * age));
            g.fillRect (cx + x * k - dotSize * 0.5f, cy - y * k - dotSize * 0.5f, dotSize, dotSize);
        }
    }
    drawGuide (g, bounds, u8 ("Real samples, last ~0.7 s. Vertical line = mono, wide cloud = wide stereo, horizontal = anti-phase."));
}
