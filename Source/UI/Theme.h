#pragma once

// Cyberpunk look: near-black glass, neon cyan (slow engine), hot magenta (fast engine), acid yellow (main).
// Drawing comes from GoodLookinUI (knobs, neon push keys, glow strokes, chamfers, scanlines).

#include <JuceHeader.h>
#include <goodlookinui/Design.h>
#include <GoodLookinUI.h>
#include <Retro.h>
#include <Switches.h>

namespace glui = goodlookinui;
namespace gj = goodlookinui::juce_adapter;

namespace theme
{
const juce::Colour background   { 0xff05060a };
const juce::Colour backgroundHi { 0xff0b1018 };
const juce::Colour panelTop     { 0xff0a111c };
const juce::Colour panelBottom  { 0xff04070c };
const juce::Colour text         { 0xffe6f7ff };
const juce::Colour textDim      { 0xff5d7380 };
const juce::Colour cyan         { 0xff19e6ff };
const juce::Colour magenta      { 0xffff2bd6 };
const juce::Colour yellow       { 0xfff9f002 };

// Lamp colours for the level meters (lit, unlit), after ArcVu's Ice theme pushed toward neon.
struct LampPair { juce::Colour lit, dim; };
const LampPair lampLow  { juce::Colour (0xff19e6ff), juce::Colour (0xff0a2730) };
const LampPair lampMid  { juce::Colour (0xfff9f002), juce::Colour (0xff353306) };
const LampPair lampHigh { juce::Colour (0xffff2bd6), juce::Colour (0xff3d0f30) };

inline juce::Colour accentFor (const juce::String& group)
{
    return group.startsWith ("Slow") ? cyan : group.startsWith ("Fast") ? magenta : yellow;
}

inline juce::Font font (float size, bool bold = true)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain)).withExtraKerningFactor (0.06f);
}

inline juce::Font mono (float size)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), size, juce::Font::bold));
}

// Text with a neon halo (one soft pass under the crisp text).
inline void neonText (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, juce::Colour c,
                      juce::Font f, juce::Justification j = juce::Justification::centredLeft)
{
    g.setFont (f);
    g.setColour (c.withAlpha (0.25f));
    for (auto off : { juce::Point<float> (-0.8f, 0.0f), juce::Point<float> (0.8f, 0.0f), juce::Point<float> (0.0f, 0.8f) })
        g.drawText (s, r.translated (off.x, off.y), j, false);
    g.setColour (c);
    g.drawText (s, r, j, false);
}

// The title with a split-channel (glitch) offset.
inline void glitchTitle (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, float size)
{
    const auto f = font (size).withExtraKerningFactor (0.12f);
    g.setFont (f);
    g.setColour (magenta.withAlpha (0.75f));
    g.drawText (s, r.translated (-1.6f, 0.6f), juce::Justification::centredLeft, false);
    g.setColour (cyan.withAlpha (0.75f));
    g.drawText (s, r.translated (1.6f, -0.6f), juce::Justification::centredLeft, false);
    neonText (g, s, r, yellow, f);
}

// Window backdrop: deep gradient, faint perspective grid, scanlines.
inline void backdrop (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setGradientFill (juce::ColourGradient (backgroundHi, r.getCentreX(), r.getY(), background, r.getCentreX(), r.getBottom(), false));
    g.fillRect (r);
    g.setColour (cyan.withAlpha (0.035f));
    for (float x = r.getX(); x < r.getRight(); x += 24.0f)
        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
    for (float y = r.getY(); y < r.getBottom(); y += 24.0f)
        g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
    gj::retro::scanlines (g, r, 0.0f, 0.10f);
}

// A section plate: dark glass with a chamfered neon edge in the section's colour.
inline void sectionPlate (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour accent)
{
    auto path = gj::retro::chamfer (r.reduced (1.5f), 14.0f);
    g.setGradientFill (juce::ColourGradient (panelTop, 0, r.getY(), panelBottom, 0, r.getBottom(), false));
    g.fillPath (path);
    g.saveState();
    g.reduceClipRegion (path);
    gj::drawFinish (g, r, 5);   // faint grid with corner brackets
    g.restoreState();
    gj::retro::glowStroke (g, path, accent.withAlpha (0.85f), 1.2f, 0.6f);
}
} // namespace theme
