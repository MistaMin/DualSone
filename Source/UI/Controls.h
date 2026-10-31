#pragma once

// Parameter controls drawn with GoodLookinUI: a rotary knob (a juce::Slider, so SliderAttachment keeps
// automation and gestures), a neon ON key (a juce::Button) and a neon key bank for choice parameters.
// Each control carries its parameter ID as its component ID.

#include "Theme.h"

class NeonKnob : public juce::Slider
{
public:
    NeonKnob (const glui::Item& look, juce::Colour accentColour) : design (look), accent (accentColour)
    {
        setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
        setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        setMouseDragSensitivity (180);
        setScrollWheelEnabled (true);
    }

    void setActive (bool a) { if (active != a) { active = a; repaint(); } }
    const glui::Item& getDesign() const { return design; }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        auto labelArea = r.removeFromTop (16.0f);
        auto valueArea = r.removeFromBottom (18.0f);
        const float side = juce::jmin (r.getWidth(), r.getHeight()) - 4.0f;
        const auto dial = juce::Rectangle<float> (side, side).withCentre (r.getCentre());

        const auto c = accent.withMultipliedAlpha (active ? 1.0f : 0.4f);
        theme::neonText (g, design.label, labelArea, active ? c : theme::textDim, theme::font (design.fontSize), juce::Justification::centred);
        gj::drawKnob (g, dial, valueToProportionOfLength (getValue()), design, active, theme::panelBottom);

        // value in a dark slot with a neon underline
        auto slot = valueArea.withSizeKeepingCentre (juce::jmin (valueArea.getWidth(), 84.0f), 16.0f);
        g.setColour (juce::Colour (0xff020407));
        g.fillRoundedRectangle (slot, 2.0f);
        g.setColour (c.withAlpha (0.6f));
        g.drawHorizontalLine ((int) slot.getBottom(), slot.getX() + 3, slot.getRight() - 3);
        g.setColour (active ? theme::text : theme::textDim);
        g.setFont (theme::mono (10.5f));
        g.drawText (getTextFromValue (getValue()), slot, juce::Justification::centred, false);
    }

private:
    glui::Item design;
    juce::Colour accent;
    bool active = true;
};

class NeonToggle : public juce::Button
{
public:
    NeonToggle (juce::Colour accentColour) : juce::Button ("ON"), accent (accentColour)
    {
        setClickingTogglesState (true);
    }

    void paintButton (juce::Graphics& g, bool, bool down) override
    {
        gj::switches::drawPush (g, getLocalBounds().toFloat().reduced (2.0f), getToggleState() ? "ON" : "OFF",
                                gj::switches::PushStyle::Neon, accent, getToggleState(), down);
    }

private:
    juce::Colour accent;
};

class KeyBank : public juce::Component
{
public:
    KeyBank (juce::RangedAudioParameter& p, juce::StringArray keyNames, juce::Colour accentColour)
        : names (std::move (keyNames)), accent (accentColour),
          attachment (p, [this] (float v) { selected = juce::roundToInt (v); repaint(); })
    {
        attachment.sendInitialUpdate();
    }

    void paint (juce::Graphics& g) override
    {
        gj::switches::drawKeyBank (g, getLocalBounds().toFloat().reduced (2.0f), names, selected,
                                   gj::switches::PushStyle::Neon, accent);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int n = names.size();
        const int index = juce::jlimit (0, n - 1, (int) ((float) e.x / (float) getWidth() * (float) n));
        if (index != selected)
            attachment.setValueAsCompleteGesture ((float) index);
    }

    int getSelected() const { return selected; }

private:
    juce::StringArray names;
    juce::Colour accent;
    int selected = 0;
    juce::ParameterAttachment attachment;
};
