#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "UI/ArcWell.h"
#include "UI/Controls.h"
#include "UI/Waterfall.h"

class DualLoudnessEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DualLoudnessEditor (DualLoudnessProcessor&);
    ~DualLoudnessEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override { background = {}; }

    // The embedded GoodLookinUI design: one knob item per float parameter, keyed by parameter ID.
    static std::map<std::string, glui::Item> designItems();

    // The look: saved in the session (a state property, not a host parameter); new instances start with the
    // look last chosen on this machine.
    void setSkin (theme::Skin, bool rememberOnThisMachine = true);
    theme::Skin getSkin() const { return look->skin; }

    // The waterfall window (level and gain-reduction history). The view collects history while closed.
    void setWaterfallOpen (bool);
    bool isWaterfallOpen() const { return waterfallWindow != nullptr && waterfallWindow->isVisible(); }
    WaterfallView& getWaterfallView() { return waterfallView; }

private:
    struct Section
    {
        juce::String group, title, subtitle;
        juce::Rectangle<int> bounds;
    };

    void timerCallback() override;
    void applyLook();
    void paintStatic (juce::Graphics&);
    const Section& sectionFor (const juce::String& group) const;
    bool paramOn (const char* id) const { return owner.state.getRawParameterValue (id)->load() > 0.5f; }

    DualLoudnessProcessor& owner;
    const theme::Look* look = &theme::look (theme::Skin::cyber);
    std::vector<Section> sections;
    std::vector<std::pair<juce::String, juce::Rectangle<int>>> captions;   // small labels beside key banks

    std::vector<std::unique_ptr<NeonKnob>> knobs;
    std::vector<std::unique_ptr<NeonToggle>> toggles;
    std::vector<std::unique_ptr<KeyBank>> banks;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliderAttachments;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttonAttachments;
    std::unique_ptr<SkinSwitch> skinSwitch;
    std::unique_ptr<WindowButton> waterfallButton;

    ArcWell inWell { "INPUT", -40.0f, 4.0f, false, "PEAK", { -40, -30, -20, -12, -6, 0, 4 } };
    ArcWell grWell { "GAIN REDUCTION", -24.0f, 0.0f, true, "GR", { -24, -18, -12, -9, -6, -3, 0 } };
    ArcWell outWell { "OUTPUT", -40.0f, 4.0f, false, "PEAK", { -40, -30, -20, -12, -6, 0, 4 } };
    juce::Rectangle<int> header, readoutArea;   // only the readouts repaint at 30 Hz

    WaterfallView waterfallView;                       // declared before the window, destroyed after it
    std::unique_ptr<WaterfallWindow> waterfallWindow;

    juce::Image background;   // backdrop, plates and titles, drawn once per look and size
    float backgroundScale = 0.0f;

    // display state (message thread only)
    float shownSlow = 0.0f, shownFast = 0.0f, deepSlow = 0.0f, deepFast = 0.0f;
    int deepSlowAge = 0, deepFastAge = 0;
    float loudness = -200.0f, crest = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DualLoudnessEditor)
};
