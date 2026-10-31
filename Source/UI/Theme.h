#pragma once

// Four looks over the same layout and controls, in three families:
//   neon     - Cyber: near-black glass, neon cyan (slow), hot magenta (fast), acid yellow (main), glow, scanlines;
//   flat     - Modern (light) and Dark (dark grey): cards, hairlines, flat_Arc knobs, segmented controls;
//   terminal - Matrix: phosphor green on black, digital rain, monospace, bracketed terminal frames, dot lamps.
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
// Index order is the saved value (sessions and the machine default): append, never reorder.
enum class Skin { cyber = 0, modern = 1, dark = 2, matrix = 3 };
inline constexpr int numSkins = 4;
inline const char* skinNames[] = { "CYBER", "MODERN", "DARK", "MATRIX" };

enum class Family { neon, flat, terminal };

struct LampPair { juce::Colour lit, dim; };

struct Look
{
    Skin skin;
    Family family;
    juce::Colour background, backgroundHi;
    juce::Colour panelTop, panelBottom, border, shadow;
    juce::Colour controlBg, trackOff;           // segmented control / switch backgrounds (flat)
    juce::Colour text, textDim;
    juce::Colour main, slow, fast;              // section accents
    LampPair lampLow, lampMid, lampHigh;        // level meter zones
    juce::Colour lampOff;                       // unlit lamp (flat); neon and terminal dim the lit colour
    const char* knobStyle;                      // "" = the design file's style

    bool glow() const { return family != Family::flat; }
    bool terminal() const { return family == Family::terminal; }
    bool neon() const { return family == Family::neon; }
    bool flat() const { return family == Family::flat; }
};

inline const Look& look (Skin skin)
{
    static const Look cyber {
        Skin::cyber, Family::neon,
        juce::Colour (0xff05060a), juce::Colour (0xff0b1018),
        juce::Colour (0xff0a111c), juce::Colour (0xff04070c), juce::Colour (0xff19e6ff), juce::Colour (0x00000000),
        juce::Colour (0xff020407), juce::Colour (0xff0a2730),
        juce::Colour (0xffe6f7ff), juce::Colour (0xff5d7380),
        juce::Colour (0xfff9f002), juce::Colour (0xff19e6ff), juce::Colour (0xffff2bd6),
        { juce::Colour (0xff19e6ff), juce::Colour (0xff0a2730) },
        { juce::Colour (0xfff9f002), juce::Colour (0xff353306) },
        { juce::Colour (0xffff2bd6), juce::Colour (0xff3d0f30) },
        juce::Colour (0xff0a2730), ""
    };
    static const Look modern {
        Skin::modern, Family::flat,
        juce::Colour (0xffeef0f3), juce::Colour (0xfff5f6f8),
        juce::Colour (0xffffffff), juce::Colour (0xffffffff), juce::Colour (0xffe1e4e9), juce::Colour (0x12000000),
        juce::Colour (0xfff1f3f6), juce::Colour (0xffd5d9e0),
        juce::Colour (0xff1c1f26), juce::Colour (0xff6b7280),
        juce::Colour (0xff2b2f38), juce::Colour (0xff2f6bff), juce::Colour (0xffff5a36),
        { juce::Colour (0xff2f6bff), juce::Colour (0xffe6e9ee) },
        { juce::Colour (0xfff5a524), juce::Colour (0xffe6e9ee) },
        { juce::Colour (0xffe5484d), juce::Colour (0xffe6e9ee) },
        juce::Colour (0xffe6e9ee), "flat_Arc"
    };
    static const Look dark {
        Skin::dark, Family::flat,
        juce::Colour (0xff1b1d21), juce::Colour (0xff1f2125),
        juce::Colour (0xff26292e), juce::Colour (0xff26292e), juce::Colour (0xff353941), juce::Colour (0x55000000),
        juce::Colour (0xff1e2024), juce::Colour (0xff474c55),
        juce::Colour (0xffe9ebee), juce::Colour (0xff9aa1ab),
        juce::Colour (0xffd5d9df), juce::Colour (0xff4d8dff), juce::Colour (0xffff6b4a),
        { juce::Colour (0xff4d8dff), juce::Colour (0xff383c44) },
        { juce::Colour (0xfff5b13d), juce::Colour (0xff383c44) },
        { juce::Colour (0xffef5a5f), juce::Colour (0xff383c44) },
        juce::Colour (0xff383c44), "flat_Arc"
    };
    static const Look matrix {
        Skin::matrix, Family::terminal,
        juce::Colour (0xff010603), juce::Colour (0xff021008),
        juce::Colour (0xff010a04), juce::Colour (0xff000502), juce::Colour (0xff00ff41), juce::Colour (0x00000000),
        juce::Colour (0xff000000), juce::Colour (0xff06301a),
        juce::Colour (0xffc8ffd4), juce::Colour (0xff2f8a4a),
        juce::Colour (0xffc8ffd4), juce::Colour (0xff00ff41), juce::Colour (0xffb4ff00),
        { juce::Colour (0xff00ff41), juce::Colour (0xff06301a) },
        { juce::Colour (0xffb4ff00), juce::Colour (0xff253306) },
        { juce::Colour (0xffeaffef), juce::Colour (0xff1c3324) },
        juce::Colour (0xff06301a), "flat_Led"
    };
    switch (skin)
    {
        case Skin::modern: return modern;
        case Skin::dark:   return dark;
        case Skin::matrix: return matrix;
        case Skin::cyber:
        default:           return cyber;
    }
}

