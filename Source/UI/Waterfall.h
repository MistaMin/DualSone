#pragma once

// The waterfall: a scrolling history (newest on the right) of what the compressor did. Input and output levels
// rise from the floor, gain reduction hangs from the top on the same dB scale, so the distance the gain moves
// can be read against the signal. One point per 5 ms from the processor's HistoryRing.

#include "Theme.h"
#include "Controls.h"
#include "../dsp/History.h"
#include <goodlookinui/Spectrum.h>

// The backdrop and frame change only with the look, the size and the display scale: drawn once into an image at the
// physical resolution (as the editor does with its background) instead of on every frame. Freed while hidden.
class FrameCache
{
public:
    template <typename PaintFrame>
    void draw (juce::Graphics& g, const theme::Look& l, juce::Rectangle<int> bounds, PaintFrame&& paintFrame)
    {
        const float s = g.getInternalContext().getPhysicalPixelScaleFactor();
        if (image.isNull() || look != &l || size != bounds || ! juce::approximatelyEqual (scale, s))
        {
            image = juce::Image (juce::Image::ARGB, juce::roundToInt ((float) bounds.getWidth() * s), juce::roundToInt ((float) bounds.getHeight() * s), true);
            juce::Graphics ig (image);
            ig.addTransform (juce::AffineTransform::scale (s));
            paintFrame (ig);
            look = &l;
            size = bounds;
            scale = s;
        }
        g.drawImageTransformed (image, juce::AffineTransform::scale (1.0f / s));
    }

    void clear() { image = {}; }

private:
    juce::Image image;
    const theme::Look* look = nullptr;
    juce::Rectangle<int> size;
    float scale = 0.0f;
};

// The legend row of both views: a colour swatch and a name per key.
inline void drawLegend (juce::Graphics& g, const theme::Look& l, juce::Rectangle<float> legend,
                        std::initializer_list<std::pair<const char*, juce::Colour>> keys)
{
    float x = legend.getX() + 34.0f;
    g.setFont (theme::uiFont (l, 10.0f));
    for (const auto& [name, colour] : keys)
    {
        g.setColour (colour);
        g.fillRect (juce::Rectangle<float> (x, legend.getCentreY() - 4.0f, 14.0f, 8.0f));
        g.setColour (l.text);
        const float w = (float) juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), name);
        g.drawText (name, juce::Rectangle<float> (x + 20.0f, legend.getY(), w + 4.0f, legend.getHeight()), juce::Justification::centredLeft, false);
        x += w + 44.0f;
    }
}

class WaterfallView : public juce::Component
{
public:
    static constexpr int capacity = 6000;          // 30 s of points
    static constexpr float rangeDb = 60.0f;        // 0 dB at the top, -60 dB at the floor

    WaterfallView() { setOpaque (true); points.resize ((size_t) capacity); }

    void setLook (const theme::Look& l) { look = &l; repaint(); }
    void setThreshold (float db) { if (! juce::exactlyEqual (db, threshold)) { threshold = db; repaint(); } }   // also while paused

