#pragma once

// The waterfall: a scrolling history (newest on the right) of what the compressor did. Input and output levels
// rise from the floor, gain reduction hangs from the top on the same dB scale, so the distance the gain moves
// can be read against the signal. One point per 5 ms from the processor's HistoryRing.

#include "Theme.h"
#include "../dsp/History.h"

class WaterfallView : public juce::Component
{
public:
    static constexpr int capacity = 6000;          // 30 s of points
    static constexpr float rangeDb = 60.0f;        // 0 dB at the top, -60 dB at the floor

    WaterfallView() { setOpaque (true); points.resize ((size_t) capacity); }

    void setLook (const theme::Look& l) { look = &l; repaint(); }
    void setThreshold (float db) { threshold = db; }
    void setSeconds (float s) { seconds = juce::jlimit (2.0f, 30.0f, s); repaint(); }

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
        theme::backdrop (g, l, r);

        auto frame = r.reduced (10.0f);
        if (l.terminal())
            theme::terminalFrame (g, l, frame, l.slow, "[ WATERFALL ]");
        else if (l.neon())
            theme::sectionPlate (g, l, frame, l.slow);
        else
            theme::card (g, l, frame);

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

        // legend
        struct Key { const char* name; juce::Colour colour; };
        const Key keys[] = { { "INPUT", l.textDim }, { "OUTPUT", l.main }, { "SLOW GR", l.slow }, { "TOTAL GR (SLOW + FAST)", l.fast } };
        float x = legend.getX() + 34.0f;
        g.setFont (theme::uiFont (l, 10.0f));
        for (const auto& k : keys)
        {
            g.setColour (k.colour);
            g.fillRect (juce::Rectangle<float> (x, legend.getCentreY() - 4.0f, 14.0f, 8.0f));
            g.setColour (l.text);
            const float w = (float) juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), k.name);
            g.drawText (k.name, juce::Rectangle<float> (x + 20.0f, legend.getY(), w + 4.0f, legend.getHeight()), juce::Justification::centredLeft, false);
            x += w + 44.0f;
        }
    }

private:
    float yFor (float db) const noexcept
    {
        return plot.getY() + juce::jlimit (0.0f, 1.0f, -db / rangeDb) * plot.getHeight();
    }

    const theme::Look* look = &theme::look (theme::Skin::cyber);
    std::vector<dlc::HistoryPoint> points;
    int head = 0, count = 0;
    float seconds = 10.0f, threshold = -18.0f;
    juce::Rectangle<float> plot;
};

// A separate, resizable window for the waterfall; closing hides it.
class WaterfallWindow : public juce::DocumentWindow
{
public:
    WaterfallWindow (WaterfallView& view, std::function<void()> onClosed)
        : juce::DocumentWindow ("Dual Loudness - Waterfall", juce::Colours::black, juce::DocumentWindow::closeButton),
          closed (std::move (onClosed))
    {
        setUsingNativeTitleBar (true);
        setContentNonOwned (&view, false);
        setResizable (true, false);
        setResizeLimits (520, 260, 2400, 1400);
        setAlwaysOnTop (true);   // stays with the plugin window instead of falling behind the host
        centreWithSize (920, 420);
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
