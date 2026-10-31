#pragma once

// ArcVu's arc lamp meter, ported from ArcVu dsp/src/lib.rs (`well`, `plate`, `lamp`, `seven_segment`;
// MIT, same author): 40 lamps on a shallow arc, lit/unlit colour pairs with a halo behind lit lamps, a thin
// peak lamp, scale captions, and seven-segment digits with ghost segments. Two concentric rows share one well
// (L/R, or the slow/fast gain reduction). Flat looks draw the same meter without a halo on light or dark glass
// with plain numbers; the terminal look draws it as a dot matrix with monospace numbers.

#include "Theme.h"

class ArcWell : public juce::Component
{
public:
    struct Row
    {
        juce::String name;
        float level = -200.0f;   // dB on the well's scale; below the floor = dark
        float peak = -200.0f;    // dB of the peak lamp; below the floor = none
        float number = -200.0f;  // the digits under the arc
        juce::Colour colour;     // single colour (gain reduction); transparent = level zones
    };

    // lo/hi: scale ends in dB. fromRight: lamps light from the right end (gain reduction).
    // captionsDb: the scale values printed above the arc (ArcVu prints every third lamp; at this size round
    // values at their exact positions read better).
    ArcWell (juce::String title, float lo, float hi, bool fromRight, juce::String digitsLabel, std::vector<float> captionsDb)
        : name (std::move (title)), scaleLo (lo), scaleHi (hi), reversed (fromRight), label (std::move (digitsLabel)),
          captionValues (std::move (captionsDb))
    {
        setOpaque (true);
    }

    std::array<Row, 2> rows;

    void setLook (const theme::Look& l)
    {
        look = &l;
        cache = {};
        repaint();
    }

    // Repaint only when something the well shows has changed (lamp counts, peak lamps, digits).
    void refresh()
    {
        std::array<int, 6> now {};
        for (int k = 0; k < 2; ++k)
        {
            now[(size_t) (3 * k)] = litEnd (rows[(size_t) k].level);
            now[(size_t) (3 * k + 1)] = litEnd (rows[(size_t) k].peak);
            now[(size_t) (3 * k + 2)] = rows[(size_t) k].number < -99.0f ? -10000 : juce::roundToInt (rows[(size_t) k].number * 10.0f);
        }
        if (now != shown)
        {
            shown = now;
            repaint();
        }
    }

    void resized() override { cache = {}; }

    // The static layer (backdrop, plate, ribbon, unlit lamps, captions, labels) is drawn once into an image at
    // the display's pixel density; each frame adds only the lit lamps, the peak lamps and the digits.
    void paint (juce::Graphics& g) override
    {
        const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
        if (cache.isNull() || ! juce::approximatelyEqual (cacheScale, scale))
        {
            cache = juce::Image (juce::Image::ARGB, juce::jmax (1, juce::roundToInt ((float) getWidth() * scale)),
                                 juce::jmax (1, juce::roundToInt ((float) getHeight() * scale)), true);
            juce::Graphics cg (cache);
            cg.addTransform (juce::AffineTransform::scale (scale));
            paintStatic (cg);
            cacheScale = scale;
        }
        g.drawImageTransformed (cache, juce::AffineTransform::scale (1.0f / scale));

        const auto geo = geometry();
        for (int k = 0; k < 2; ++k)
        {
            const auto& row = rows[(size_t) k];
            const auto band = geo.band (k);
            const int end = litEnd (row.level);
            for (int i = 0; i < 40 && end >= 0; ++i)
            {
                if (! (reversed ? i >= 39 - end : i <= end))
                    continue;
                const auto colour = lampColour (row, i, true);
                const auto dir = geo.dir ((float) i);
                if (look->glow())
                    lampShape (g, geo.centre, dir, band.r0 - 4.0f, band.r1 + 4.0f, band.width * 1.5f, colour.withAlpha (0.22f));
                lampShape (g, geo.centre, dir, band.r0, band.r1, band.width, colour);
            }
            const int peak = litEnd (row.peak);
            if (peak >= 0)
                lamp (g, geo.centre, geo.dir ((float) (reversed ? 39 - peak : peak)), band.r0 - 2.0f, band.r1 + 2.0f,
                      band.width * 0.3f, look->glow() ? juce::Colours::white : look->text);
        }

        for (int k = 0; k < 2; ++k)
        {
            const auto c = digitCell (k);
            const auto& row = rows[(size_t) k];
            const auto lit = row.colour.isTransparent() ? look->slow : row.colour;
            const float number = std::abs (row.number) < 0.05f ? 0.0f : row.number;   // no "-0.0"
            if (look->neon())
            {
                digitalValue (g, { c.getX() + 8.0f, c.getY() + 2.0f }, 18.0f, number, 5, lit);
            }
            else if (look->terminal())
            {
                theme::label (g, *look, number < -99.0f ? juce::String ("--.-") : juce::String (number, 1), c.withTrimmedLeft (8.0f),
                              lit, theme::mono (18.0f));
            }
            else
            {
                g.setColour (look->text);
                g.setFont (juce::Font (juce::FontOptions (19.0f, juce::Font::bold)));
                g.drawText (number < -99.0f ? juce::String ("--") : juce::String (number, 1), c.withTrimmedLeft (8.0f),
                            juce::Justification::centredLeft, false);
            }
        }
    }

