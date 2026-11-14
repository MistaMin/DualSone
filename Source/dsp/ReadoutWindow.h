#pragma once

// The LOUDNESS and CREST readouts: measured over the last 2 s on the audio thread (like ArcVu's ballistics, not
// on the screen's frame rate), so the numbers are readable instead of following every 400 ms window.
//   Loudness: energy mean of the slow loudness over 2 s, skipping silence (BS.1770 absolute gate, -70 LUFS),
//             between EBU momentary (0.4 s) and short-term (3 s).
//   Crest:    the highest crest of the last 2 s: crest is how far the hits stand out, so it holds the hits
//             instead of averaging them with the gaps between them.
// Fixed storage, no allocation after prepare(); any block size.

#include <algorithm>
#include <array>
#include <cmath>

namespace dlc
{

class ReadoutWindow
{
public:
    static constexpr double windowSeconds = 2.0;
    static constexpr int numBins = 40;   // 50 ms each
    static constexpr float gateLufs = -70.0f;

    void prepare (double sampleRate)
    {
        binSamples = std::max (1, (int) std::lround (sampleRate * windowSeconds / numBins));
        reset();
    }

    void reset()
    {
        bins.fill ({});
        current = 0;
    }

    // One chunk of `samples` samples: the slow loudness (LUFS) and the crest (dB) the core measured for it.
    void add (float loudnessLufs, float crestDb, int samples) noexcept
    {
        while (samples > 0)
        {
            auto& b = bins[(size_t) current];
            const int take = std::min (samples, binSamples - b.samples);
            if (std::isfinite (loudnessLufs) && loudnessLufs > gateLufs)
            {
                b.energy += std::pow (10.0, 0.1 * loudnessLufs) * take;
                b.heard += take;
            }
            if (std::isfinite (crestDb))
                b.crest = std::max (b.crest, crestDb);
            b.samples += take;
            samples -= take;
            if (b.samples >= binSamples)
            {
                current = (current + 1) % numBins;
                bins[(size_t) current] = {};
            }
        }
    }

    // -200 when nothing above the gate was heard in the window.
    float loudness() const noexcept
    {
        double energy = 0.0, heard = 0.0;
        for (const auto& b : bins)
        {
            energy += b.energy;
            heard += b.heard;
        }
        return heard > 0.0 && energy > 0.0 ? (float) (10.0 * std::log10 (energy / heard)) : -200.0f;
    }

    float crest() const noexcept
    {
        float c = -100.0f;
        for (const auto& b : bins)
            c = std::max (c, b.crest);
        return c;
    }

private:
    struct Bin { double energy = 0.0; double heard = 0.0; float crest = -100.0f; int samples = 0; };
    std::array<Bin, numBins> bins {};
    int current = 0, binSamples = 2400;
};

} // namespace dlc
