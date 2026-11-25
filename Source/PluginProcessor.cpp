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
    for (auto* v : { &slowTrace, &fastTrace, &monoIn, &inGain, &inL, &inR })
        v->assign ((size_t) scratchSize, 0.0f);
    setLatencySamples (core.latencySamples());
    reset();   // the display state and published meters start from scratch with the core
}

void DualLoudnessProcessor::reset()
{
    core.reset();
    inputMeter.reset();
    outputMeter.reset();
    historyBuilder.reset();
    readout.reset();
    monoDelay.reset();
    // The history and spectrum rings are left alone: they are single-producer/single-consumer, and the editor
    // reads them on another thread, so only it may move their read side.
    publish (juce::jlimit (1, 2, getTotalNumInputChannels()), 0.0f, 0.0f);
}

void DualLoudnessProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    run (buffer, reader.read());
}

void DualLoudnessProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    // Bypass keeps the reported latency, so the host's compensation still lines up (JUCE's default
    // passes the audio undelayed, 45 ms early). The core crossfades its whole output gain (compression, Input,
    // Output, Autogain, Delta) to the delayed dry signal over 20 ms, and the detectors keep running with every
    // setting, so leaving bypass starts from a settled state. The autogain measurement is frozen, so leaving
    // bypass finds it where it was.
    auto settings = reader.read();
    settings.bypass = true;
    settings.learnAutoGain = false;
    run (buffer, settings);
}

void DualLoudnessProcessor::run (juce::AudioBuffer<float>& buffer, const dlc::Settings& settings)
{
    juce::ScopedNoDenormals noDenormals;

    // Mono or stereo (isBusesLayoutSupported); extra channels a host passes are silenced, never read.
    const int numChannels = juce::jmin (buffer.getNumChannels(), getTotalNumInputChannels(), 2);
    for (int c = juce::jmax (0, numChannels); c < buffer.getNumChannels(); ++c)
        buffer.clear (c, 0, buffer.getNumSamples());
    if (numChannels <= 0 || buffer.getNumSamples() == 0)
        return;   // nothing heard: the meters keep their last reading

    core.setSettings (settings);
    float blockSlow = 0.0f, blockFast = 0.0f;

    // in chunks that fit the preallocated scratch, so any host block size works without allocating
    for (int start = 0; start < buffer.getNumSamples(); start += scratchSize)
    {
        const int n = juce::jmin (scratchSize, buffer.getNumSamples() - start);
        float* ch[2] = { buffer.getWritePointer (0, start), buffer.getWritePointer (numChannels - 1, start) };
        float* in[2] = { inL.data(), numChannels > 1 ? inR.data() : inL.data() };
        for (int c = 0; c < numChannels; ++c)
            std::copy (ch[c], ch[c] + n, in[c]);

        dlc::Trace trace {};
        trace.slowGainDb = slowTrace.data();
        trace.fastGainDb = fastTrace.data();
        trace.inputGain = inGain.data();
        core.process (ch, numChannels, n, &trace);

        // The input after Input gain, as the detectors heard it, for the INPUT meter, the waterfall and the spectrum.
        for (int c = 0; c < numChannels; ++c)
            for (int i = 0; i < n; ++i)
                in[c][i] *= inGain[(size_t) i];
        inputMeter.process (in, numChannels, n);
        outputMeter.process (ch, numChannels, n);
        for (int i = 0; i < n; ++i)
        {
            float mag = 0.0f, outMag = 0.0f, mono = 0.0f;
            double sq = 0.0, outSq = 0.0;
            for (int c = 0; c < numChannels; ++c)
            {
                mag = juce::jmax (mag, std::abs (in[c][i]));
                sq += (double) in[c][i] * in[c][i];
                mono += in[c][i];
                outMag = juce::jmax (outMag, std::abs (ch[c][i]));
                outSq += (double) ch[c][i] * ch[c][i];
            }
            monoIn[(size_t) i] = monoDelay.push (mono / (float) numChannels, core.latencySamples());
            historyBuilder.add (mag, sq, outMag, outSq, slowTrace[(size_t) i], fastTrace[(size_t) i], numChannels, history);
        }
        const float* delayedInput = monoIn.data();
        spectrumIn.push (&delayedInput, 1, n);
        spectrumOut.push (ch, numChannels, n);
        blockSlow = juce::jmin (blockSlow, core.meterSlowGr);
        blockFast = juce::jmin (blockFast, core.meterFastGr);
        readout.add (core.meterLoudness, core.meterCrest, n);
    }
    publish (numChannels, blockSlow, blockFast);
}

void DualLoudnessProcessor::publish (int numChannels, float blockSlow, float blockFast)
{
    auto levels = [numChannels] (const dlc::LevelMeter& m, Levels& out)
    {
        for (int c = 0; c < 2; ++c)
        {
            const int src = juce::jmin (c, numChannels - 1);   // mono shows on both rows
            out.vu[c].store (m.vuDb (src));
            out.peak[c].store (m.peakDb (src));
            out.value[c].store (m.valueDb (src));
        }
    };
    levels (inputMeter, inputLevels);
    levels (outputMeter, outputLevels);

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
    auto tree = state.copyState();
    if (const int skin = sessionSkin.load(); skin >= 0)
        tree.setProperty (skinProperty, skin, nullptr);
    if (auto xml = tree.createXml())
        copyXmlToBinary (*xml, destData);
}

void DualLoudnessProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            const auto skin = tree.getProperty (skinProperty);
            sessionSkin.store (skin.isVoid() ? -1 : (int) skin);   // older sessions have none: the editor keeps its look
            tree.removeProperty (skinProperty, nullptr);
            state.replaceState (tree);
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DualLoudnessProcessor();
}
