#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "UI/ArcWell.h"
#include "UI/Controls.h"

class DualLoudnessEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DualLoudnessEditor (DualLoudnessProcessor&);
    ~DualLoudnessEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override {}

    // The embedded GoodLookinUI design: one knob item per float parameter, keyed by parameter ID.
    static std::map<std::string, glui::Item> designItems();

private:
    struct Section
    {
        juce::String group, title, subtitle;
        juce::Rectangle<int> bounds;
        juce::Colour accent;
    };

    void timerCallback() override;
    const Section& sectionFor (const juce::String& group) const;
    bool paramOn (const char* id) const { return owner.state.getRawParameterValue (id)->load() > 0.5f; }

    DualLoudnessProcessor& owner;
    std::vector<Section> sections;
    std::vector<std::pair<juce::String, juce::Rectangle<int>>> captions;   // small labels beside key banks

    std::vector<std::unique_ptr<NeonKnob>> knobs;
    std::vector<std::unique_ptr<NeonToggle>> toggles;
    std::vector<std::unique_ptr<KeyBank>> banks;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliderAttachments;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttonAttachments;

    ArcWell inWell { "INPUT", -40.0f, 4.0f, false, "PEAK", { -40, -30, -20, -12, -6, 0, 4 } };
    ArcWell grWell { "GAIN REDUCTION", -24.0f, 0.0f, true, "GR", { -24, -18, -12, -9, -6, -3, 0 } };
    ArcWell outWell { "OUTPUT", -40.0f, 4.0f, false, "PEAK", { -40, -30, -20, -12, -6, 0, 4 } };
    juce::Rectangle<int> header, readoutArea;   // only the readouts repaint at 30 Hz

    // display state (message thread only)
    float shownSlow = 0.0f, shownFast = 0.0f, deepSlow = 0.0f, deepFast = 0.0f;
    int deepSlowAge = 0, deepFastAge = 0;
    float loudness = -200.0f, crest = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DualLoudnessEditor)
};
