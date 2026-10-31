#pragma once

#include <JuceHeader.h>
#include "Params.h"
#include "dsp/LevelMeter.h"

class DualLoudnessProcessor : public juce::AudioProcessor
{
public:
    DualLoudnessProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState state;

    // Meters for the editor (audio thread writes, message thread reads).
    std::atomic<float> slowGr { 0.0f }, fastGr { 0.0f }, loudness { -100.0f }, crest { -100.0f };

    // Input and output levels per channel (ArcVu ballistics): VU reading, peak lamp, held PEAK number.
    struct Levels { std::atomic<float> vu[2], peak[2], value[2]; };
    Levels inputLevels, outputLevels;

private:
    void run (juce::AudioBuffer<float>&, const dlc::Settings&);

    dlc::DualLoudnessCore core;
    dlc::LevelMeter inputMeter, outputMeter;
    params::Reader reader { state };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DualLoudnessProcessor)
};