    // ArcVu's seven-segment cell and digit string (right-aligned, one decimal, "--.-" when silent).
    static float sevenSegment (juce::Graphics& g, float x, float y, float h, juce::juce_wchar ch, juce::Colour lit)
    {
        const float t = juce::jmax (1.4f, h * 0.14f), w = h * 0.58f;
        if (ch == '.')
        {
            g.setColour (lit);
            g.fillRect (x + t * 0.4f, y + h - t * 1.3f, t * 1.3f, t * 1.3f);
            return t * 2.4f;
        }
        int mask = 0;
        switch (ch)
        {
            case '0': mask = 0b0111111; break; case '1': mask = 0b0000110; break; case '2': mask = 0b1011011; break;
            case '3': mask = 0b1001111; break; case '4': mask = 0b1100110; break; case '5': mask = 0b1101101; break;
            case '6': mask = 0b1111101; break; case '7': mask = 0b0000111; break; case '8': mask = 0b1111111; break;
            case '9': mask = 0b1101111; break; case '-': mask = 0b1000000; break; default: break;
        }
        const juce::Rectangle<float> seg[] = {
            { x + t, y, w - 2 * t, t },
            { x + w - t, y + t, t, h * 0.5f - 1.5f * t },
            { x + w - t, y + h * 0.5f + 0.5f * t, t, h * 0.5f - 1.5f * t },
            { x + t, y + h - t, w - 2 * t, t },
            { x, y + h * 0.5f + 0.5f * t, t, h * 0.5f - 1.5f * t },
            { x, y + t, t, h * 0.5f - 1.5f * t },
            { x + t, y + h * 0.5f - 0.5f * t, w - 2 * t, t },
        };
        for (int i = 0; i < 7; ++i)
        {
            if (mask & (1 << i))
            {
                g.setColour (lit.withAlpha (0.19f));
                g.fillRect (seg[i].expanded (1.2f));
                g.setColour (lit);
            }
            else
            {
                g.setColour (lit.withAlpha (0.13f));
            }
            g.fillRect (seg[i]);
        }
        return w + t * 1.2f;
    }

    static void digitalValue (juce::Graphics& g, juce::Point<float> at, float h, float db, int chars, juce::Colour lit)
    {
        juce::String text = db < -99.0f ? juce::String::repeatedString ("-", juce::jmax (0, chars - 2)) + ".-"
                                        : juce::String (juce::jmin (db, 99.9f), 1).paddedLeft (' ', chars);
        const float cell = h * 0.58f + h * 0.14f * 1.2f;
        float x = at.x;
        for (auto ch : text)
        {
            if (ch == '.') x += sevenSegment (g, x, at.y, h, ch, lit);
            else { sevenSegment (g, x, at.y, h, ch, lit); x += cell; }
        }
    }

private:
    // Arc geometry exactly as ArcVu: a 36 px sagitta across the well, lamps hanging from the arc.
    struct Geometry
    {
        juce::Point<float> centre;
        float radius = 1.0f, half = 0.0f, step = 0.0f;
        struct Band { float r0, r1, width; };
        Band band (int k) const
        {
            const float r0 = k == 0 ? radius - 36.0f : radius - 58.0f, r1 = k == 0 ? radius - 18.0f : radius - 40.0f;
            return { r0, r1, step * r1 * 0.72f };
        }
        juce::Point<float> dir (float lampIndex) const
        {
            const float a = -half + step * lampIndex;
            return { std::sin (a), -std::cos (a) };
        }
    };

    Geometry geometry() const
    {
        const auto r = getLocalBounds().toFloat();
        Geometry geo;
        const float halfW = (r.getWidth() - 28.0f - 2.0f * rowNameMargin) * 0.5f, sagitta = 36.0f;
        geo.radius = (halfW * halfW + sagitta * sagitta) / (2.0f * sagitta);
        geo.half = std::asin (halfW / geo.radius);
        geo.centre = { r.getCentreX(), r.getY() + 46.0f + geo.radius };
        geo.step = 2.0f * geo.half / 39.0f;
        return geo;
    }

