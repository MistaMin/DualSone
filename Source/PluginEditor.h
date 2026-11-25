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

    // The waterfall window: a 3D spectral waterfall (default) or the 2D level history. The 2D history collects
    // while the window is closed; spectra are analysed only while the 3D view is on screen (or `force`).
    void setWaterfallOpen (bool);
    bool isWaterfallOpen() const { return waterfallWindow != nullptr && waterfallWindow->isVisible(); }
    WaterfallPanel& getWaterfall() { return waterfall; }
    void updateWaterfall (bool force = false);

    // The LOUDNESS readout's unit: LUFS with the K-weighted detector, dB with the flat one (the same BS.1770
    // formula without K-weighting, so not LUFS, and not dBFS RMS either: channels are summed).
    const char* loudnessUnit() const { return paramOn ("detector") ? "dB" : "LUFS"; }
    // What the CREST and LATENCY readouts show now (crest below -99: not measured, drawn as dashes).
    float shownCrest() const { return crest; }
    float shownLatencyMs() const { return latency; }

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
    std::unique_ptr<CallbackKeys> skinSwitch;
    std::unique_ptr<WindowButton> waterfallButton;

    ArcWell inWell { "INPUT", -40.0f, 4.0f, false, "PEAK", { -40, -30, -20, -12, -6, 0, 4 } };
    ArcWell grWell { "GAIN REDUCTION", -24.0f, 0.0f, true, "GR", { -24, -18, -12, -9, -6, -3, 0 } };
    ArcWell outWell { "OUTPUT", -40.0f, 4.0f, false, "PEAK", { -40, -30, -20, -12, -6, 0, 4 } };
    juce::Rectangle<int> header, readoutArea, autoGainArea;   // only the readouts repaint at 30 Hz

    WaterfallPanel waterfall;                          // declared before the window, destroyed after it
    std::unique_ptr<WaterfallWindow> waterfallWindow;
    goodlookinui::spectrum::Analyser inAnalyser, outAnalyser;
    std::vector<float> inColumns, outColumns, smoothScratch, rawColumns;
    std::vector<double> smoothPrefix;
    float sliceSlow = 0.0f, sliceTotal = 0.0f;

    juce::Image background;   // backdrop, plates and titles, drawn once per look and size
    float backgroundScale = 0.0f;

    // display state (message thread only)
    float shownSlow = 0.0f, shownFast = 0.0f, deepSlow = 0.0f, deepFast = 0.0f;
    int deepSlowAge = 0, deepFastAge = 0;
    float loudness = -200.0f, crest = -100.0f, latency = 0.0f, autoGain = 0.0f;
    bool autoGainShownOn = false, rmsShown = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DualLoudnessEditor)
};
