#pragma once

// Parameter controls drawn with GoodLookinUI: a rotary knob (a juce::Slider, so SliderAttachment keeps
// automation and gestures), an ON switch (a juce::Button) and a key bank for choice parameters. Each control
// carries its parameter ID as its component ID and draws in the current look: neon keys on cyber, a pill
// switch and a segmented control on modern.

#include "Theme.h"

// Common base: every control follows the editor's look.
struct LookFollower
{
    virtual ~LookFollower() = default;
    void setLook (const theme::Look& l, juce::Colour accentColour)
    {
        look = &l;
        accent = accentColour;
        lookChanged();
    }
    virtual void lookChanged() {}

    const theme::Look* look = &theme::look (theme::Skin::cyber);
    juce::Colour accent;
};

class NeonKnob : public juce::Slider, public LookFollower
{
public:
    explicit NeonKnob (const glui::Item& d) : design (d)
    {
        setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
        setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        setMouseDragSensitivity (180);
        setScrollWheelEnabled (true);
    }

    // The look's knob style replaces the design file's (Cyb) on modern; colour and label always come from here.
    void setDesign (const glui::Item& d) { design = d; repaint(); }
    void lookChanged() override { repaint(); }
    void setActive (bool a) { if (active != a) { active = a; repaint(); } }
    const glui::Item& getDesign() const { return design; }

