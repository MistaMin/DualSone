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
    readout.prepare (sampleRate);
    historyBuilder.prepare (sampleRate, core.latencySamples());
    monoDelay.prepare (core.latencySamples());
    for (auto* v : { &inMag, &slowTrace, &fastTrace, &monoIn })
        v->assign ((size_t) scratchSize, 0.0f);
    inSq.assign ((size_t) scratchSize, 0.0);
    setLatencySamples (core.latencySamples());
}

void DualLoudnessProcessor::reset()
{
    core.reset();
    inputMeter.reset();
    outputMeter.reset();
    historyBuilder.reset();
}

void DualLoudnessProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    run (buffer, reader.read());
}

void DualLoudnessProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    // Bypass keeps the reported latency, so the host's compensation still lines up (JUCE's default
    // passes the audio undelayed, 45 ms early). It crossfades to the delayed dry signal over 20 ms, and
    // the detectors keep running so leaving bypass starts from a settled state. Autogain and Delta glide
    // out too; the autogain measurement is frozen, so leaving bypass finds it where it was.
    auto settings = reader.read();
    settings.mix = 0.0f;
    settings.outputDb = 0.0f;
    settings.inputDb = 0.0f;
    settings.autoGain = false;
    settings.delta = false;
    settings.learnAutoGain = false;
    run (buffer, settings);
}

void DualLoudnessProcessor::run (juce::AudioBuffer<float>& buffer, const dlc::Settings& settings)
{
    juce::ScopedNoDenormals noDenormals;

    const int numChannels = juce::jmin (buffer.getNumChannels(), getTotalNumInputChannels());
    for (int c = numChannels; c < buffer.getNumChannels(); ++c)
        buffer.clear (c, 0, buffer.getNumSamples());

    core.setSettings (settings);
    float blockSlow = 0.0f, blockFast = 0.0f;

    // in chunks that fit the preallocated scratch, so any host block size works without allocating
    for (int start = 0; start < buffer.getNumSamples(); start += scratchSize)
    {
        const int n = juce::jmin (scratchSize, buffer.getNumSamples() - start);
        float* ch[2] = { buffer.getWritePointer (0, start), buffer.getWritePointer (juce::jmax (0, juce::jmin (1, numChannels - 1)), start) };

        core.applyInputGain (ch, numChannels, n);
        inputMeter.process (ch, numChannels, n);
        for (int i = 0; i < n; ++i)
        {
            float mag = 0.0f;
            double sq = 0.0;
            for (int c = 0; c < numChannels; ++c)
            {
                mag = juce::jmax (mag, std::abs (ch[c][i]));
                sq += (double) ch[c][i] * ch[c][i];
            }
            inMag[(size_t) i] = mag;
            inSq[(size_t) i] = sq;
            float mono = 0.0f;
            for (int c = 0; c < numChannels; ++c)
                mono += ch[c][i];
            monoIn[(size_t) i] = monoDelay.push (mono / (float) juce::jmax (1, numChannels), core.latencySamples());
        }

        dlc::Trace trace {};
        trace.slowGainDb = slowTrace.data();
        trace.fastGainDb = fastTrace.data();
        core.process (ch, numChannels, n, &trace);
        outputMeter.process (ch, numChannels, n);
        const float* delayedInput = monoIn.data();
        spectrumIn.push (&delayedInput, 1, n);
        spectrumOut.push (ch, numChannels, n);
        blockSlow = juce::jmin (blockSlow, core.meterSlowGr);
        blockFast = juce::jmin (blockFast, core.meterFastGr);
        readout.add (core.meterLoudness, core.meterCrest, n);

        for (int i = 0; i < n; ++i)
        {
            float mag = 0.0f;
            double sq = 0.0;
            for (int c = 0; c < numChannels; ++c)
            {
                mag = juce::jmax (mag, std::abs (ch[c][i]));
                sq += (double) ch[c][i] * ch[c][i];
            }
            historyBuilder.add (inMag[(size_t) i], inSq[(size_t) i], mag, sq, slowTrace[(size_t) i], fastTrace[(size_t) i], numChannels, history);
        }
    }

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

    slowGr.store (blockSlow);
    fastGr.store (blockFast);
    loudness.store (readout.loudness());
    crest.store (readout.crest());
    autoGainDb.store (core.meterAutoGainDb);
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