    void add (const dlc::HistoryPoint& p)
    {
        points[(size_t) head] = p;
        head = (head + 1) % capacity;
        count = juce::jmin (count + 1, capacity);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& l = *look;
        auto r = getLocalBounds().toFloat();
        auto frame = r.reduced (10.0f);
        frameCache.draw (g, l, getLocalBounds(), [&] (juce::Graphics& fg)
        {
            theme::backdrop (fg, l, r);
            if (l.terminal())
                theme::terminalFrame (fg, l, frame, l.slow, "[ WATERFALL ]");
            else if (l.neon())
                theme::sectionPlate (fg, l, frame, l.slow);
            else
                theme::card (fg, l, frame);
        });

        auto inner = frame.reduced (14.0f, 10.0f);
        auto legend = inner.removeFromTop (22.0f);
        auto timeAxis = inner.removeFromBottom (18.0f);
        auto dbAxis = inner.removeFromLeft (34.0f);
        plot = inner;

        // grid: every 6 dB, every second
        g.setFont (theme::uiFont (l, 9.5f, false));
        for (float db = 0.0f; db >= -rangeDb; db -= 6.0f)
        {
            const float y = yFor (db);
            g.setColour (l.textDim.withAlpha (0.18f));
            g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
            g.setColour (l.textDim);
            g.drawText (juce::String ((int) db), juce::Rectangle<float> (dbAxis.getX(), y - 6.0f, dbAxis.getWidth() - 6.0f, 12.0f),
                        juce::Justification::centredRight, false);
        }
        for (int s = 0; s <= (int) seconds; ++s)
        {
            const float x = plot.getRight() - (float) s / seconds * plot.getWidth();
            g.setColour (l.textDim.withAlpha (0.12f));
            g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
            g.setColour (l.textDim);
            g.drawText (s == 0 ? juce::String ("now") : "-" + juce::String (s) + "s",
                        juce::Rectangle<float> (x - 20.0f, timeAxis.getY() + 2.0f, 40.0f, 14.0f), juce::Justification::centred, false);
        }

        // one column per pixel: deepest gain, loudest levels
        const int columns = juce::jmax (1, (int) plot.getWidth());
        const int visible = juce::jmin (count, (int) std::lround (seconds / dlc::HistoryBuilder::pointSeconds));
        const float perColumn = (float) std::lround (seconds / dlc::HistoryBuilder::pointSeconds) / (float) columns;
        juce::Path inPeak, inRms, outRms, outPeak, slowFill, total;
        bool started = false;
        for (int c = 0; c < columns; ++c)
        {
            const float ageEnd = (float) (columns - c) * perColumn, ageStart = (float) (columns - c - 1) * perColumn;
            if (ageStart >= (float) visible)
                continue;
            dlc::HistoryPoint agg;
            agg.slowGr = agg.fastGr = 0.0f;
            float totalGr = 0.0f;
            for (int a = (int) ageStart; a < juce::jmin ((int) std::ceil (ageEnd), visible); ++a)
            {
                const auto& p = points[(size_t) ((head - 1 - a + capacity) % capacity)];
                agg.inPeak = juce::jmax (agg.inPeak, p.inPeak);
                agg.inRms = juce::jmax (agg.inRms, p.inRms);
                agg.outPeak = juce::jmax (agg.outPeak, p.outPeak);
                agg.outRms = juce::jmax (agg.outRms, p.outRms);
                agg.slowGr = juce::jmin (agg.slowGr, p.slowGr);
                totalGr = juce::jmin (totalGr, p.slowGr + p.fastGr);
            }
            const float x = plot.getX() + (float) c;
            if (! started)
            {
                for (auto* p : { &inPeak, &inRms, &outRms, &slowFill })
                    p->startNewSubPath (x, p == &slowFill ? plot.getY() : plot.getBottom());
                outPeak.startNewSubPath (x, yFor (agg.outPeak));
                total.startNewSubPath (x, yFor (totalGr));
                started = true;
            }
            inPeak.lineTo (x, yFor (agg.inPeak));
            inRms.lineTo (x, yFor (agg.inRms));
            outRms.lineTo (x, yFor (agg.outRms));
            outPeak.lineTo (x, yFor (agg.outPeak));
            slowFill.lineTo (x, yFor (agg.slowGr));
            total.lineTo (x, yFor (totalGr));
        }
        if (started)
        {
            for (auto* p : { &inPeak, &inRms, &outRms })
            {
                p->lineTo (plot.getRight(), plot.getBottom());
                p->closeSubPath();
            }
            slowFill.lineTo (plot.getRight(), plot.getY());
            slowFill.closeSubPath();

            const auto inColour = l.textDim, outColour = l.main;
            g.setColour (inColour.withAlpha (0.18f));
            g.fillPath (inPeak);
            g.setColour (inColour.withAlpha (0.30f));
            g.fillPath (inRms);
            g.setColour (outColour.withAlpha (l.glow() ? 0.30f : 0.40f));
            g.fillPath (outRms);
            g.setColour (outColour.withAlpha (0.9f));
            g.strokePath (outPeak, juce::PathStrokeType (1.0f));
            g.setColour (l.slow.withAlpha (0.35f));
            g.fillPath (slowFill);
            if (l.glow())
                gj::retro::glowStroke (g, total, l.fast, 1.6f, 0.6f);
            else
            {
                g.setColour (l.fast);
                g.strokePath (total, juce::PathStrokeType (1.8f));
            }
        }

        // threshold (the slow engine's, in LUFS: read against the levels as a guide)
        {
            const float y = yFor (threshold);
            juce::Path dash;
            const float pattern[] = { 6.0f, 4.0f };
            juce::Path line;
            line.startNewSubPath (plot.getX(), y);
            line.lineTo (plot.getRight(), y);
            juce::PathStrokeType (1.0f).createDashedStroke (dash, line, pattern, 2);
            g.setColour (l.text.withAlpha (0.5f));
            g.fillPath (dash);
            g.setFont (theme::uiFont (l, 9.5f));
            g.drawText ("THRESHOLD", juce::Rectangle<float> (plot.getX() + 6.0f, y - 14.0f, 120.0f, 12.0f), juce::Justification::centredLeft, false);
        }

        drawLegend (g, l, legend, { { "INPUT", l.textDim }, { "OUTPUT", l.main }, { "SLOW GR", l.slow }, { "TOTAL GR (SLOW + FAST)", l.fast } });
    }

private:
    float yFor (float db) const noexcept
    {
        return plot.getY() + juce::jlimit (0.0f, 1.0f, -db / rangeDb) * plot.getHeight();
    }