    void paint (juce::Graphics& g) override
    {
        const auto& l = *look;
        auto r = getLocalBounds().toFloat();
        auto labelArea = r.removeFromTop (16.0f);
        auto valueArea = r.removeFromBottom (18.0f);
        const float side = juce::jmin (r.getWidth(), r.getHeight()) - (l.neon ? 4.0f : 14.0f);
        const auto dial = juce::Rectangle<float> (side, side).withCentre (r.getCentre());

        const auto c = accent.withMultipliedAlpha (active ? 1.0f : 0.4f);
        auto item = design;
        if (*l.knobStyle != 0)
            item.style = l.knobStyle;
        item.colour = "#" + accent.toDisplayString (false).toStdString();

        if (l.neon)
            theme::label (g, l, design.label, labelArea, active ? c : l.textDim, theme::font (design.fontSize), juce::Justification::centred);
        else
            theme::label (g, l, design.label, labelArea, active ? l.textDim : l.textDim.withAlpha (0.5f), theme::font (9.5f), juce::Justification::centred);

        const double proportion = valueToProportionOfLength (getValue());
        gj::drawKnob (g, dial, proportion, item, active, l.panelBottom);
        if (item.style == "flat_Arc" && proportion > 0.86)
            recolourArcTip (g, dial, (float) proportion, active ? accent : juce::Colour (0xff697170).withAlpha (0.55f));

        if (l.neon)
        {
            // value in a dark slot with a neon underline
            auto slot = valueArea.withSizeKeepingCentre (juce::jmin (valueArea.getWidth(), 84.0f), 16.0f);
            g.setColour (juce::Colour (0xff020407));
            g.fillRoundedRectangle (slot, 2.0f);
            g.setColour (c.withAlpha (0.6f));
            g.drawHorizontalLine ((int) slot.getBottom(), slot.getX() + 3, slot.getRight() - 3);
            g.setColour (active ? l.text : l.textDim);
            g.setFont (theme::mono (10.5f));
            g.drawText (getTextFromValue (getValue()), slot, juce::Justification::centred, false);
        }
        else
        {
            g.setColour (active ? l.text : l.textDim);
            g.setFont (juce::Font (juce::FontOptions (12.5f, juce::Font::bold)));
            g.drawText (getTextFromValue (getValue()), valueArea, juce::Justification::centred, false);
        }
    }

private:
    // GoodLookinUI's Arc style paints its last 14 % of travel red, a warning a clean look does not want (Mix
    // at 100 % is not a fault). Repaint that stretch in the accent, on the toolkit's own geometry.
    static void recolourArcTip (juce::Graphics& g, juce::Rectangle<float> dial, float proportion, juce::Colour colour)
    {
        const float pi = juce::MathConstants<float>::pi;
        const float r = juce::jmin (dial.getWidth(), dial.getHeight()) * 0.5f, lo = -0.8f * pi, hi = 0.8f * pi;
        const float split = lo + (hi - lo) * 0.86f, a = (proportion * 1.6f - 0.8f) * pi;
        const auto c = dial.getCentre();
        juce::Path p;
        p.addCentredArc (c.x, c.y, r * 0.84f, r * 0.84f, 0.0f, split, a, true);
        g.setColour (colour);
        g.strokePath (p, juce::PathStrokeType (r * 0.17f + 0.6f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
    }

    glui::Item design;
    bool active = true;
};

class NeonToggle : public juce::Button, public LookFollower
{
public:
    NeonToggle() : juce::Button ("ON") { setClickingTogglesState (true); }

    void lookChanged() override { repaint(); }

    void paintButton (juce::Graphics& g, bool, bool down) override
    {
        const auto& l = *look;
        if (l.neon)
        {
            gj::switches::drawPush (g, getLocalBounds().toFloat().reduced (2.0f), getToggleState() ? "ON" : "OFF",
                                    gj::switches::PushStyle::Neon, accent, getToggleState(), down);
            return;
        }
        // pill switch: track in the accent when on, a white thumb
        auto r = getLocalBounds().toFloat();
        auto track = r.removeFromRight (40.0f).withSizeKeepingCentre (40.0f, 22.0f);
        const bool on = getToggleState();
        g.setColour (on ? accent : juce::Colour (0xffd5d9e0));
        g.fillRoundedRectangle (track, 11.0f);
        const auto thumb = juce::Rectangle<float> (18.0f, 18.0f).withCentre ({ on ? track.getRight() - 11.0f : track.getX() + 11.0f, track.getCentreY() });
        juce::DropShadow (juce::Colour (0x33000000), 3, { 0, 1 }).drawForRectangle (g, thumb.toNearestInt());
        g.setColour (juce::Colours::white);
        g.fillEllipse (thumb);
        g.setColour (on ? l.text : l.textDim);
        g.setFont (theme::font (10.0f));
        g.drawText (on ? "ON" : "OFF", r.withTrimmedRight (6.0f), juce::Justification::centredRight, false);
    }
};

// A bank of keys: neon keys on cyber, a segmented control on modern.
class KeyBankBase : public juce::Component, public LookFollower
{
public:
    explicit KeyBankBase (juce::StringArray keyNames) : names (std::move (keyNames)) {}

    void lookChanged() override { repaint(); }
    int getSelected() const { return selected; }

    void paint (juce::Graphics& g) override
    {
        const auto& l = *look;
        auto r = getLocalBounds().toFloat().reduced (2.0f);
        if (l.neon)
        {
            gj::switches::drawKeyBank (g, r, names, selected, gj::switches::PushStyle::Neon, accent);
            return;
        }
        const int n = names.size();
        g.setColour (juce::Colour (0xfff1f3f6));
        g.fillRoundedRectangle (r, 7.0f);
        g.setColour (l.border);
        g.drawRoundedRectangle (r.reduced (0.5f), 7.0f, 1.0f);
        const float w = r.getWidth() / (float) n;
        for (int i = 0; i < n; ++i)
        {
            auto seg = juce::Rectangle<float> (r.getX() + (float) i * w, r.getY(), w, r.getHeight()).reduced (2.0f);
            if (i == selected)
            {
                juce::DropShadow (juce::Colour (0x22000000), 4, { 0, 1 }).drawForRectangle (g, seg.toNearestInt());
                g.setColour (accent);
                g.fillRoundedRectangle (seg, 5.0f);
            }
            g.setColour (i == selected ? juce::Colours::white : l.textDim);
            g.setFont (theme::font (juce::jmin (11.0f, r.getHeight() * 0.42f)));
            g.drawText (names[i], seg, juce::Justification::centred, false);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int n = names.size();
        const int index = juce::jlimit (0, n - 1, (int) ((float) e.x / (float) getWidth() * (float) n));
        if (index != selected)
            choose (index);
    }

protected:
    virtual void choose (int index) = 0;

    juce::StringArray names;
    int selected = 0;
};

// Key bank bound to a choice parameter.
class KeyBank : public KeyBankBase
{
public:
    KeyBank (juce::RangedAudioParameter& p, juce::StringArray keyNames)
        : KeyBankBase (std::move (keyNames)),
          attachment (p, [this] (float v) { selected = juce::roundToInt (v); repaint(); })
    {
        attachment.sendInitialUpdate();
    }

private:
    void choose (int index) override { attachment.setValueAsCompleteGesture ((float) index); }

    juce::ParameterAttachment attachment;
};

// Key bank for a UI-only choice (the skin): not a host parameter, calls back instead.
class SkinSwitch : public KeyBankBase
{
public:
    SkinSwitch (int initial, std::function<void (int)> onChoose)
        : KeyBankBase ({ "CYBER", "MODERN" }), callback (std::move (onChoose))
    {
        selected = initial;
    }

    void setSelected (int index) { selected = index; repaint(); }

private:
    void choose (int index) override
    {
        selected = index;
        repaint();
        if (callback)
            callback (index);
    }

    std::function<void (int)> callback;
};