inline juce::Colour accentFor (const Look& l, const juce::String& group)
{
    return group.startsWith ("Slow") ? l.slow : group.startsWith ("Fast") ? l.fast : l.main;
}

// Readable text on an accent fill.
inline juce::Colour onAccent (juce::Colour accent)
{
    return accent.getPerceivedBrightness() > 0.6f ? juce::Colour (0xff111316) : juce::Colours::white;
}

inline juce::Font font (float size, bool bold = true)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain)).withExtraKerningFactor (0.06f);
}

inline juce::Font mono (float size, bool bold = true)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), size, bold ? juce::Font::bold : juce::Font::plain));
}

// The look's label font: monospace on the terminal look.
inline juce::Font uiFont (const Look& l, float size, bool bold = true)
{
    return l.terminal() ? mono (size, bold) : font (size, bold);
}

// Text; glowing looks add a soft halo under the crisp text.
inline void label (juce::Graphics& g, const Look& l, const juce::String& s, juce::Rectangle<float> r, juce::Colour c,
                   juce::Font f, juce::Justification j = juce::Justification::centredLeft)
{
    g.setFont (f);
    if (l.glow())
    {
        g.setColour (c.withAlpha (0.25f));
        for (auto off : { juce::Point<float> (-0.8f, 0.0f), juce::Point<float> (0.8f, 0.0f), juce::Point<float> (0.0f, 0.8f) })
            g.drawText (s, r.translated (off.x, off.y), j, false);
    }
    g.setColour (c);
    g.drawText (s, r, j, false);
}

// The title: glitch offset (cyber), a plain wordmark (flat), a prompt with a cursor block (terminal).
inline void title (juce::Graphics& g, const Look& l, juce::Rectangle<float> r)
{
    switch (l.family)
    {
        case Family::flat:
            g.setColour (l.text);
            g.setFont (juce::Font (juce::FontOptions (25.0f, juce::Font::bold)));
            g.drawText ("Dual Loudness", r, juce::Justification::centredLeft, false);
            return;
        case Family::terminal:
            label (g, l, juce::String (juce::CharPointer_UTF8 ("> DUAL_LOUDNESS\xe2\x96\x88")), r, l.slow, mono (22.0f));   // block cursor
            return;
        case Family::neon:
        default:
        {
            const auto f = font (27.0f).withExtraKerningFactor (0.12f);
            g.setFont (f);
            g.setColour (l.fast.withAlpha (0.75f));
            g.drawText ("DUAL//LOUDNESS", r.translated (-1.6f, 0.6f), juce::Justification::centredLeft, false);
            g.setColour (l.slow.withAlpha (0.75f));
            g.drawText ("DUAL//LOUDNESS", r.translated (1.6f, -0.6f), juce::Justification::centredLeft, false);
            label (g, l, "DUAL//LOUDNESS", r, l.main, f);
        }
    }
}

inline juce::String subtitle (const Look& l)
{
    switch (l.family)
    {
        case Family::flat:     return "Dual-engine compressor";
        case Family::terminal: return "// dual-engine compressor";
        case Family::neon:
        default:               return "DUAL-ENGINE COMPRESSOR";
    }
}

// "Digital rain": columns of glyphs fading down the screen (deterministic, so it caches).
inline void rain (juce::Graphics& g, const Look& l, juce::Rectangle<float> r)
{
    juce::Random rng (0x5eed);
    const juce::String glyphs ("0123456789ABCDEF<>/\\=+*:");
    g.setFont (mono (11.0f, false));
    for (float x = r.getX() + 4.0f; x < r.getRight(); x += 14.0f)
    {
        const float head = r.getY() + rng.nextFloat() * r.getHeight();
        const int length = 6 + rng.nextInt (18);
        for (int k = 0; k < length; ++k)
        {
            const float y = head - (float) k * 13.0f;
            if (y < r.getY() - 12.0f)
                break;
            const float fade = 1.0f - (float) k / (float) length;
            g.setColour ((k == 0 ? l.lampHigh.lit : l.slow).withAlpha (0.10f * fade + (k == 0 ? 0.08f : 0.0f)));
            g.drawText (juce::String::charToString (glyphs[rng.nextInt (glyphs.length())]), juce::Rectangle<float> (x, y, 12.0f, 13.0f),
                        juce::Justification::centred, false);
        }
    }
}

