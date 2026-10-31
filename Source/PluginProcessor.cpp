#include "PluginProcessor.h"
#include "PluginEditor.h"

DualLoudnessProcessor::DualLoudnessProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "DualLoudnessComp", params::makeLayout())
{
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
    setLatencySamples (core.latencySamples());
}

void DualLoudnessProcessor::reset()
{
    core.reset();
}

void DualLoudnessProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numChannels = juce::jmin (buffer.getNumChannels(), getTotalNumInputChannels());
    for (int c = numChannels; c < buffer.getNumChannels(); ++c)
        buffer.clear (c, 0, buffer.getNumSamples());

    core.setSettings (reader.read());
    core.process (buffer.getArrayOfWritePointers(), numChannels, buffer.getNumSamples());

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