    void visibilityChanged() override { if (! isVisible()) frameCache.clear(); }

    const theme::Look* look = &theme::look (theme::Skin::cyber);
    FrameCache frameCache;
    std::vector<dlc::HistoryPoint> points;
    int head = 0, count = 0;
    float seconds = 10.0f, threshold = -18.0f;
    juce::Rectangle<float> plot;
};

// The 3D waterfall: spectrum slices receding into depth (newest at the front). Each slice is the output spectrum,
// filled to hide the slices behind it, with the input spectrum as a faint line above, so the gap between them is
// what the compressor took away, frequency by frequency. The output edge is coloured by the slice's total gain
// reduction (slow colour at 0 dB, fast colour at 12 dB and beyond). A gain-reduction wall runs down the right, as in
// the 2D view: the slow engine's reduction as one band, the total (slow + fast) as a second band below it.
class Waterfall3D : public juce::Component
{
public:
    static constexpr int columns = 160;     // log-spaced 20 Hz .. 20 kHz
    static constexpr int depth = 80;        // slices kept (one per UI tick: about 2.7 s at 30 Hz)
    static constexpr float floorDb = -90.0f, ceilingDb = 0.0f, grRangeDb = 24.0f;
    static constexpr float fMin = 20.0f, fMax = 20000.0f;

    struct Slice
    {
        std::array<float, columns> in {}, out {};
        float slowGr = 0.0f, totalGr = 0.0f;
    };

    Waterfall3D() { setOpaque (true); slices.resize ((size_t) depth); }

    void setLook (const theme::Look& l) { look = &l; repaint(); }

    void addSlice (const float* in, const float* out, float slowGr, float totalGr)
    {
        auto& sl = slices[(size_t) head];
        std::copy (in, in + columns, sl.in.begin());
        std::copy (out, out + columns, sl.out.begin());
        sl.slowGr = slowGr;
        sl.totalGr = totalGr;
        head = (head + 1) % depth;
        count = juce::jmin (count + 1, depth);
    }

    // newest = 0
    const Slice& slice (int age) const { return slices[(size_t) ((head - 1 - age + 2 * depth) % depth)]; }
    int size() const { return count; }