    juce::Rectangle<float> digitCell (int k) const
    {
        auto digits = getLocalBounds().toFloat().reduced (16.0f, 0.0f).removeFromBottom (36.0f).withTrimmedBottom (10.0f);
        const float cell = digits.getWidth() / 2.0f;
        auto c = juce::Rectangle<float> (digits.getX() + (float) k * cell, digits.getY(), cell, digits.getHeight());
        return c.withTrimmedLeft (cell * 0.42f);
    }

    void paintStatic (juce::Graphics& g) const
    {
        const auto& l = *look;
        auto r = getLocalBounds().toFloat();
        theme::backdrop (g, l, r);
        plate (g, r);
        const auto title = l.terminal() ? "[ " + name + " ]"
                         : l.neon() ? name : name.toLowerCase().replaceSection (0, 1, name.substring (0, 1));
        theme::label (g, l, title, { r.getX() + 16, r.getY() + 8, r.getWidth() - 32, 20 }, l.terminal() ? l.slow : l.text,
                      theme::uiFont (l, l.neon() ? 15.0f : 14.0f));

        const auto geo = geometry();
        if (l.neon())
        {
            juce::Path ribbon;   // dark ribbon behind both rows
            for (int i = 0; i < 16; ++i)
            {
                const float a = -geo.half - 0.01f + (2.0f * geo.half + 0.02f) * (float) i / 15.0f;
                const auto p = geo.centre + juce::Point<float> (std::sin (a), -std::cos (a)) * (geo.radius + 8.0f);
                i == 0 ? ribbon.startNewSubPath (p) : ribbon.lineTo (p);
            }
            for (int i = 15; i >= 0; --i)
            {
                const float a = -geo.half - 0.01f + (2.0f * geo.half + 0.02f) * (float) i / 15.0f;
                ribbon.lineTo (geo.centre + juce::Point<float> (std::sin (a), -std::cos (a)) * (geo.radius - 66.0f));
            }
            ribbon.closeSubPath();
            g.setColour (juce::Colour (0xff04080b));
            g.fillPath (ribbon);
        }

        for (int k = 0; k < 2; ++k)
        {
            const auto& row = rows[(size_t) k];
            const auto band = geo.band (k);
            for (int i = 0; i < 40; ++i)
                lampShape (g, geo.centre, geo.dir ((float) i), band.r0, band.r1, band.width, lampColour (row, i, false));

            // row name in the margin, right-aligned against the row's left end (never on the lamps)
            const auto end = geo.centre + geo.dir (0.0f) * ((band.r0 + band.r1) * 0.5f);
            const float right = end.x - 6.0f, left = juce::jmax (r.getX() + 8.0f, right - 40.0f);
            g.setColour (row.colour.isTransparent() ? l.textDim : row.colour.withAlpha (0.9f));
            g.setFont (theme::uiFont (l, 9.0f));
            g.drawText (row.name, juce::Rectangle<float> (left, end.y - 6.0f, right - left, 12.0f), juce::Justification::centredRight, false);

            const auto c = digitCell (k);
            g.setColour (l.textDim);
            g.setFont (theme::uiFont (l, 9.0f));
            g.drawText (row.name + " " + label, juce::Rectangle<float> (c.getX() - 120.0f, c.getY(), 112.0f, c.getHeight()),
                        juce::Justification::centredRight, false);
        }

        // scale captions at their exact positions, with a tick
        for (float db : captionValues)
        {
            const auto dir = geo.dir (lampPosition (db));
            g.setColour (l.text.withAlpha (0.35f));
            g.drawLine ({ geo.centre + dir * (geo.radius - 15.0f), geo.centre + dir * (geo.radius - 11.0f) }, 1.0f);
            g.setColour (l.neon() ? l.text.withAlpha (0.85f) : l.textDim);
            g.setFont (theme::uiFont (l, 10.0f, false));
            const auto text = std::abs (db) < 0.05f ? juce::String ("0") : (db > 0.0f ? "+" : "") + juce::String ((int) std::lround (db));
            g.drawText (text, juce::Rectangle<float> (30.0f, 12.0f).withCentre (geo.centre + dir * (geo.radius - 3.0f)), juce::Justification::centred, false);
        }
    }

    int litEnd (float db) const noexcept
    {
        if (reversed)
        {
            // gain reduction: 0 dB = nothing lit, scaleLo (e.g. -24) = all lit
            if (db > -0.05f) return -1;
            return juce::roundToInt (juce::jlimit (0.0f, 1.0f, db / scaleLo) * 39.0f);
        }
        if (db < -80.0f) return -1;
        return juce::roundToInt (juce::jlimit (0.0f, 1.0f, (db - scaleLo) / (scaleHi - scaleLo)) * 39.0f);
    }

