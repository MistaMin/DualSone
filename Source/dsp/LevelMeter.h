#pragma once

// Input and output level metering with ArcVu's ballistics (ArcVu dsp/src/lib.rs, MIT, same author):
// - the VU reading is a second-order mechanical model (natural frequency 14 rad/s, damping 0.82) driven by
//   the rectified signal scaled so a sine reads its RMS, as in IEC 60268-17;
// - the peak lamp holds the sample peak for 3 s, then falls with a 1.6 s time constant (8.7 dB in 1.6 s);
// - the PEAK number holds the highest sample peak for 5 s.
// State is double precision (at high sample rates a float model loses its small per-sample steps).

#include <algorithm>
#include <cmath>
#include <vector>

namespace dlc
{

class LevelMeter
{
public:
    static constexpr double naturalFrequency = 14.0;
    static constexpr double damping = 0.82;
    static constexpr double sineToRms = 3.14159265358979323846 / (2.0 * 1.41421356237309504880);
    static constexpr double peakHoldSeconds = 3.0;
    static constexpr double peakReleaseSeconds = 1.6;
    static constexpr double valueHoldSeconds = 5.0;

    void prepare (double sampleRate, int maxChannels)
    {
        dt = 1.0 / sampleRate;
        release = std::exp (-dt / peakReleaseSeconds);
        channels.assign ((size_t) std::max (1, maxChannels), {});
    }

    void reset() { std::fill (channels.begin(), channels.end(), Channel {}); }

    void process (const float* const* audio, int numChannels, int numSamples) noexcept
    {
        const int n = std::min (numChannels, (int) channels.size());
        for (int c = 0; c < n; ++c)
        {
            auto& s = channels[(size_t) c];
            for (int i = 0; i < numSamples; ++i)
            {
                const double sample = audio[c][i];
                const double mag = std::isfinite (sample) ? std::abs (sample) : 0.0;
                const double accel = naturalFrequency * naturalFrequency * (mag * sineToRms - s.x)
                                   - 2.0 * damping * naturalFrequency * s.v;
                s.v += accel * dt;
                s.x = std::max (s.x + s.v * dt, 1.0e-9);

                if (mag >= s.peak) { s.peak = mag; s.hold = peakHoldSeconds; }
                else if (s.hold > 0.0) s.hold = std::max (0.0, s.hold - dt);
                else s.peak = std::max (s.peak * release, mag);

                if (mag >= s.value) { s.value = mag; s.valueHold = valueHoldSeconds; }
                else if (s.valueHold > 0.0) s.valueHold = std::max (0.0, s.valueHold - dt);
                else s.value = mag;
            }
        }
    }

    float vuDb (int c) const noexcept { return toDb (at (c).x); }
    float peakDb (int c) const noexcept { return toDb (at (c).peak); }
    float valueDb (int c) const noexcept { return toDb (at (c).value); }

private:
    struct Channel { double x = 1.0e-9, v = 0.0, peak = 0.0, hold = 0.0, value = 0.0, valueHold = 0.0; };

    const Channel& at (int c) const noexcept { return channels[(size_t) std::clamp (c, 0, (int) channels.size() - 1)]; }
    static float toDb (double v) noexcept { return v > 1.0e-10 ? (float) (20.0 * std::log10 (v)) : -200.0f; }

    std::vector<Channel> channels;
    double dt = 1.0 / 48000.0, release = 1.0;
};

} // namespace dlc