// Window backdrop.
inline void backdrop (juce::Graphics& g, const Look& l, juce::Rectangle<float> r)
{
    switch (l.family)
    {
        case Family::flat:
            g.setColour (l.background);
            g.fillRect (r);
            return;
        case Family::terminal:
            g.setGradientFill (juce::ColourGradient (l.backgroundHi, r.getCentreX(), r.getCentreY(), l.background, r.getX(), r.getY(), true));
            g.fillRect (r);
            rain (g, l, r);
            gj::retro::scanlines (g, r, 0.0f, 0.16f);
            return;
        case Family::neon:
        default:
            g.setGradientFill (juce::ColourGradient (l.backgroundHi, r.getCentreX(), r.getY(), l.background, r.getCentreX(), r.getBottom(), false));
            g.fillRect (r);
            g.setColour (l.slow.withAlpha (0.035f));
            for (float x = r.getX(); x < r.getRight(); x += 24.0f)
                g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
            for (float y = r.getY(); y < r.getBottom(); y += 24.0f)
                g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
            gj::retro::scanlines (g, r, 0.0f, 0.10f);
    }
}

// A card with a hairline and a soft shadow that follows the rounded corners (flat looks).
inline void card (juce::Graphics& g, const Look& l, juce::Rectangle<float> r, float radius = 10.0f)
{
    juce::Path shape;
    shape.addRoundedRectangle (r, radius);
    juce::DropShadow (l.shadow, 10, { 0, 2 }).drawForPath (g, shape);
    g.setColour (l.panelTop);
    g.fillRoundedRectangle (r, radius);
    g.setColour (l.border);
    g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
}

// A terminal frame: black panel, thin phosphor border with corner ticks; `tab` breaks the top edge.
inline void terminalFrame (juce::Graphics& g, const Look& l, juce::Rectangle<float> r, juce::Colour accent, const juce::String& tab = {})
{
    g.setColour (l.panelBottom.withAlpha (0.92f));
    g.fillRect (r);
    g.setColour (accent.withAlpha (0.45f));
    g.drawRect (r, 1.0f);
    g.setColour (accent);
    const float t = 12.0f;
    for (auto c : { r.getTopLeft(), r.getTopRight(), r.getBottomLeft(), r.getBottomRight() })
    {
        const float sx = juce::approximatelyEqual (c.x, r.getX()) ? 1.0f : -1.0f;
        const float sy = juce::approximatelyEqual (c.y, r.getY()) ? 1.0f : -1.0f;
        g.drawLine (c.x, c.y, c.x + sx * t, c.y, 2.0f);
        g.drawLine (c.x, c.y, c.x, c.y + sy * t, 2.0f);
    }
    if (tab.isNotEmpty())
    {
        const auto f = mono (12.0f);
        const float w = (float) juce::GlyphArrangement::getStringWidthInt (f, tab) + 16.0f;
        auto tr = juce::Rectangle<float> (r.getX() + 18.0f, r.getY() - 8.0f, w, 16.0f);
        g.setColour (l.background);
        g.fillRect (tr);
        label (g, l, tab, tr, accent, f, juce::Justification::centred);
    }
}

// A section plate in the look's family; the terminal frame carries `tab` in its top edge.
inline void sectionPlate (juce::Graphics& g, const Look& l, juce::Rectangle<float> r, juce::Colour accent, const juce::String& tab = {})
{
    switch (l.family)
    {
        case Family::flat:
            card (g, l, r);
            g.setColour (accent);
            g.fillRoundedRectangle (r.getX() + 16.0f, r.getY() + 12.0f, 3.0f, 14.0f, 1.5f);
            return;
        case Family::terminal:
            terminalFrame (g, l, r.reduced (1.0f), accent, tab);
            return;
        case Family::neon:
        default:
        {
            auto path = gj::retro::chamfer (r.reduced (1.5f), 14.0f);
            g.setGradientFill (juce::ColourGradient (l.panelTop, 0, r.getY(), l.panelBottom, 0, r.getBottom(), false));
            g.fillPath (path);
            g.saveState();
            g.reduceClipRegion (path);
            gj::drawFinish (g, r, 5);   // faint grid with corner brackets
            g.restoreState();
            gj::retro::glowStroke (g, path, accent.withAlpha (0.85f), 1.2f, 0.6f);
        }
    }
}
} // namespace theme
