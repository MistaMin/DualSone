#pragma once

// Parameter controls drawn with GoodLookinUI: a rotary knob (a juce::Slider, so SliderAttachment keeps
// automation and gestures), an ON switch (a juce::Button) and a key bank for choice parameters. Each control
// carries its parameter ID as its component ID and draws in the current look: neon keys (cyber), a pill switch
// and a segmented control (modern, dark), bracketed inverse-video keys (matrix).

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

    void lookChanged() override { repaint(); }
    void setActive (bool a) { if (active != a) { active = a; repaint(); } }

    void paint (juce::Graphics& g) override
    {
        const auto& l = *look;
        auto r = getLocalBounds().toFloat();
        auto labelArea = r.removeFromTop (16.0f);
        auto valueArea = r.removeFromBottom (18.0f);
        const float side = juce::jmin (r.getWidth(), r.getHeight()) - (l.neon() ? 4.0f : 14.0f);
        const auto dial = juce::Rectangle<float> (side, side).withCentre (r.getCentre());

        const auto c = accent.withMultipliedAlpha (active ? 1.0f : 0.4f);
        auto item = design;
        if (*l.knobStyle != 0)
            item.style = l.knobStyle;
        item.colour = "#" + accent.toDisplayString (false).toStdString();

        if (l.neon())
            theme::label (g, l, design.label, labelArea, active ? c : l.textDim, theme::font (design.fontSize), juce::Justification::centred);
        else if (l.terminal())
            theme::label (g, l, design.label, labelArea, active ? c : l.textDim, theme::mono (10.0f), juce::Justification::centred);
        else
            theme::label (g, l, design.label, labelArea, active ? l.textDim : l.textDim.withAlpha (0.5f), theme::font (9.5f), juce::Justification::centred);

        const double proportion = valueToProportionOfLength (getValue());
        gj::drawKnob (g, dial, proportion, item, active, l.panelBottom);
        if (item.style == "flat_Arc" && proportion > 0.86)
            recolourArcTip (g, dial, (float) proportion, active ? accent : juce::Colour (0xff697170).withAlpha (0.55f));

        if (l.neon())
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
        else if (l.terminal())
        {
            theme::label (g, l, getTextFromValue (getValue()), valueArea, active ? c : l.textDim, theme::mono (11.0f), juce::Justification::centred);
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
        if (l.neon())
        {
            gj::switches::drawPush (g, getLocalBounds().toFloat().reduced (2.0f), getToggleState() ? "ON" : "OFF",
                                    gj::switches::PushStyle::Neon, accent, getToggleState(), down);
            return;
        }
        if (l.terminal())
        {
            // inverse video when on: [ ON ] on a phosphor block
            auto r = getLocalBounds().toFloat().reduced (4.0f, 3.0f);
            const bool on = getToggleState();
            if (on)
            {
                g.setColour (accent.withAlpha (down ? 0.7f : 1.0f));
                g.fillRect (r);
            }
            g.setColour (accent.withAlpha (on ? 1.0f : 0.5f));
            g.drawRect (r, 1.0f);
            theme::label (g, l, on ? "[ ON ]" : "[ OFF ]", r, on ? l.background : accent.withAlpha (0.7f), theme::mono (11.0f), juce::Justification::centred);
            return;
        }
        // pill switch: track in the accent when on, a white thumb
        auto r = getLocalBounds().toFloat();
        auto track = r.removeFromRight (40.0f).withSizeKeepingCentre (40.0f, 22.0f);
        const bool on = getToggleState();
        g.setColour (on ? accent : l.trackOff);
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
    explicit KeyBankBase (juce::StringArray keyNames) : names (std::move (keyNames))
    {
        setWantsKeyboardFocus (true);                 // Tab reaches it; arrow keys step it
        setMouseClickGrabsKeyboardFocus (false);      // a click still leaves the keyboard with the host
        setHasFocusOutline (true);
    }

    void lookChanged() override { repaint(); }

    void paint (juce::Graphics& g) override
    {
        const auto& l = *look;
        auto r = getLocalBounds().toFloat().reduced (2.0f);
        const int n = names.size();
        if (l.neon())
        {
            gj::switches::drawKeyBank (g, r, names, selected, gj::switches::PushStyle::Neon, accent);
            return;
        }
        if (l.terminal())
        {
            // [KEY] cells; the selected one in inverse video
            const float w = r.getWidth() / (float) n;
            for (int i = 0; i < n; ++i)
            {
                auto cell = juce::Rectangle<float> (r.getX() + (float) i * w, r.getY(), w, r.getHeight()).reduced (2.0f, 1.0f);
                const bool on = i == selected;
                g.setColour (on ? accent : l.background.withAlpha (0.92f));   // opaque cells: no rain behind the text
                g.fillRect (cell);
                g.setColour (accent.withAlpha (on ? 1.0f : 0.35f));
                g.drawRect (cell, 1.0f);
                theme::label (g, l, on ? names[i] : names[i].toLowerCase(), cell, on ? l.background : accent.withAlpha (0.75f),
                              theme::mono (juce::jmin (11.0f, r.getHeight() * 0.42f)), juce::Justification::centred);
            }
            return;
        }
        g.setColour (l.controlBg);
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
            g.setColour (i == selected ? theme::onAccent (accent) : l.textDim);
            g.setFont (theme::font (juce::jmin (11.0f, r.getHeight() * 0.42f)));
            g.drawText (names[i], seg, juce::Justification::centred, false);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        pick ((int) ((float) e.x / (float) getWidth() * (float) names.size()));
    }

    bool keyPressed (const juce::KeyPress& k) override
    {
        const int step = k == juce::KeyPress::rightKey ? 1 : k == juce::KeyPress::leftKey ? -1 : 0;
        pick (selected + step);
        return step != 0;
    }

    // To assistive technology a key bank is a stepped value whose text is the selected key's name.
    // shortcut: no valueChanged announcement when the selection changes from outside (automation, look), add if asked.
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        struct Value : juce::AccessibilityValueInterface
        {
            explicit Value (KeyBankBase& b) : bank (b) {}
            bool isReadOnly() const override { return false; }
            double getCurrentValue() const override { return bank.selected; }
            juce::String getCurrentValueAsString() const override { return bank.names[bank.selected]; }
            void setValue (double v) override { bank.pick (juce::roundToInt (v)); }
            void setValueAsString (const juce::String& s) override
            {
                if (const int i = bank.names.indexOf (s, true); i >= 0)   // an unknown name changes nothing
                    bank.pick (i);
            }
            AccessibleValueRange getRange() const override { return { { 0.0, juce::jmax (0.0, bank.names.size() - 1.0) }, 1.0 }; }
            KeyBankBase& bank;
        };
        return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::slider, juce::AccessibilityActions(),
                                                             juce::AccessibilityHandler::Interfaces { std::make_unique<Value> (*this) });
    }

