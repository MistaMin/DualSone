#include "PluginEditor.h"

namespace
{
const auto background = juce::Colour (0xff15171c);
const auto panel = juce::Colour (0xff1f232b);
const auto accentSlow = juce::Colour (0xff4fa3ff);
const auto accentFast = juce::Colour (0xffffa23f);
const auto textColour = juce::Colour (0xffd8dde6);

constexpr int meterHeight = 92;
constexpr int cellW = 110, cellH = 124;
} // namespace

DualLoudnessEditor::DualLoudnessEditor (DualLoudnessProcessor& p)
    : AudioProcessorEditor (p), owner (p)
{
    lnf.setColour (juce::Slider::thumbColourId, textColour);
    lnf.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    lnf.setColour (juce::ComboBox::backgroundColourId, panel.brighter (0.1f));
    lnf.setColour (juce::Label::textColourId, textColour);
    setLookAndFeel (&lnf);

    for (const auto& def : params::all())
    {
        groups.addIfNotAlreadyThere (def.group);

        auto c = std::make_unique<Control>();
        c->def = &def;
        c->label.setText (def.name, juce::dontSendNotification);
        c->label.setJustificationType (juce::Justification::centred);
        c->label.setFont (juce::FontOptions (13.0f));
        addAndMakeVisible (c->label);

        const auto accent = juce::String (def.group).startsWith ("Slow") ? accentSlow
                          : juce::String (def.group).startsWith ("Fast") ? accentFast
                                                                         : textColour.darker (0.3f);
        switch (def.kind)
        {
            case params::Kind::Float:
            {
                auto s = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
                s->setTextBoxStyle (juce::Slider::TextBoxBelow, false, cellW - 10, 18);
                s->setColour (juce::Slider::rotarySliderFillColourId, accent);
                s->setColour (juce::Slider::rotarySliderOutlineColourId, panel.brighter (0.25f));
                c->slider = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (owner.state, def.id, *s);
                c->widget = std::move (s);
                break;
            }
            case params::Kind::Bool:
            {
                auto b = std::make_unique<juce::ToggleButton> ("On");
                b->setColour (juce::ToggleButton::tickColourId, accent);
                c->button = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (owner.state, def.id, *b);
                c->widget = std::move (b);
                break;
            }
            case params::Kind::Choice:
            {
                auto cb = std::make_unique<juce::ComboBox>();
                cb->addItemList (def.choices, 1);
                c->combo = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (owner.state, def.id, *cb);
                c->widget = std::move (cb);
                break;
            }
        }
        c->widget->setComponentID (def.id);
        addAndMakeVisible (*c->widget);
        controls.push_back (std::move (c));
    }

    setOpaque (true);
    setSize (3 * (2 * cellW + 20) + 20, meterHeight + 30 + 3 * cellH + 50);
    startTimerHz (30);
}

DualLoudnessEditor::~DualLoudnessEditor()
{
    setLookAndFeel (nullptr);
}

void DualLoudnessEditor::resized()
{
    auto area = getLocalBounds().reduced (10);
    meterArea = area.removeFromTop (meterHeight);
    area.removeFromTop (10);

    groupBounds.clear();
    const int colW = area.getWidth() / groups.size();
    for (int g = 0; g < groups.size(); ++g)
    {
        auto col = area.removeFromLeft (colW).reduced (5, 0);
        groupBounds.push_back (col);
        auto inner = col.reduced (5).withTrimmedTop (22);

        int i = 0;
        for (auto& c : controls)
        {
            if (groups[g] != c->def->group)
                continue;
            const int cx = inner.getX() + (i % 2) * cellW;
            const int cy = inner.getY() + (i / 2) * cellH;
            juce::Rectangle<int> cell (cx, cy, cellW, cellH);
            cell.removeFromBottom (10);
            c->label.setBounds (cell.removeFromTop (18));
            if (c->def->kind == params::Kind::Float)
                c->widget->setBounds (cell.reduced (4, 0));
            else
                c->widget->setBounds (cell.withSizeKeepingCentre (cellW - 10, 26));
            ++i;
        }
    }
}

void DualLoudnessEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);

    for (int i = 0; i < (int) groupBounds.size(); ++i)
    {
        g.setColour (panel);
        g.fillRoundedRectangle (groupBounds[(size_t) i].toFloat(), 6.0f);
        g.setColour (textColour.withAlpha (0.8f));
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawText (groups[i], groupBounds[(size_t) i].reduced (10, 4).removeFromTop (18), juce::Justification::centredLeft);
    }

    // Meter strip: loudness and crest readouts, then one gain-reduction bar per engine (0..-24 dB).
    auto m = meterArea;
    g.setColour (panel);
    g.fillRoundedRectangle (m.toFloat(), 6.0f);
    m.reduce (12, 10);

    auto readouts = m.removeFromLeft (190);
    g.setColour (textColour);
    g.setFont (juce::FontOptions (13.0f));
    const auto unit = owner.state.getRawParameterValue ("detector")->load() < 0.5f ? " LUFS" : " dB RMS";
    g.drawText ("Loudness  " + (shownLoudness > -99.0f ? juce::String (shownLoudness, 1) + unit : juce::String ("--")),
                readouts.removeFromTop (24), juce::Justification::centredLeft);
    g.drawText ("Crest  " + juce::String (shownCrest, 1) + " dB", readouts.removeFromTop (24), juce::Justification::centredLeft);
    g.setColour (textColour.withAlpha (0.5f));
    g.drawText ("Latency  " + juce::String (owner.getLatencySamples()) + " samples", readouts.removeFromTop (24), juce::Justification::centredLeft);

    auto drawBar = [&] (juce::Rectangle<int> r, const juce::String& name, float grDb, juce::Colour colour)
    {
        g.setColour (textColour);
        g.drawText (name, r.removeFromLeft (90), juce::Justification::centredLeft);
        auto valueArea = r.removeFromRight (70);
        auto bar = r.reduced (0, 6).toFloat();
        g.setColour (background);
        g.fillRoundedRectangle (bar, 3.0f);
        const float frac = juce::jlimit (0.0f, 1.0f, -grDb / 24.0f);
        g.setColour (colour);
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * frac), 3.0f);
        g.setColour (textColour);
        g.drawText (juce::String (grDb, 1) + " dB", valueArea, juce::Justification::centredRight);
    };

    m.removeFromTop (6);
    drawBar (m.removeFromTop (30), "Slow GR", shownSlowGr, accentSlow);
    drawBar (m.removeFromTop (30), "Fast GR", shownFastGr, accentFast);
}

void DualLoudnessEditor::timerCallback()
{
    const float recover = 24.0f / 30.0f;   // dB per frame: full scale in about a second
    auto follow = [recover] (float shown, float value) { return value < shown ? value : juce::jmin (value, shown + recover); };

    shownSlowGr = follow (shownSlowGr, owner.slowGr.load());
    shownFastGr = follow (shownFastGr, owner.fastGr.load());
    shownLoudness = owner.loudness.load();
    shownCrest = juce::jmax (0.0f, owner.crest.load());
    repaint (meterArea);
}
