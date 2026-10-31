// dlc_bench <rate> <block> [seconds] [mode]: times DualLoudnessProcessor::processBlock as a host runs it
// (core, meters, spectrum and history taps), stereo, on noise bursts that keep both engines working.
// Prints "process CPU: avg <ms> ms per block", "deadline <ms> ms: <misses>/<blocks>", "nonfinite samples <n>".

#include "PluginProcessor.h"
#include <chrono>

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 3)
    {
        std::printf ("usage: dlc_bench <rate> <block> [seconds=20] [mode 0-3]\n");
        return 2;
    }
    const double rate = std::atof (argv[1]);
    const int block = std::atoi (argv[2]);
    const double seconds = argc > 3 ? std::atof (argv[3]) : 20.0;

    DualLoudnessProcessor p;
    p.setPlayConfigDetails (2, 2, rate, block);
    p.prepareToPlay (rate, block);
    auto setParam = [&] (const char* id, float v) { auto* q = p.state.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    setParam ("threshold", -30.0f);
    if (argc > 4)
        setParam ("mode", (float) std::atoi (argv[4]));

    juce::AudioBuffer<float> buffer (2, block);
    juce::MidiBuffer midi;
    juce::Random random (11);
    const int blocks = (int) (seconds * rate / block);
    const int warmUp = (int) (1.0 * rate / block);
    const double deadlineMs = 1000.0 * block / rate;
    double totalMs = 0.0;
    int misses = 0, nonFinite = 0;
    long long n = 0;

    for (int b = 0; b < warmUp + blocks; ++b)
    {
        for (int i = 0; i < block; ++i, ++n)
        {
            const float level = (n / (long long) (rate * 0.25)) % 4 == 0 ? 0.9f : 0.15f;
            const float v = (random.nextFloat() * 2.0f - 1.0f) * level;
            buffer.setSample (0, i, v);
            buffer.setSample (1, i, 0.7f * v + 0.3f * (random.nextFloat() * 2.0f - 1.0f) * level);
        }
        const auto t0 = std::chrono::steady_clock::now();
        p.processBlock (buffer, midi);
        const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
        if (b < warmUp)
            continue;
        totalMs += ms;
        misses += ms > deadlineMs ? 1 : 0;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < block; ++i)
                nonFinite += std::isfinite (buffer.getSample (c, i)) ? 0 : 1;
    }

    const double avg = totalMs / blocks;
    std::printf ("rate %.0f block %d seconds %.1f\n", rate, block, seconds);
    std::printf ("process CPU: avg %.6f ms per block (%.3f %% of real time)\n", avg, 100.0 * avg / deadlineMs);
    std::printf ("deadline %.4f ms: %d/%d\n", deadlineMs, misses, blocks);
    std::printf ("nonfinite samples %d\n", nonFinite);
    return nonFinite == 0 ? 0 : 1;
}