    void paint (juce::Graphics& g) override
    {
        const auto& l = *look;
        auto r = getLocalBounds().toFloat();
        auto frame = r.reduced (10.0f);
        frameCache.draw (g, l, getLocalBounds(), [&] (juce::Graphics& fg)
        {
            theme::backdrop (fg, l, r);
            if (l.terminal())
                theme::terminalFrame (fg, l, frame, l.slow, "[ WATERFALL 3D ]");
            else if (l.neon())
                theme::sectionPlate (fg, l, frame, l.slow);
            else
                theme::card (fg, l, frame);
        });
        const auto occlude = l.flat() ? l.panelTop : l.panelBottom;

        auto inner = frame.reduced (14.0f, 10.0f);
        auto legend = inner.removeFromTop (24.0f);
        inner.removeFromBottom (20.0f);
        inner.removeFromLeft (34.0f);
        inner.removeFromRight (64.0f);   // gain-reduction wall and depth labels

        // oblique perspective: older slices move up and to the right and narrow slightly
        const float frontW = inner.getWidth() * 0.80f, sliceH = inner.getHeight() * 0.46f;
        const float shiftX = inner.getWidth() - frontW, shiftY = inner.getHeight() - sliceH;
        auto geometry = [&] (int age, float& left, float& width, float& base, float& height)
        {
            const float t = (float) age / (float) (depth - 1);
            const float s = 1.0f - 0.22f * t;
            width = frontW * s;
            left = inner.getX() + shiftX * t + frontW * (1.0f - s) * 0.5f;
            base = inner.getBottom() - shiftY * t;
            height = sliceH * s;
        };
        auto yOf = [] (float db, float base, float height)
        {
            return base - height * juce::jlimit (0.0f, 1.0f, (db - floorDb) / (ceilingDb - floorDb));
        };
        auto grColour = [&l] (float totalGr)
        {
            return l.slow.interpolatedWith (l.fast, juce::jlimit (0.0f, 1.0f, -totalGr / 12.0f));
        };

        // The slices and the wall are many thin, overlapping paths: JUCE's software rasteriser draws them about twice
        // as fast as CoreGraphics at Retina scale (2026-11-25: ~35 ms instead of ~60 at 2x, accepted by the owner), so
        // they go into a transparent layer at the physical resolution. Frame, axes and text stay on the native renderer.
        const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
        const int layerW = juce::roundToInt ((float) getWidth() * scale), layerH = juce::roundToInt ((float) getHeight() * scale);
        if (layer.getWidth() != layerW || layer.getHeight() != layerH)
            layer = juce::Image (juce::Image::ARGB, layerW, layerH, true, juce::SoftwareImageType());
        else
            layer.clear (layer.getBounds());
        {
            juce::Graphics lg (layer);
            lg.addTransform (juce::AffineTransform::scale (scale));

            struct WallPoint { float x, top, slow, total; };
            std::vector<WallPoint> wall;   // back to front
            wall.reserve ((size_t) count);
            for (int age = count - 1; age >= 0; --age)
            {
                const auto& sl = slice (age);
                float left, width, base, height;
                geometry (age, left, width, base, height);
                const float t = (float) age / (float) (depth - 1);
                const float fade = 1.0f - 0.75f * t;

                juce::Path outFill, outLine, inLine;
                outFill.startNewSubPath (left, base);
                for (int i = 0; i < columns; ++i)
                {
                    const float x = left + width * (float) i / (float) (columns - 1);
                    const float yo = yOf (sl.out[(size_t) i], base, height), yi = yOf (sl.in[(size_t) i], base, height);
                    outFill.lineTo (x, juce::jmin (yo, yi));   // the fill covers both curves
                    i == 0 ? outLine.startNewSubPath (x, yo) : outLine.lineTo (x, yo);
                    i == 0 ? inLine.startNewSubPath (x, yi) : inLine.lineTo (x, yi);
                }
                outFill.lineTo (left + width, base);
                outFill.closeSubPath();

                // one fill: the opaque panel colour with the slice's tint already laid over it
                const auto edge = grColour (sl.totalGr);
                lg.setColour (occlude.overlaidWith (edge.withAlpha (0.10f * fade)));
                lg.fillPath (outFill);
                lg.setColour (l.textDim.withAlpha (0.55f * fade));
                lg.strokePath (inLine, juce::PathStrokeType (0.8f));
                if (age == 0 && l.glow())
                    gj::retro::glowStroke (lg, outLine, edge, 1.6f, 0.7f);
                else
                {
                    lg.setColour (edge.withAlpha (0.25f + 0.75f * fade));
                    lg.strokePath (outLine, juce::PathStrokeType (age == 0 ? 1.8f : 1.0f));
                }

                // gain-reduction wall: slow and total hang from the slice's top edge on one dB scale
                const float top = base - height;
                auto depthOf = [&] (float gr) { return top + height * juce::jlimit (0.0f, 1.0f, -gr / grRangeDb); };
                wall.push_back ({ left + width + 12.0f, top, depthOf (sl.slowGr), depthOf (juce::jmin (sl.totalGr, sl.slowGr)) });
            }

            if (wall.size() > 1)
            {
                // Two bands, as in the 2D view: the slow engine's reduction (slow colour) from the top, then the fast
                // engine's extra reduction down to the total (fast colour), each with its edge line.
                juce::Path topLine, slowBand, totalBand, slowLine, totalLine;
                for (size_t i = 0; i < wall.size(); ++i)
                {
                    const auto& w = wall[i];
                    if (i == 0)
                    {
                        topLine.startNewSubPath (w.x, w.top);
                        slowBand.startNewSubPath (w.x, w.top);
                        totalBand.startNewSubPath (w.x, w.slow);
                        slowLine.startNewSubPath (w.x, w.slow);
                        totalLine.startNewSubPath (w.x, w.total);
                    }
                    else
                    {
                        topLine.lineTo (w.x, w.top);
                        slowBand.lineTo (w.x, w.top);
                        totalBand.lineTo (w.x, w.slow);
                        slowLine.lineTo (w.x, w.slow);
                        totalLine.lineTo (w.x, w.total);
                    }
                }
                for (size_t i = wall.size(); i-- > 0;)
                {
                    slowBand.lineTo (wall[i].x, wall[i].slow);
                    totalBand.lineTo (wall[i].x, wall[i].total);
                }
                slowBand.closeSubPath();
                totalBand.closeSubPath();

                lg.setColour (l.slow.withAlpha (0.35f));
                lg.fillPath (slowBand);
                lg.setColour (l.fast.withAlpha (0.28f));
                lg.fillPath (totalBand);
                lg.setColour (l.slow.withAlpha (0.9f));
                lg.strokePath (slowLine, juce::PathStrokeType (1.2f));
                if (l.glow())
                    gj::retro::glowStroke (lg, totalLine, l.fast, 1.5f, 0.6f);
                else
                {
                    lg.setColour (l.fast);
                    lg.strokePath (totalLine, juce::PathStrokeType (1.6f));
                }
                lg.setColour (l.textDim.withAlpha (0.5f));
                lg.strokePath (topLine, juce::PathStrokeType (0.8f));
            }

        }
        g.drawImageTransformed (layer, juce::AffineTransform::scale (1.0f / scale));

        // axes on the front slice: frequency underneath, level on the left; depth labels on the right
        float left, width, base, height;
        geometry (0, left, width, base, height);
        g.setFont (theme::uiFont (l, 9.5f, false));
        g.setColour (l.textDim);
        for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f, 20000.0f })
        {
            const float x = left + width * std::log (f / fMin) / std::log (fMax / fMin);
            g.drawVerticalLine ((int) x, base, base + 4.0f);
            const auto text = f >= 1000.0f ? juce::String ((int) (f / 1000.0f)) + "k" : juce::String ((int) f);
            g.drawText (text, juce::Rectangle<float> (x - 20.0f, base + 4.0f, 40.0f, 14.0f), juce::Justification::centred, false);
        }
        for (float db : { 0.0f, -30.0f, -60.0f, -90.0f })
        {
            const float y = yOf (db, base, height);
            g.drawText (juce::String ((int) db), juce::Rectangle<float> (left - 40.0f, y - 6.0f, 34.0f, 12.0f), juce::Justification::centredRight, false);
        }
        g.drawText ("now", juce::Rectangle<float> (left + width + 18.0f, base - 6.0f, 40.0f, 12.0f), juce::Justification::centredLeft, false);
        {
            float bl, bw, bb, bh;
            geometry (depth - 1, bl, bw, bb, bh);
            g.drawText ("-" + juce::String (sliceSeconds * (float) (depth - 1), 1) + " s", juce::Rectangle<float> (bl + bw + 18.0f, bb - 6.0f, 44.0f, 12.0f),
                        juce::Justification::centredLeft, false);
            g.drawText ("GR", juce::Rectangle<float> (bl + bw + 6.0f, bb - bh - 16.0f, 30.0f, 12.0f), juce::Justification::centred, false);
        }

        drawLegend (g, l, legend, { { "OUTPUT (colour = total GR)", l.slow.interpolatedWith (l.fast, 0.5f) }, { "INPUT", l.textDim },
                                    { "SLOW GR", l.slow }, { "TOTAL GR (SLOW + FAST)", l.fast } });
        if (count == 0)
        {
            g.setColour (l.textDim);
            g.setFont (theme::uiFont (l, 12.0f));
            g.drawText ("waiting for audio", inner, juce::Justification::centred, false);
        }
    }

