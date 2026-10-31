#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

class DualLoudnessEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DualLoudnessEditor (DualLoudnessProcessor&);
    ~DualLoudnessEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Control
    {
        const params::Def* def = nullptr;
        std::unique_ptr<juce::Component> widget;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> button;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> combo;
    };

    void timerCallback() override;

    DualLoudnessProcessor& owner;
    juce::LookAndFeel_V4 lnf;
    std::vector<std::unique_ptr<Control>> controls;
    juce::StringArray groups;
    std::vector<juce::Rectangle<int>> groupBounds;
    juce::Rectangle<int> meterArea;

    // Displayed meter values (GR falls instantly, recovers at a fixed rate).
    float shownSlowGr = 0.0f, shownFastGr = 0.0f, shownLoudness = -100.0f, shownCrest = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DualLoudnessEditor)
};
