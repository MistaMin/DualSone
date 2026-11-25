#pragma once

#include <JuceHeader.h>
#include "Params.h"
#include "dsp/LevelMeter.h"
#include "dsp/History.h"
#include "dsp/ReadoutWindow.h"
#include <goodlookinui/Spectrum.h>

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

    // The look saved with the session (theme::Skin index, -1 when none is known yet). The editor reads and writes only
    // this; it moves to and from the saved tree in get/setStateInformation, which hosts may call on any thread.
    std::atomic<int> sessionSkin { -1 };
    static inline const juce::Identifier skinProperty { "skin" };

    // Meters for the editor (audio thread writes, message thread reads). loudness and crest are over the last 2 s.
    std::atomic<float> slowGr { 0.0f }, fastGr { 0.0f }, loudness { -100.0f }, crest { -100.0f };
    std::atomic<float> autoGainDb { 0.0f };   // the autogain applied now (0 dB when off)

    // Input and output levels per channel (ArcVu ballistics): VU reading, peak lamp, held PEAK number.
    struct Levels { std::atomic<float> vu[2], peak[2], value[2]; };
    Levels inputLevels, outputLevels;

    // Level and gain-reduction history for the waterfall window (one point per 5 ms).
    dlc::HistoryRing history;

    // Audio for the 3D waterfall's spectra (mono): the input delayed by the latency, and the output, so a slice of
    // each describes the same moment. The FFT runs on the UI thread, only while the window is open.
    goodlookinui::spectrum::SampleRing spectrumIn, spectrumOut;

private:
    void run (juce::AudioBuffer<float>&, const dlc::Settings&);
    void publish (int numChannels, float blockSlow, float blockFast);   // meters to the atomics the editor reads

    dlc::DualLoudnessCore core;
    dlc::LevelMeter inputMeter, outputMeter;
    dlc::ReadoutWindow readout;   // LOUDNESS (2 s energy mean) and CREST (2 s max) readouts
    dlc::HistoryBuilder historyBuilder;
    static constexpr int scratchSize = 2048;
    std::vector<float> slowTrace, fastTrace, monoIn, inGain, inL, inR;   // inL/inR: the input after Input gain
    dlc::DelayLine<float> monoDelay;
    params::Reader reader { state };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DualLoudnessProcessor)
};
