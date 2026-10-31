#pragma once

// Two looks over the same layout and controls:
//   Cyber  - near-black glass, neon cyan (slow), hot magenta (fast), acid yellow (main), glow and scanlines;
//   Modern - light, flat and quiet: white cards, hairlines, graphite (main), blue (slow), coral (fast).
// Drawing comes from GoodLookinUI (knobs, neon keys, glow strokes, chamfers, scanlines).

#include <JuceHeader.h>
#include <goodlookinui/Design.h>
#include <GoodLookinUI.h>
#include <Retro.h>
#include <Switches.h>

namespace glui = goodlookinui;
namespace gj = goodlookinui::juce_adapter;

namespace theme
{
enum class Skin { cyber, modern };

struct LampPair { juce::Colour lit, dim; };

struct Look
{
    Skin skin;
    bool neon;                                  // glow, scanlines, seven-segment digits
    juce::Colour background, backgroundHi;
    juce::Colour panelTop, panelBottom, border;
    juce::Colour text, textDim;
    juce::Colour main, slow, fast;              // section accents
    LampPair lampLow, lampMid, lampHigh;        // level meter zones
    juce::Colour lampOff;                       // unlit lamp (modern); cyber dims the lit colour instead
    const char* knobStyle;                      // "" = the design file's style
};

inline const Look& look (Skin skin)
{
    static const Look cyber {
        Skin::cyber, true,
        juce::Colour (0xff05060a), juce::Colour (0xff0b1018),
        juce::Colour (0xff0a111c), juce::Colour (0xff04070c), juce::Colour (0xff19e6ff),
        juce::Colour (0xffe6f7ff), juce::Colour (0xff5d7380),
        juce::Colour (0xfff9f002), juce::Colour (0xff19e6ff), juce::Colour (0xffff2bd6),
        { juce::Colour (0xff19e6ff), juce::Colour (0xff0a2730) },
        { juce::Colour (0xfff9f002), juce::Colour (0xff353306) },
        { juce::Colour (0xffff2bd6), juce::Colour (0xff3d0f30) },
        juce::Colour (0xff0a2730), ""
    };
    static const Look modern {
        Skin::modern, false,
        juce::Colour (0xffeef0f3), juce::Colour (0xfff5f6f8),
        juce::Colour (0xffffffff), juce::Colour (0xffffffff), juce::Colour (0xffe1e4e9),
        juce::Colour (0xff1c1f26), juce::Colour (0xff6b7280),
        juce::Colour (0xff2b2f38), juce::Colour (0xff2f6bff), juce::Colour (0xffff5a36),
        { juce::Colour (0xff2f6bff), juce::Colour (0xffe6e9ee) },
        { juce::Colour (0xfff5a524), juce::Colour (0xffe6e9ee) },
        { juce::Colour (0xffe5484d), juce::Colour (0xffe6e9ee) },
        juce::Colour (0xffe6e9ee), "flat_Arc"
    };
    return skin == Skin::modern ? modern : cyber;
}

inline juce::Colour accentFor (const Look& l, const juce::String& group)
{
    return group.startsWith ("Slow") ? l.slow : group.startsWith ("Fast") ? l.fast : l.main;
}

inline juce::Font font (float size, bool bold = true)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain)).withExtraKerningFactor (0.06f);
}

inline juce::Font mono (float size)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), size, juce::Font::bold));
}

// Text; the cyber look adds a neon halo (one soft pass under the crisp text).
inline void label (juce::Graphics& g, const Look& l, const juce::String& s, juce::Rectangle<float> r, juce::Colour c,
                   juce::Font f, juce::Justification j = juce::Justification::centredLeft)
{
    g.setFont (f);
    if (l.neon)
    {
        g.setColour (c.withAlpha (0.25f));
        for (auto off : { juce::Point<float> (-0.8f, 0.0f), juce::Point<float> (0.8f, 0.0f), juce::Point<float> (0.0f, 0.8f) })
            g.drawText (s, r.translated (off.x, off.y), j, false);
    }
    g.setColour (c);
    g.drawText (s, r, j, false);
}

// The title: split-channel (glitch) offset on cyber, a plain wordmark on modern.
inline void title (juce::Graphics& g, const Look& l, juce::Rectangle<float> r)
{
    if (! l.neon)
    {
        g.setColour (l.text);
        g.setFont (juce::Font (juce::FontOptions (25.0f, juce::Font::bold)));
        g.drawText ("Dual Loudness", r, juce::Justification::centredLeft, false);
        return;
    }
    const auto f = font (27.0f).withExtraKerningFactor (0.12f);
    g.setFont (f);
    g.setColour (l.fast.withAlpha (0.75f));
    g.drawText ("DUAL//LOUDNESS", r.translated (-1.6f, 0.6f), juce::Justification::centredLeft, false);
    g.setColour (l.slow.withAlpha (0.75f));
    g.drawText ("DUAL//LOUDNESS", r.translated (1.6f, -0.6f), juce::Justification::centredLeft, false);
    label (g, l, "DUAL//LOUDNESS", r, l.main, f);
}

// Window backdrop: cyber = deep gradient, faint grid, scanlines; modern = flat light grey.
inline void backdrop (juce::Graphics& g, const Look& l, juce::Rectangle<float> r)
{
    if (! l.neon)
    {
        g.setColour (l.background);
        g.fillRect (r);
        return;
    }
    g.setGradientFill (juce::ColourGradient (l.backgroundHi, r.getCentreX(), r.getY(), l.background, r.getCentreX(), r.getBottom(), false));
    g.fillRect (r);
    g.setColour (l.slow.withAlpha (0.035f));
    for (float x = r.getX(); x < r.getRight(); x += 24.0f)
        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
    for (float y = r.getY(); y < r.getBottom(); y += 24.0f)
        g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
    gj::retro::scanlines (g, r, 0.0f, 0.10f);
}

// A white card with a hairline and a soft shadow (modern).
inline void card (juce::Graphics& g, const Look& l, juce::Rectangle<float> r, float radius = 10.0f)
{
    juce::Path shape;
    shape.addRoundedRectangle (r, radius);
    juce::DropShadow (juce::Colour (0x12000000), 10, { 0, 2 }).drawForPath (g, shape);   // follows the rounded corners
    g.setColour (l.panelTop);
    g.fillRoundedRectangle (r, radius);
    g.setColour (l.border);
    g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
}

// A section plate: cyber = dark glass with a chamfered neon edge; modern = a card with an accent bar.
inline void sectionPlate (juce::Graphics& g, const Look& l, juce::Rectangle<float> r, juce::Colour accent)
{
    if (! l.neon)
    {
        card (g, l, r);
        g.setColour (accent);
        g.fillRoundedRectangle (r.getX() + 16.0f, r.getY() + 12.0f, 3.0f, 14.0f, 1.5f);
        return;
    }
    auto path = gj::retro::chamfer (r.reduced (1.5f), 14.0f);
    g.setGradientFill (juce::ColourGradient (l.panelTop, 0, r.getY(), l.panelBottom, 0, r.getBottom(), false));
    g.fillPath (path);
    g.saveState();
    g.reduceClipRegion (path);
    gj::drawFinish (g, r, 5);   // faint grid with corner brackets
    g.restoreState();
    gj::retro::glowStroke (g, path, accent.withAlpha (0.85f), 1.2f, 0.6f);
}
} // namespace theme
