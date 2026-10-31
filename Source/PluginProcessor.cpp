#include "PluginProcessor.h"
#include "PluginEditor.h"

DualLoudnessProcessor::DualLoudnessProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "DualLoudnessComp", params::makeLayout())
{
    for (auto* levels : { &inputLevels, &outputLevels })
        for (int c = 0; c < 2; ++c)
        {
            levels->vu[c].store (-200.0f);
            levels->peak[c].store (-200.0f);
            levels->value[c].store (-200.0f);
        }
}

bool DualLoudnessProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void DualLoudnessProcessor::prepareToPlay (double sampleRate, int)
{
    core.setSettings (reader.read());
    core.prepare (sampleRate, juce::jmax (1, getTotalNumOutputChannels()));
    inputMeter.prepare (sampleRate, 2);
    outputMeter.prepare (sampleRate, 2);
    setLatencySamples (core.latencySamples());
}

void DualLoudnessProcessor::reset()
{
    core.reset();
    inputMeter.reset();
    outputMeter.reset();
}

void DualLoudnessProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    run (buffer, reader.read());
}

void DualLoudnessProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    // Bypass keeps the reported latency, so the host's compensation still lines up (JUCE's default
    // passes the audio undelayed, 45 ms early). It crossfades to the delayed dry signal over 20 ms, and
    // the detectors keep running so leaving bypass starts from a settled state.
    auto settings = reader.read();
    settings.mix = 0.0f;
    settings.outputDb = 0.0f;
    run (buffer, settings);
}

void DualLoudnessProcessor::run (juce::AudioBuffer<float>& buffer, const dlc::Settings& settings)
{
    juce::ScopedNoDenormals noDenormals;

    const int numChannels = juce::jmin (buffer.getNumChannels(), getTotalNumInputChannels());
    for (int c = numChannels; c < buffer.getNumChannels(); ++c)
        buffer.clear (c, 0, buffer.getNumSamples());

    inputMeter.process (buffer.getArrayOfReadPointers(), numChannels, buffer.getNumSamples());
    core.setSettings (settings);
    core.process (buffer.getArrayOfWritePointers(), numChannels, buffer.getNumSamples());
    outputMeter.process (buffer.getArrayOfReadPointers(), numChannels, buffer.getNumSamples());

    auto publish = [numChannels] (const dlc::LevelMeter& m, Levels& out)
    {
        for (int c = 0; c < 2; ++c)
        {
            const int src = juce::jmin (c, numChannels - 1);   // mono shows on both rows
            out.vu[c].store (m.vuDb (src));
            out.peak[c].store (m.peakDb (src));
            out.value[c].store (m.valueDb (src));
        }
    };
    publish (inputMeter, inputLevels);
    publish (outputMeter, outputLevels);

    slowGr.store (core.meterSlowGr);
    fastGr.store (core.meterFastGr);
    loudness.store (core.meterLoudness);
    crest.store (core.meterCrest);
}

juce::AudioProcessorEditor* DualLoudnessProcessor::createEditor()
{
    return new DualLoudnessEditor (*this);
}

void DualLoudnessProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = state.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void DualLoudnessProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DualLoudnessProcessor();
}
