// Epsilon Cohesion — visual language (handoff §05).
// Graphite surfaces, restrained teal signal traces, amber = risk, red = confirmed
// overload. Severity is ALWAYS also stated in text, never by colour alone.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace theme
{
inline const juce::Colour background { 0xff0f1114 };
inline const juce::Colour panel      { 0xff171a1f };
inline const juce::Colour panelEdge  { 0xff262b32 };
inline const juce::Colour grid       { 0xff2c323a };
inline const juce::Colour gridStrong { 0xff3b434d };
inline const juce::Colour ink        { 0xffe9edf0 };
inline const juce::Colour inkDim     { 0xff98a2ac };
inline const juce::Colour inkFaint   { 0xff5f6973 };
inline const juce::Colour teal       { 0xff4fd1c5 };
inline const juce::Colour tealDeep   { 0xff2b8f88 };
inline const juce::Colour amber      { 0xffffb547 };
inline const juce::Colour red        { 0xffff5a52 };

inline juce::Font ui (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

inline juce::Font numeric (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), size,
                                          bold ? juce::Font::bold : juce::Font::plain));
}

// Typographic minus and -inf for level readouts.
inline juce::String formatDb (double db, int decimals = 1)
{
    if (! std::isfinite (db))
        return db < 0 ? juce::String::fromUTF8 ("\xe2\x88\x92\xe2\x88\x9e") : juce::String ("+inf");
    auto s = juce::String (std::abs (db), decimals);
    const bool roundsToZero = s.getDoubleValue() < 0.5 * std::pow (10.0, -decimals);
    if (db < 0 && ! roundsToZero) return juce::String::fromUTF8 ("\xe2\x88\x92") + s;
    return (db > 0 && ! roundsToZero ? "+" : "") + s;
}

inline void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title, float scale)
{
    g.setColour (panel);
    g.fillRoundedRectangle (r, 8.0f * scale);
    g.setColour (panelEdge);
    g.drawRoundedRectangle (r.reduced (0.5f), 8.0f * scale, 1.0f);
    g.setColour (inkDim);
    g.setFont (ui (11.5f * scale, true));
    g.drawText (title.toUpperCase(), r.reduced (14.0f * scale, 10.0f * scale).removeFromTop (16.0f * scale),
                juce::Justification::topLeft);
}
} // namespace theme