    float lampDb (int i) const noexcept
    {
        const float t = (float) i / 39.0f;
        return reversed ? scaleLo * (1.0f - t) : scaleLo + (scaleHi - scaleLo) * t;
    }

    juce::Colour lampColour (const Row& row, int i, bool on) const
    {
        const auto& l = *look;
        if (! row.colour.isTransparent())
        {
            if (on) return row.colour;
            return l.glow() ? row.colour.withMultipliedBrightness (0.22f).withMultipliedSaturation (0.7f) : l.lampOff;
        }
        const float db = lampDb (i);
        const auto& pair = db >= -6.0f ? l.lampHigh : db >= -12.0f ? l.lampMid : l.lampLow;
        return on ? pair.lit : pair.dim;
    }

    // fractional lamp index (0..39) of a scale value
    float lampPosition (float db) const noexcept
    {
        const float t = reversed ? 1.0f - juce::jlimit (0.0f, 1.0f, db / scaleLo)
                                 : juce::jlimit (0.0f, 1.0f, (db - scaleLo) / (scaleHi - scaleLo));
        return t * 39.0f;
    }

    // A lamp in the look's shape: ArcVu's tapered wedge, or two dots of a dot matrix (terminal).
    void lampShape (juce::Graphics& g, juce::Point<float> c, juce::Point<float> dir, float r0, float r1, float width, juce::Colour colour) const
    {
        if (! look->terminal())
        {
            lamp (g, c, dir, r0, r1, width, colour);
            return;
        }
        const float d = juce::jmin (width * 0.95f, (r1 - r0) * 0.48f);
        g.setColour (colour);
        for (float t : { 0.27f, 0.73f })
            g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (c + dir * (r0 + (r1 - r0) * t)));
    }

    static void lamp (juce::Graphics& g, juce::Point<float> c, juce::Point<float> dir, float r0, float r1, float width, juce::Colour colour)
    {
        const juce::Point<float> side (-dir.y * width * 0.5f, dir.x * width * 0.5f);
        const auto a = c + dir * r0, b = c + dir * r1;
        juce::Path p;
        p.startNewSubPath (a + side);
        p.lineTo (b + side * 0.82f);
        p.lineTo (b - side * 0.82f);
        p.lineTo (a - side);
        p.closeSubPath();
        g.setColour (colour);
        g.fillPath (p);
    }

    // ArcVu's plate: bezel, black glass and a soft top reflection with a neon edge; modern: a white card.
    void plate (juce::Graphics& g, juce::Rectangle<float> r) const
    {
        const auto& l = *look;
        if (l.terminal())
        {
            theme::terminalFrame (g, l, r.reduced (2.0f), l.slow);
            return;
        }
        if (! l.neon())
        {
            theme::card (g, l, r.reduced (4.0f, 3.0f).withTrimmedBottom (2.0f));   // room for the shadow
            return;
        }
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1a2433), 0, r.getY(), juce::Colour (0xff070b11), 0, r.getBottom(), false));
        g.fillRoundedRectangle (r.reduced (1.0f), 9.0f);
        auto face = r.reduced (5.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0b1013), 0, face.getY(), juce::Colour (0xff030507), 0, face.getBottom(), false));
        g.fillRoundedRectangle (face, 6.0f);
        g.setColour (juce::Colours::black);
        g.drawRoundedRectangle (face, 6.0f, 1.5f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0x1cffffff), 0, face.getY(), juce::Colour (0x03ffffff), 0, face.getY() + face.getHeight() * 0.42f, false));
        g.fillRoundedRectangle (face.getX() + 2, face.getY() + 2, face.getWidth() - 4, face.getHeight() * 0.42f, 5.0f);
        juce::Path edge;
        edge.addRoundedRectangle (r.reduced (1.0f), 9.0f);
        gj::retro::glowStroke (g, edge, l.slow.withAlpha (0.55f), 1.0f, 0.45f);
        gj::retro::scanlines (g, face, 0.0f, 0.08f);
    }

    juce::String name;
    float scaleLo, scaleHi;
    bool reversed;
    juce::String label;
    std::vector<float> captionValues;
    static constexpr float rowNameMargin = 24.0f;   // room left of the arcs for the row names
    const theme::Look* look = &theme::look (theme::Skin::cyber);
    juce::Image cache;
    float cacheScale = 0.0f;
    std::array<int, 6> shown { -2, -2, -2, -2, -2, -2 };
};