private:
    void visibilityChanged() override { if (! isVisible()) { frameCache.clear(); layer = {}; } }

    const theme::Look* look = &theme::look (theme::Skin::cyber);
    FrameCache frameCache;
    juce::Image layer;   // the slices and the wall, software-rendered
    std::vector<Slice> slices;
    int head = 0, count = 0;
    float sliceSeconds = 1.0f / 30.0f;
};

// The waterfall window's content: the 3D spectral waterfall (default) or the 2D level history.
class WaterfallPanel : public juce::Component
{
public:
    WaterfallPanel()
    {
        addAndMakeVisible (spectral);
        addChildComponent (history);
        addAndMakeVisible (viewKeys);
    }

    void setLook (const theme::Look& l)
    {
        spectral.setLook (l);
        history.setLook (l);
        viewKeys.setLook (l, l.flat() ? l.main : l.slow);
    }

    bool showing3d() const { return spectral.isVisible(); }
    Waterfall3D& view3d() { return spectral; }
    WaterfallView& view2d() { return history; }

    void resized() override
    {
        spectral.setBounds (getLocalBounds());
        history.setBounds (getLocalBounds());
        viewKeys.setBounds (getWidth() - 140, 20, 112, 22);
    }

private:
    Waterfall3D spectral;
    WaterfallView history;
    CallbackKeys viewKeys { { "3D", "2D" }, 0, [this] (int i)
    {
        spectral.setVisible (i == 0);
        history.setVisible (i == 1);
    } };
};

// A separate, resizable window for the waterfall; closing hides it.
class WaterfallWindow : public juce::DocumentWindow
{
public:
    WaterfallWindow (juce::Component& content, std::function<void()> onClosed)
        : juce::DocumentWindow ("DualSone - Waterfall", juce::Colours::black, juce::DocumentWindow::closeButton),
          closed (std::move (onClosed))
    {
        setUsingNativeTitleBar (true);
        setContentNonOwned (&content, false);
        setResizable (true, false);
        setResizeLimits (560, 300, 2400, 1400);
        setAlwaysOnTop (true);   // stays with the plugin window instead of falling behind the host
        centreWithSize (960, 520);
    }

    void closeButtonPressed() override
    {
        setVisible (false);
        if (closed)
            closed();
    }

private:
    std::function<void()> closed;
};