protected:
    virtual void choose (int index) = 0;

    void pick (int index)
    {
        index = juce::jlimit (0, names.size() - 1, index);
        if (index != selected)
            choose (index);
    }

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

// Key bank for a UI-only choice (the look, the waterfall view): not a host parameter, calls back instead.
class CallbackKeys : public KeyBankBase
{
public:
    CallbackKeys (juce::StringArray keyNames, int initial, std::function<void (int)> onChoose)
        : KeyBankBase (std::move (keyNames)), callback (std::move (onChoose))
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

// A one-key button that opens a window; lit while the window is open.
class WindowButton : public KeyBankBase
{
public:
    WindowButton (juce::String name, std::function<void()> onClick) : KeyBankBase ({ std::move (name) }), click (std::move (onClick))
    {
        selected = -1;
    }

    void setOpen (bool open) { selected = open ? 0 : -1; repaint(); }
    void mouseDown (const juce::MouseEvent&) override { if (click) click(); }
    bool keyPressed (const juce::KeyPress& k) override
    {
        const bool press = k == juce::KeyPress::returnKey || k == juce::KeyPress::spaceKey;
        if (press && click)
            click();
        return press;
    }

    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::button,
            juce::AccessibilityActions().addAction (juce::AccessibilityActionType::press, [this] { if (click) click(); }));
    }

private:
    void choose (int) override {}
    std::function<void()> click;
};
