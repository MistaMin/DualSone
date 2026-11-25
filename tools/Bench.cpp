// dlc_bench <rate> <block> [seconds] [mode] [windowEvery]: times DualLoudnessProcessor::processBlock as a host runs it
// (core, meters, spectrum and history taps), stereo, on noise bursts that keep both engines working.
// windowEvery > 0 steps the Slow Window parameter (200 ms -> 3 s -> 400 ms -> 3 s ...) every that many blocks, set
// between blocks as a host's automation would be, so the blocks that apply a window change are timed too.
// Prints the average, 99th / 99.9th percentile and worst block time, deadline misses and non-finite samples.

#include "PluginProcessor.h"
#include <algorithm>
#include <chrono>

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 3)
    {
        std::printf ("usage: dlc_bench <rate> <block> [seconds=20] [mode 0-3] [windowEvery blocks, 0 = off]\n");
        return 2;
    }
    char* end = nullptr;
    auto number = [&end] (const char* s, double lo, double hi, double& v)
    {
        v = std::strtod (s, &end);
        return end != s && *end == '\0' && std::isfinite (v) && v >= lo && v <= hi;
    };
    double rate = 0, blockArg = 0, seconds = 20.0, modeArg = 0, everyArg = 0;
    if (! number (argv[1], 8000.0, 768000.0, rate) || ! number (argv[2], 1.0, 65536.0, blockArg)
        || (argc > 3 && ! number (argv[3], 0.01, 3600.0, seconds)) || (argc > 4 && ! number (argv[4], 0.0, 3.0, modeArg))
        || (argc > 5 && ! number (argv[5], 0.0, 1.0e6, everyArg)))
    {
        std::printf ("invalid argument: rate 8000-768000 Hz, block 1-65536, seconds 0.01-3600, mode 0-3, windowEvery >= 0\n");
        return 2;
    }
    const int block = (int) blockArg, windowEvery = (int) everyArg;

    DualLoudnessProcessor p;
    p.setPlayConfigDetails (2, 2, rate, block);
    p.prepareToPlay (rate, block);
    auto setParam = [&] (const char* id, float v) { auto* q = p.state.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    setParam ("threshold", -30.0f);
    setParam ("mode", (float) (int) modeArg);

    juce::AudioBuffer<float> buffer (2, block);
    juce::MidiBuffer midi;
    juce::Random random (11);
    const int blocks = juce::jmax (1, (int) (seconds * rate / block));
    const int warmUp = (int) (1.0 * rate / block);
    const double deadlineMs = 1000.0 * block / rate;
    std::vector<double> times;
    times.reserve ((size_t) blocks);
    int misses = 0, nonFinite = 0;
    long long n = 0;
    const float windows[] = { 0.0f, 2.0f, 1.0f, 2.0f };   // 200 ms -> 3 s (the longest move) -> 400 ms -> 3 s

    for (int b = 0; b < warmUp + blocks; ++b)
    {
        if (windowEvery > 0 && b % windowEvery == 0)
            setParam ("slowWindow", windows[(b / windowEvery) % 4]);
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
        times.push_back (ms);
        misses += ms > deadlineMs ? 1 : 0;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < block; ++i)
                nonFinite += std::isfinite (buffer.getSample (c, i)) ? 0 : 1;
    }

    double total = 0.0;
    for (double t : times)
        total += t;
    const double avg = total / (double) times.size();
    std::sort (times.begin(), times.end());
    auto pct = [&] (double q) { return times[(size_t) std::min ((double) times.size() - 1, q * (double) (times.size() - 1))]; };
    std::printf ("rate %.0f block %d seconds %.1f windowEvery %d\n", rate, block, seconds, windowEvery);
    std::printf ("process CPU: avg %.6f ms per block (%.3f %% of real time)\n", avg, 100.0 * avg / deadlineMs);
    std::printf ("block time: p99 %.4f ms, p99.9 %.4f ms, max %.4f ms (%.1f %% of the deadline)\n", pct (0.99), pct (0.999), times.back(),
                 100.0 * times.back() / deadlineMs);
    std::printf ("deadline %.4f ms: %d/%d\n", deadlineMs, misses, (int) times.size());
    std::printf ("nonfinite samples %d\n", nonFinite);
    return nonFinite == 0 ? 0 : 1;
}
