#pragma once

// Dual-engine loudness compressor with a phase-clean audio path.
//
// Audio path:  out[n] = x[n - latency] * input[n - latency] * (mix * g[n] + (1 - mix)) * output * autogain
//   Delta:      out[n] = x[n - latency] * input[n - latency] * (1 - (mix * g[n] + (1 - mix)))
//   With Autogain on the input factor is left out: Input is drive at constant loudness.
//   Host bypass crossfades the whole gain to exactly 1, the delayed input.
// Input is heard by the detectors at once and reaches the audio, like the gain reduction, `latency` samples
// later, so every gain lands on the audio it was computed for: no stage leads another by the latency.
// Nothing in the audio path is a filter, so the only thing the plugin does to phase
// is a pure delay. Everything else lives in the sidechain:
//
//   x --K-weighting (or flat)--> x^2 summed over channels (BS.1770 link)
//        |                                   |
//        | 5 ms centred mean (fast)          | 400 ms / 3 s mean (slow)
//        v                                   v
//      Lfast                               Lslow ----> slow gain computer -> attack/release one-pole -> gS
//        |                                   |          (frozen in pauses by a BS.1770-style relative gate)
//        +---- over = Lfast - max(ref + crest, threshold) <--+  ref = max(2 s hold of Lslow, longTerm)
//
// Lslow's window ends two fast windows in the past, so a transient is judged against what came before it.
//                    |
//              fast gain computer -> sliding min (H + W - 1 + 20 ms) -> release one-pole -> box (M) -> box (M) -> delay -> gF
//
// The fast path is the symmetric lookahead envelope: min-hold over H + W - 1 samples (W = fast window)
// followed by two box averages of M = (H + 1) / 2 samples. Every audio sample inside a 5 ms window
// gets at least that window's gain reduction, so the leading edge of a transient is treated like its
// body; an isolated hit produces a dip that ramps down over H samples, is at full depth for every
// sample of every window the hit triggered (plus 10 ms either side, the ripple hold), then ramps back
// up over H samples (plus the release).
// H is the Attack control. Lookahead < 100% delays the gain
// curve against the audio so transients pass before the gain falls, as in a classic compressor;
// the envelope keeps its symmetric shape, only its position moves.
//
// Modes: Parallel (above), Series (the slow engine hears the signal after the fast gain, so it depends
// on what the fast engine did), Fast-led (the fast engine compresses all level above threshold + crest
// and the slow engine hears what it left, so the fast engine does most of the work) and Mix (the
// average of the Parallel and Fast-led gains). All lanes always run; a mode is a blend of their gains.
// The fast engine's own reference always reads the input, so it never feeds back on itself.
//
// Latency is constant (it does not depend on Attack or Lookahead): the gain path takes up the
// difference with its own delay line.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <vector>

namespace dlc
{

inline float dbToGain (float db) noexcept { return std::pow (10.0f, db * 0.05f); }

// BS.1770 loudness of a channel-summed mean square (LUFS when the input was K-weighted).
inline float loudnessOf (double meanSquare) noexcept
{
    return -0.691f + 10.0f * (float) std::log10 (meanSquare + 1.0e-20);
}

// Soft-knee downward gain computer, all in dB; returns gain <= 0.
inline float gainComputer (float level, float threshold, float ratio, float knee) noexcept
{
    const float over = level - threshold;
    const float slope = 1.0f / ratio - 1.0f;

    if (2.0f * over <= -knee)
        return 0.0f;
    if (2.0f * std::abs (over) < knee)
        return slope * (over + 0.5f * knee) * (over + 0.5f * knee) / (2.0f * knee);
    return slope * over;
}

inline double onePoleCoeff (double seconds, double fs) noexcept
{
    return seconds <= 0.0 ? 0.0 : std::exp (-1.0 / (seconds * fs));
}

//==============================================================================
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double z1 = 0, z2 = 0;

    double process (double x) noexcept
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    void reset() noexcept { z1 = z2 = 0; }
};

// BS.1770 K-weighting (pre-filter shelf + RLB high-pass), derived from the analog prototype so it
// is correct at any sample rate; at 48 kHz it reproduces the coefficients published in BS.1770.
struct KWeighting
{
    Biquad shelf, highPass;

    void prepare (double fs) noexcept
    {
        const double pi = 3.14159265358979323846;
        {
            const double f0 = 1681.974450955533, gainDb = 3.999843853973347, q = 0.7071752369554196;
            const double k = std::tan (pi * f0 / fs);
            const double vh = std::pow (10.0, gainDb / 20.0);
            const double vb = std::pow (vh, 0.4996667741545416);
            const double a0 = 1.0 + k / q + k * k;
            shelf.b0 = (vh + vb * k / q + k * k) / a0;
            shelf.b1 = 2.0 * (k * k - vh) / a0;
            shelf.b2 = (vh - vb * k / q + k * k) / a0;
            shelf.a1 = 2.0 * (k * k - 1.0) / a0;
            shelf.a2 = (1.0 - k / q + k * k) / a0;
        }
        {
            const double f0 = 38.13547087602444, q = 0.5003270373238773;
            const double k = std::tan (pi * f0 / fs);
            const double a0 = 1.0 + k / q + k * k;
            highPass.b0 = 1.0;
            highPass.b1 = -2.0;
            highPass.b2 = 1.0;
            highPass.a1 = 2.0 * (k * k - 1.0) / a0;
            highPass.a2 = (1.0 - k / q + k * k) / a0;
        }
        reset();
    }

    double process (double x) noexcept { return highPass.process (shelf.process (x)); }
    void reset() noexcept { shelf.reset(); highPass.reset(); }
};

//==============================================================================
// Running mean over the last `len` samples. Length changes step one sample at a time in O(1),
// so the window can glide without losing its history. A second accumulator rebuilt every `len`
// samples replaces the running sum, so rounding drift never builds up.
class MovingMean
{
public:
    void prepare (int maxLength)
    {
        buf.assign ((size_t) maxLength + 1, 0.0);
        len = std::clamp (len, 1, maxLength);
        reset();
    }

    void reset() noexcept
    {
        std::fill (buf.begin(), buf.end(), 0.0);
        pos = 0;
        sum = fresh = 0.0;
        freshCount = 0;
    }

    int length() const noexcept { return len; }
    int maxLength() const noexcept { return (int) buf.size() - 1; }

    void setLength (int newLength) noexcept
    {
        newLength = std::clamp (newLength, 1, maxLength());
        if (newLength == len)
            return;   // keeps the fresh accumulator, so the drift rebuild below completes
        while (len < newLength) { ++len; sum += at (len); }   // bring an older sample back in
        while (len > newLength) { sum -= at (len); --len; }   // drop the oldest sample
        fresh = 0.0;
        freshCount = 0;
    }

    double push (double x) noexcept
    {
        const int size = (int) buf.size();
        buf[(size_t) pos] = x;
        int out = pos - len;
        if (out < 0)
            out += size;
        sum += x - buf[(size_t) out];
        pos = pos + 1 == size ? 0 : pos + 1;

        fresh += x;
        if (++freshCount == len)
        {
            sum = fresh;
            fresh = 0.0;
            freshCount = 0;
        }
        return sum / len;
    }

private:
    // The sample pushed k pushes ago (k = 1 is the newest).
    double at (int k) const noexcept
    {
        int i = pos - k;
        if (i < 0)
            i += (int) buf.size();
        return buf[(size_t) i];
    }

    std::vector<double> buf;
    int pos = 0, len = 1, freshCount = 0;
    double sum = 0.0, fresh = 0.0;
};

// Running means of one signal over the three Slow Window lengths at once, sharing one history: switching the
// window is a choice of sum, O(1) and exact, and the new window already holds what was heard. Each sum is rebuilt
// from a fresh accumulator every `len` samples, so rounding drift never builds up.
class SlowMeans
{
public:
    static constexpr int count = 3;

    void prepare (const int (&lengths)[count])
    {
        std::copy (std::begin (lengths), std::end (lengths), len);
        buf.assign ((size_t) *std::max_element (std::begin (len), std::end (len)) + 1, 0.0);
        reset();
    }

    void reset() noexcept
    {
        std::fill (buf.begin(), buf.end(), 0.0);
        pos = 0;
        std::fill (std::begin (sum), std::end (sum), 0.0);
        std::fill (std::begin (fresh), std::end (fresh), 0.0);
        std::fill (std::begin (freshCount), std::end (freshCount), 0);
    }

    void select (int index) noexcept { sel = std::clamp (index, 0, count - 1); }
    int length() const noexcept { return len[sel]; }
    int maxLength() const noexcept { return (int) buf.size() - 1; }

    double push (double x) noexcept
    {
        const int size = (int) buf.size();
        buf[(size_t) pos] = x;
        for (int k = 0; k < count; ++k)
        {
            int out = pos - len[k];
            if (out < 0)
                out += size;
            sum[k] += x - buf[(size_t) out];
            fresh[k] += x;
            if (++freshCount[k] == len[k])
            {
                sum[k] = fresh[k];
                fresh[k] = 0.0;
                freshCount[k] = 0;
            }
        }
        pos = pos + 1 == size ? 0 : pos + 1;
        return sum[sel] / len[sel];
    }

private:
    std::vector<double> buf;
    int len[count] = { 1, 1, 1 }, freshCount[count] = {}, pos = 0, sel = 0;
    double sum[count] = {}, fresh[count] = {};
};

// Minimum over the last `len` samples (monotonic deque in a fixed ring, O(1) amortised).
// For a maximum, push negated values.
class SlidingMin
{
public:
    void prepare (int maxLength)
    {
        cap = maxLength + 1;
        times.assign ((size_t) cap, 0);
        values.assign ((size_t) cap, 0.0f);
        len = std::clamp (len, 1, maxLength);
        reset();
    }

    void reset() noexcept { head = 0; count = 0; now = 0; }
    void setLength (int newLength) noexcept { len = std::clamp (newLength, 1, cap - 1); }

    float push (float v) noexcept
    {
        ++now;
        while (count > 0 && values[(size_t) back()] >= v)
            --count;
        const int slot = (head + count) % cap;
        times[(size_t) slot] = now;
        values[(size_t) slot] = v;
        ++count;
        while (times[(size_t) head] <= now - len)
        {
            head = head + 1 == cap ? 0 : head + 1;
            --count;
        }
        return values[(size_t) head];
    }

private:
    int back() const noexcept { return (head + count - 1) % cap; }

    std::vector<int64_t> times;
    std::vector<float> values;
    int cap = 1, head = 0, count = 0, len = 1;
    int64_t now = 0;
};

template <typename T>
class DelayLine
{
public:
    void prepare (int maxDelay) { buf.assign ((size_t) maxDelay + 1, T {}); pos = 0; }
    void reset() noexcept { std::fill (buf.begin(), buf.end(), T {}); pos = 0; }
    void fill (T v) noexcept { std::fill (buf.begin(), buf.end(), v); }

    // Writes x and returns the sample written `delay` pushes ago (delay 0 returns x).
    T push (T x, int delay) noexcept
    {
        const int size = (int) buf.size();
        buf[(size_t) pos] = x;
        int r = pos - delay;
        if (r < 0)
            r += size;
        pos = pos + 1 == size ? 0 : pos + 1;
        return buf[(size_t) r];
    }

private:
    std::vector<T> buf;
    int pos = 0;
};

//==============================================================================
// How the engines relate. Three gain lanes always run, and each mode is a blend of their gains (in dB):
//   Parallel: the slow engine hears the input; the fast engine works on crest (relative to loudness)
//   Series:   the slow engine hears the signal after the fast gain (fast -> slow)
//   Fast-led: the fast engine works on all level above threshold + crest; the slow engine hears what it left
//   Mix:      the average of the Parallel and Fast-led gains
// Because every lane is always running, switching modes is a short crossfade between finished gain
// curves: nothing has to warm up and nothing jumps.
enum class Mode { parallel, series, fastLed, mix };

struct ModeWeights { float parallel, series, fastLed; };

inline ModeWeights weightsFor (Mode m) noexcept
{
    switch (m)
    {
        case Mode::series:  return { 0.0f, 1.0f, 0.0f };
        case Mode::fastLed: return { 0.0f, 0.0f, 1.0f };
        case Mode::mix:     return { 0.5f, 0.0f, 0.5f };
        case Mode::parallel:
        default:            return { 1.0f, 0.0f, 0.0f };
    }
}

struct Settings
{
    bool kWeighted = true;           // false: flat RMS detector

    bool slowOn = true;
    float thresholdDb = -18.0f;      // LUFS (or dB RMS): slow engine threshold and fast engine floor
    float slowRatio = 2.0f;
    float slowAttackMs = 800.0f;
    float slowReleaseMs = 2500.0f;
    float slowWindowSeconds = 0.4f;  // 0.4 momentary (BS.1770), 3 short-term, 0.2 fast loudness

    bool fastOn = true;
    float fastCrestDb = 6.0f;        // fast threshold, in dB above the loudness reference
    float fastRatio = 3.0f;
    float fastAttackMs = 10.0f;      // symmetric ramp time
    float fastReleaseMs = 100.0f;
    float lookahead = 1.0f;          // 1: full depth at the peak, 0: gain starts falling at the peak

    Mode mode = Mode::parallel;

    float mix = 1.0f;
    float outputDb = 0.0f;
    float inputDb = 0.0f;            // input gain: the detectors hear it at once, the audio when it plays
    bool bypass = false;             // host bypass: glides to the delayed input; the detectors keep running

    // Autogain: makes the output as loud as the input (before Input gain), measured in LU on K-weighted energy.
    // Output stays a trim after it. learnAutoGain false freezes the measurement (host bypass).
    bool autoGain = false;
    bool learnAutoGain = true;
    // Delta: plays what the compression takes away (dry minus compressed, before Output and Autogain).
    bool delta = false;
};

// Optional per-sample traces for the render tool and the tests (any pointer may be null).
struct Trace
{
    float* slowGainDb = nullptr;
    float* fastGainDb = nullptr;
    float* slowLoudness = nullptr;
    float* fastLoudness = nullptr;
    float* reference = nullptr;
    float* fastTargetDb = nullptr;   // fast gain computer output, before hold and smoothing
    float* inputGain = nullptr;      // linear Input gain the detectors heard (the INPUT meter shows input x this)
};

class DualLoudnessCore
{
public:
    static constexpr double maxAttackSeconds = 0.030;
    static constexpr double fastWindowSeconds = 0.005;
    // The 5 ms window ripples at twice the frequency of low notes; holding the gain's minimum for 20 ms
    // more covers that ripple down to 20 Hz, so a steady bass note gets a steady gain (no distortion).
    static constexpr double rippleHoldSeconds = 0.020;
    static constexpr double joinWidthDb = 6.0;   // how far ahead of a releasing gain an incoming dip starts to bend it
    static constexpr float slowKneeDb = 10.0f;
    static constexpr float fastKneeDb = 6.0f;
    static constexpr float absoluteGate = -70.0f;   // BS.1770 absolute gate
    static constexpr float relativeGate = 10.0f;    // BS.1770 relative gate, LU: below this the leveller holds
    static constexpr float activityGate = 20.0f;    // EBU 3342 range gate, LU: below this a sample is not loudness
    static constexpr double longTermSeconds = 4.0;
    static constexpr double refHoldSeconds = 2.0;
    // Autogain averages the compression's gain in dB, weighted by the K-weighted energy of the audio it acts on
    // (so quiet moments, which add little loudness, count little) and gated like the leveller (silence and
    // pauses are not measured, so it holds instead of swelling). Averaging in dB rather than in power keeps
    // a moment of little compression (the leveller's own attack at playback start) from dominating: in power,
    // one uncompressed second outweighs 25 seconds 14 dB down. It favours recent audio (mean age a fifth of
    // the time heard so far) up to a 10 s memory: right within a second of playback, forgetting the start, and
    // slow enough to compensate the average reduction without undoing the leveller's moves between sections. A change to any setting that
    // alters the compression cuts the memory to 0.5 s, so knob moves are matched within a few seconds.
    // An Input move holds it at 0.1 s while the leveller settles to the new drive (three times the longer of its
    // attack and release), so the level stays matched while checking how hard to drive: Autogain is a checking aid.
    // Nothing is applied until 0.4 s of active programme has been heard.
    static constexpr double autoGainSeconds = 10.0;
    static constexpr double autoGainRelearnSeconds = 0.5;
    static constexpr double autoGainInputSeconds = 0.1;   // memory time constant right after an Input move
    static constexpr double autoGainMinSeconds = 0.4;
    static constexpr int autoGainRamp = 4;   // averaging weight 4 / samples heard: weights ramp up as t^3, mean age t / 5
    static constexpr float autoGainMaxDb = 24.0f;
    static constexpr float slowWindows[SlowMeans::count] = { 0.2f, 0.4f, 3.0f };   // seconds: the Slow Window choices

    void prepare (double sampleRate, int maxChannels)
    {
        fs = sampleRate;
        hMax = oddAtLeast1 ((int) std::lround (maxAttackSeconds * fs));
        fastWindow = oddAtLeast1 ((int) std::lround (fastWindowSeconds * fs));
        rippleHold = 2 * (int) std::lround (rippleHoldSeconds * fs / 2.0);   // even, split evenly either side
        latency = hMax + fastWindow - 2 + rippleHold / 2;

        kw.assign ((size_t) maxChannels, {});
        for (auto& k : kw)
            k.prepare (fs);

        audioDelay.assign ((size_t) maxChannels, {});
        for (auto& d : audioDelay)
            d.prepare (latency);

        fastMean.prepare (fastWindow);
        fastMean.setLength (fastWindow);
        refHold.prepare (std::max (1, (int) std::lround (refHoldSeconds * fs / 32.0)));
        refHold.setLength (std::max (1, (int) std::lround (refHoldSeconds * fs / 32.0)));
        refDelay.prepare (2 * fastWindow);
        activeDelay.prepare (2 * fastWindow);
        int windows[SlowMeans::count];
        for (int k = 0; k < SlowMeans::count; ++k)
            windows[k] = (int) std::lround ((double) slowWindows[k] * fs);
        slowMean.prepare (windows);
        seriesMean.prepare (windows);
        ledMean.prepare (windows);
        inDelay.prepare (latency);
        postDelay.prepare (latency);
        postKDelay.prepare (latency);
        postActive.prepare (latency);
        autoGainWindow = std::max (1, (int) std::lround (autoGainSeconds * fs));
        autoGainRelearn = std::max (1, (int) std::lround (autoGainRamp * autoGainRelearnSeconds * fs));
        autoGainMin = std::max (1, (int) std::lround (autoGainMinSeconds * fs));
        autoGainInput = std::max (autoGainMin, (int) std::lround (autoGainRamp * autoGainInputSeconds * fs));   // never below "heard enough"
        crestLane.prepare (hMax + fastWindow - 1 + rippleHold, (hMax + 1) / 2, latency);
        levelLane.prepare (hMax + fastWindow - 1 + rippleHold, (hMax + 1) / 2, latency);

        smoothCoeff = onePoleCoeff (0.02, fs);
        modeCoeff = onePoleCoeff (0.05, fs);
        prepared = true;
        setSettings (settings);
        reset();
    }

    void reset() noexcept
    {
        for (auto& k : kw)
            k.reset();
        for (auto& d : audioDelay)
            d.reset();
        fastMean.reset();
        refDelay.reset();
        activeDelay.reset();
        refHold.reset();
        refHeld = -200.0f;
        seriesMean.reset();
        ledMean.reset();
        postDelay.reset();
        postKDelay.reset();
        postActive.reset();
        agGainDb = agIn = 0.0;
        agCount = agInputHold = 0;
        const auto wt = weightsFor (settings.mode);
        wPar = wt.parallel;
        wSer = wt.series;
        wLed = wt.fastLed;
        slowMean.reset();
        sinceActive = slowMean.maxLength();
        crestLane.reset();
        levelLane.reset();

        h = hTarget;
        applyAttackLength();
        gainDelaySamples = targetGainDelay();
        glideCounter = 0;   // the 8/16/32-sample schedules restart, so a render after reset() repeats exactly
        gS = gSeries = gLed = 0.0;
        longTerm = -200.0;
        longTermKnown = false;
        entryCount = 0;
        mixSmoothed = settings.mix;
        outSmoothed = dbToGain (settings.outputDb);
        inSmoothed = dbToGain (settings.inputDb);
        inDb = 20.0 * std::log10 (inSmoothed);
        inDelay.fill (inSmoothed);
        agSmoothed = autoGainTarget();
        agBlend = settings.autoGain ? 1.0 : 0.0;
        deltaSmoothed = settings.delta ? 1.0 : 0.0;
        bypassSmoothed = settings.bypass ? 1.0 : 0.0;
        meterAutoGainDb = (float) (20.0 * std::log10 (appliedAutoGainFor (inSmoothed)));
        meterSlowGr = meterFastGr = 0.0f;
        meterLoudness = meterCrest = -100.0f;
    }

    void setSettings (const Settings& s) noexcept
    {
        // A change that alters the compression: let autogain re-weight recent audio so it follows within seconds.
        // (Entering or leaving host bypass is not an edit: the measurement is frozen there.)
        if (settings.learnAutoGain && s.learnAutoGain && ! sameCompression (settings, s))
            agCount = std::min (agCount, autoGainRelearn);
        if (settings.learnAutoGain && s.learnAutoGain && std::abs (s.inputDb - settings.inputDb) > 0.0f)
            agInputHold = (int) std::lround (3.0 * std::max (s.slowAttackMs, s.slowReleaseMs) * 0.001 * fs);
        settings = s;
        if (! prepared)
            return;

        // the nearest Slow Window choice (the parameter offers only these)
        const int window = s.slowWindowSeconds < 0.3f ? 0 : s.slowWindowSeconds < 1.7f ? 1 : 2;
        slowMean.select (window);
        seriesMean.select (window);
        ledMean.select (window);
        slowAttackCoeff = onePoleCoeff (s.slowAttackMs * 0.001, fs);
        slowReleaseCoeff = onePoleCoeff (s.slowReleaseMs * 0.001, fs);
        fastReleaseCoeff = onePoleCoeff (s.fastReleaseMs * 0.001, fs);
        hTarget = std::clamp (oddAtLeast1 ((int) std::lround (s.fastAttackMs * 0.001 * fs)), 1, hMax);
        longTermCoeff = onePoleCoeff (longTermSeconds, fs);
    }

    int latencySamples() const noexcept { return latency; }
    int fastWindowSamples() const noexcept { return fastWindow; }

    // In place, on the audio before Input gain. Channels beyond the prepared count are left untouched.
    void process (float* const* channels, int numChannels, int numSamples, const Trace* trace = nullptr) noexcept
    {
        if (numSamples <= 0)
            return;   // an empty block leaves the meters as they were
        numChannels = std::min (numChannels, (int) kw.size());
        const auto& s = settings;
        const float outTarget = dbToGain (s.outputDb);
        float blockSlowGr = 0.0f, blockFastGr = 0.0f, blockCrest = -100.0f;
        float lastLoudness = meterLoudness;
        const double inTarget = dbToGain (s.inputDb);
        double appliedAutoGain = 1.0;

        for (int n = 0; n < numSamples; ++n)
        {
            // Attack and lookahead glide (gain-path delay one sample per 8, attack length two per 16)
            // so knob moves never jump the gain.
            if ((++glideCounter & 7) == 0)
            {
                if ((glideCounter & 15) == 0 && h != hTarget)
                {
                    h += h < hTarget ? 2 : -2;
                    applyAttackLength();
                }
                gainDelaySamples += std::clamp (targetGainDelay() - gainDelaySamples, -1, 1);
            }

            // Mode weights glide (~50 ms), a crossfade between the lanes' gains.
            const auto wt = weightsFor (s.mode);
            wPar = wt.parallel + modeCoeff * (wPar - wt.parallel);
            wSer = wt.series + modeCoeff * (wSer - wt.series);
            wLed = wt.fastLed + modeCoeff * (wLed - wt.fastLed);

            // ---- detector (linked: BS.1770 channel sum), after the Input gain (~20 ms glide) ----
            // The K-filter always runs: autogain measures K-weighted loudness whichever detector is chosen.
            const double inBefore = inSmoothed;
            inSmoothed = glide (inSmoothed, inTarget);
            if (std::abs (inSmoothed - inBefore) > 0.0)
            {
                // An Input move is not a change in the programme: the long-term loudness the gates and the fast
                // reference compare against moves with it, so lowering Input is not taken for a quiet passage.
                const double db = 20.0 * std::log10 (inSmoothed);
                longTerm += db - inDb;
                inDb = db;
            }
            double ms = 0.0, msK = 0.0;
            for (int c = 0; c < numChannels; ++c)
            {
                const double x = (float) (channels[c][n] * inSmoothed);
                double wK = kw[(size_t) c].process (x);
                if (! std::isfinite (wK))
                {
                    // A NaN or infinity from the host must not poison the detector's filters and sums.
                    kw[(size_t) c].reset();
                    wK = 0.0;
                }
                const double w = s.kWeighted ? wK : (std::isfinite (x) ? x : 0.0);
                ms += w * w;
                msK += wK * wK;
            }

            const double fastMs = std::max (0.0, fastMean.push (ms));
            const float lFast = loudnessOf (fastMs);

            // A sample is active when its fast level is within 20 LU of the programme's long-term loudness.
            const bool active = lFast > (longTermKnown ? std::max (absoluteGate, (float) longTerm - activityGate) : absoluteGate);

            // The slow window ends two fast windows back, so a transient (up to one fast window long)
            // is judged against the loudness before it and never raises its own reference.
            const double pastMs = refDelay.push (ms, 2 * fastWindow);
            const double pastActive = activeDelay.push (active ? 1.0 : 0.0, 2 * fastWindow);
            const double slowMs = std::max (0.0, slowMean.push (pastMs));
            sinceActive = pastActive > 0.0 ? 0 : std::min (sinceActive + 1, slowMean.maxLength());
            const bool anyActive = sinceActive < slowMean.length();   // an active sample within the window

            // After the window has been silent (song start, playback from mid-song, a long break) average
            // only from the first active sample on, so the empty part of the window does not dilute it.
            // Counted up to the longest window, so a window that grows mid-stream knows how much of it is filled.
            entryCount = anyActive ? std::min (entryCount + 1, slowMean.maxLength()) : 0;
            const int heard = std::min (entryCount, slowMean.length());
            const float lSlow = anyActive ? loudnessOf (slowMs * slowMean.length() / heard) : -200.0f;
            const bool haveContext = entryCount >= fastWindow;   // at least one fast window heard
            const float lPlain = loudnessOf (slowMs);

            // Long-term programme loudness: tracks lSlow until a full window has been heard, then follows
            // the plain window loudness slowly (so a quieter section is adopted within seconds).
            if (! longTermKnown)
            {
                longTerm = anyActive ? lSlow : -200.0f;
                longTermKnown = heard == slowMean.length();
            }
            else if (lPlain > absoluteGate)
            {
                longTerm = lPlain + longTermCoeff * (longTerm - lPlain);
            }

            // ---- fast engine: crest control, symmetric lookahead envelope ----
            // Reference: the slow loudness, floored at the programme's long-term loudness so quiet passages
            // keep their own dynamics and the hit after a break is judged against the song, not the break.
            // With no context yet, nothing counts as a transient.
            // The reference holds the loudest slow reading of the last two seconds (updated every 32
            // samples), like the slow release of long-term loudness: a hit is judged against the loudness
            // of the bar it sits in, not against the quiet gap before it.
            // The hold keeps loudness before Input (inDb taken off), so it moves with Input like the long-term loudness.
            if ((glideCounter & 31) == 0)
                refHeld = haveContext ? -refHold.push (-(lSlow - (float) inDb)) : -200.0f;
            if (! haveContext)
                refHold.reset();
            float ref = haveContext ? std::max (refHeld + (float) inDb, lSlow) : (longTermKnown ? -200.0f : lFast);
            if (longTermKnown)
                ref = std::max (ref, (float) longTerm);
            // The threshold also floors the fast engine: transients that stay under it are left alone,
            // however much they stand out from a quiet passage. The fast-led lane compresses all level
            // above threshold + crest instead of only what stands out from the loudness.
            const float tCrest = s.fastOn ? gainComputer (lFast - std::max (ref + s.fastCrestDb, s.thresholdDb), 0.0f, s.fastRatio, fastKneeDb) : 0.0f;
            const float tLevel = s.fastOn ? gainComputer (lFast - (s.thresholdDb + s.fastCrestDb), 0.0f, s.fastRatio, fastKneeDb) : 0.0f;
            const float gCrest = crestLane.push (tCrest, fastReleaseCoeff, gainDelaySamples);
            const float gLevel = levelLane.push (tLevel, fastReleaseCoeff, gainDelaySamples);

            // ---- slow engine: leveller ----
            // Holds while the window is silent or more than 10 LU under the programme (BS.1770 relative
            // gate), and never releases in a gap, so pauses and breaks do not pump.
            auto level = [&] (double& gain, float loudness)
            {
                const bool gated = ! haveContext || (longTermKnown && loudness < longTerm - relativeGate);
                if (! gated)
                {
                    const double target = s.slowOn ? gainComputer (loudness, s.thresholdDb, s.slowRatio, slowKneeDb) : 0.0;
                    if (target < gain || active)
                    {
                        const double a = target < gain ? slowAttackCoeff : slowReleaseCoeff;
                        gain = target + a * (gain - target);
                    }
                }
                if (! s.slowOn)
                    gain = smoothCoeff * gain;   // engine off: let go within ~20 ms
            };

            // Series and fast-led lanes hear the audio playing now (which entered the detector `latency`
            // samples ago) after their fast gain.
            const double nowMs = postDelay.push (ms, latency);
            const float lSeries = afterFast (seriesMean, nowMs * std::pow (10.0, 0.1 * gCrest), anyActive);
            const float lLed = afterFast (ledMean, nowMs * std::pow (10.0, 0.1 * gLevel), anyActive);
            level (gS, lSlow);
            level (gSeries, lSeries);
            level (gLed, lLed);

            const float slowGr = (float) (wPar * gS + wSer * gSeries + wLed * gLed);
            const float gF = (float) ((wPar + wSer) * gCrest + wLed * gLevel);
            const float tF = (float) ((wPar + wSer) * tCrest + wLed * tLevel);

            // ---- audio path: delay x gain ----
            mixSmoothed = s.mix + smoothCoeff * (mixSmoothed - s.mix);
            outSmoothed = outTarget + smoothCoeff * (outSmoothed - outTarget);
            const float g = dbToGain (slowGr + gF);
            const double kc = mixSmoothed * g + (1.0 - mixSmoothed);   // the compression's gain, Mix included

            // ---- autogain: loudness-weighted mean of kc in dB, over the gated audio playing now ----
            // Weighted by the energy before Input, so audio heard at another Input setting counts as loud as the
            // source was, not as loud as it was driven (after Input +24 -> 0 dB it would outweigh the present 250x).
            const double nowK = postKDelay.push (msK / (inSmoothed * inSmoothed), latency);
            const bool nowActive = postActive.push (active ? 1.0 : 0.0, latency) > 0.5;
            if (s.learnAutoGain && nowActive)
            {
                agCount = std::min (agCount + 1, autoGainRamp * autoGainWindow);
                if (agInputHold > 0)
                {
                    --agInputHold;   // counted in heard audio, so a pause does not use it up
                    agCount = std::min (agCount, autoGainInput);
                }
                const double a = std::min (1.0, (double) autoGainRamp / agCount);
                agIn += a * (nowK - agIn);
                agGainDb += a * ((kc == 1.0 ? 0.0 : nowK * 20.0 * std::log10 (std::max (kc, 1.0e-6))) - agGainDb);
            }
            // glides like Output (~20 ms) and lands exactly, so autogain off (or nothing to make up) is bit-exact
            agSmoothed = glide (agSmoothed, autoGainTarget());

            // ---- delta: dry minus compressed, crossfaded in the gain, so the audio path stays delay x gain ----
            deltaSmoothed = glide (deltaSmoothed, s.delta ? 1.0 : 0.0);
            // Input reaches the audio it was heard on (gIn); with Autogain on it is left out (constant loudness),
            // so the output and Delta stay at the level of the source however hard Input drives.
            const double gIn = inDelay.push (inSmoothed, latency);
            agBlend = glide (agBlend, s.autoGain ? 1.0 : 0.0);
            appliedAutoGain = appliedAutoGainFor (gIn);
            double kOut = kc * outSmoothed * appliedAutoGain * gIn;
            if (deltaSmoothed > 0.0)
                kOut += deltaSmoothed * ((1.0 - kc) * inputFactor (gIn) - kOut);

            // ---- host bypass: one crossfade of the whole gain to exactly 1, the delayed input ----
            bypassSmoothed = glide (bypassSmoothed, s.bypass ? 1.0 : 0.0);
            kOut += bypassSmoothed * (1.0 - kOut);
            const float k = (float) kOut;

            for (int c = 0; c < numChannels; ++c)
                channels[c][n] = k * audioDelay[(size_t) c].push (channels[c][n], latency);

            blockSlowGr = std::min (blockSlowGr, slowGr);
            blockFastGr = std::min (blockFastGr, gF);
            // Crest needs a slow loudness to stand out from: none until a fast window of audio has been heard.
            if (haveContext)
                blockCrest = std::max (blockCrest, lFast - lSlow);
            lastLoudness = lSlow;

            if (trace != nullptr)
            {
                if (trace->slowGainDb)   trace->slowGainDb[n] = slowGr;
                if (trace->fastGainDb)   trace->fastGainDb[n] = gF;
                if (trace->slowLoudness) trace->slowLoudness[n] = lSlow;
                if (trace->fastLoudness) trace->fastLoudness[n] = lFast;
                if (trace->reference)    trace->reference[n] = ref;
                if (trace->fastTargetDb) trace->fastTargetDb[n] = tF;
                if (trace->inputGain)    trace->inputGain[n] = (float) inSmoothed;
            }
        }

        meterSlowGr = blockSlowGr;
        meterFastGr = blockFastGr;
        meterLoudness = lastLoudness;
        meterCrest = blockCrest;
        meterAutoGainDb = (float) (20.0 * std::log10 (appliedAutoGain) * (1.0 - bypassSmoothed));   // nothing applied in bypass
    }

    // Values of the last processed block (written on the audio thread; the plugin copies them to atomics).
    float meterSlowGr = 0.0f, meterFastGr = 0.0f, meterLoudness = -100.0f, meterCrest = -100.0f;
    float meterAutoGainDb = 0.0f;   // the autogain applied now (0 dB when off)

private:
    static int oddAtLeast1 (int n) noexcept { return std::max (1, n | 1); }

    // One step of the ~20 ms gain glide, landing exactly on the target.
    double glide (double state, double target) const noexcept
    {
        state = target + smoothCoeff * (state - target);
        return std::abs (state - target) < 1.0e-9 ? target : state;
    }

    // Exact comparison of the settings that shape the compression (a parameter that did not move is bit-identical).
    static bool sameCompression (const Settings& a, const Settings& b) noexcept
    {
        const float fa[] = { a.thresholdDb, a.slowRatio, a.slowAttackMs, a.slowReleaseMs, a.slowWindowSeconds, a.fastCrestDb,
                             a.fastRatio, a.fastAttackMs, a.fastReleaseMs, a.lookahead, a.mix, a.inputDb };
        const float fb[] = { b.thresholdDb, b.slowRatio, b.slowAttackMs, b.slowReleaseMs, b.slowWindowSeconds, b.fastCrestDb,
                             b.fastRatio, b.fastAttackMs, b.fastReleaseMs, b.lookahead, b.mix, b.inputDb };
        return a.kWeighted == b.kWeighted && a.slowOn == b.slowOn && a.fastOn == b.fastOn && a.mode == b.mode
            && std::equal (std::begin (fa), std::end (fa), std::begin (fb));
    }

    // Linear make-up for the loudness-weighted compression gain (Input is left out separately, see inputFactor).
    // With less than 0.4 s of active audio heard, or nothing compressed, it is exactly 1.
    double measuredAutoGain() const noexcept
    {
        double compressionDb = 0.0;   // loudness-weighted mean gain of the compression (<= 0)
        if (agCount >= autoGainMin && agIn > 1.0e-20)
            compressionDb = agGainDb / agIn;
        return compressionDb == 0.0 ? 1.0 : std::pow (10.0, -compressionDb / 20.0);
    }

    double autoGainTarget() const noexcept { return settings.autoGain ? measuredAutoGain() : 1.0; }
    // The Input gain the audio gets: gIn with Autogain off, 1 with it on, gliding between them when it is switched.
    double inputFactor (double gIn) const noexcept { return gIn + agBlend * (1.0 - gIn); }
    // The make-up applied against the signal after Input (make-up minus Input), clamped to +/-24 dB; exactly 1 when off.
    double appliedAutoGainFor (double gIn) const noexcept
    {
        const double maxGain = std::pow (10.0, autoGainMaxDb / 20.0);
        return std::clamp (agSmoothed * inputFactor (gIn) / gIn, 1.0 / maxGain, maxGain);
    }

    // Fast gain path: min-hold, release, two boxes and the alignment delay.
    struct FastLane
    {
        SlidingMin hold;
        MovingMean box1, box2;
        DelayLine<float> delay;
        double held = 0.0;   // double: at long releases and high rates each step is below float resolution
        float lastHold = 0.0f;

        void prepare (int maxHold, int maxBox, int maxDelay)
        {
            hold.prepare (maxHold);
            box1.prepare (maxBox);
            box2.prepare (maxBox);
            delay.prepare (maxDelay);
        }

        void reset() noexcept { hold.reset(); box1.reset(); box2.reset(); delay.reset(); held = 0.0; lastHold = 0.0f; }

        void setLengths (int holdLength, int boxLength) noexcept
        {
            hold.setLength (holdLength);
            box1.setLength (boxLength);
            box2.setLength (boxLength);
        }

        float push (float target, double releaseCoeff, int delaySamples) noexcept
        {
            const float m = hold.push (target);
            const float falling = std::min (0.0f, m - lastHold);
            lastHold = m;
            if (m <= held)
            {
                held = m;
            }
            else
            {
                held = m + releaseCoeff * (held - m);
                // A new dip arriving while the gain is still releasing would meet it at a corner (rising,
                // then suddenly falling), which splatters. Lookahead shows the dip coming, so start bending
                // down as it closes in: within joinWidthDb the gain follows a growing share of the dip's
                // slope and meets it with the same slope. It only adds reduction, never removes it.
                const double closeness = std::max (0.0, 1.0 - (m - held) / joinWidthDb);
                held = std::min ((double) m, held + closeness * closeness * falling);
            }
            return delay.push ((float) box2.push (box1.push (held)), delaySamples);
        }
    };

    // Entry-normalised loudness of a lane's post-fast signal (same window and gating as the input's).
    float afterFast (SlowMeans& mean, double ms, bool anyActive) const noexcept
    {
        const double m = std::max (0.0, mean.push (ms));
        return anyActive ? loudnessOf (m * mean.length() / std::min (entryCount, mean.length())) : -200.0f;
    }

    void applyAttackLength() noexcept
    {
        crestLane.setLengths (h + fastWindow - 1 + rippleHold, (h + 1) / 2);
        levelLane.setLengths (h + fastWindow - 1 + rippleHold, (h + 1) / 2);
    }

    // Detection k covers audio k - W + 1 .. k. With this delay, full depth covers all of that audio plus
    // half the ripple hold on each side, whatever h is, so latency stays constant. Lookahead below 100%
    // moves the curve later; at 0% the ramp starts as the newest sample of the first loud window plays.
    int targetGainDelay() const noexcept
    {
        const float late = 1.0f - std::clamp (settings.lookahead, 0.0f, 1.0f);
        return (latency - h - fastWindow + 2 - rippleHold / 2)
             + (int) std::lround (late * (float) (h + fastWindow - 2 + rippleHold / 2));
    }

    Settings settings;
    double fs = 48000.0;
    bool prepared = false;
    int hMax = 1, fastWindow = 1, rippleHold = 0, latency = 0;
    int h = 1, hTarget = 1, gainDelaySamples = 0;
    unsigned glideCounter = 0;

    std::vector<KWeighting> kw;
    std::vector<DelayLine<float>> audioDelay;
    MovingMean fastMean;
    SlowMeans slowMean, seriesMean, ledMean;
    SlidingMin refHold;
    FastLane crestLane, levelLane;   // crest: Parallel and Series; level: Fast-led
    DelayLine<double> refDelay, activeDelay, inDelay, postDelay, postKDelay, postActive;

    double slowAttackCoeff = 0, slowReleaseCoeff = 0, fastReleaseCoeff = 0, longTermCoeff = 0, smoothCoeff = 0, modeCoeff = 0;
    // Recursive state is double: with long time constants at high sample rates a float state's step
    // falls below its resolution and the gain stalls short of its target (0.9 dB at 5 s / 192 kHz).
    double wPar = 1.0, wSer = 0.0, wLed = 0.0;
    double longTerm = -200.0;   // slowly adapting programme loudness, the reference for the gates
    bool longTermKnown = false;
    float refHeld = -200.0f;   // loudest slow loudness of the last 2 s, before Input
    int entryCount = 0;
    int sinceActive = 0;   // samples since the slow window last took in an active sample (saturates at its longest length)
    double gS = 0.0, gSeries = 0.0, gLed = 0.0;   // slow gain of the Parallel, Series and Fast-led lanes
    double mixSmoothed = 1.0, outSmoothed = 1.0, inSmoothed = 1.0, bypassSmoothed = 0.0;
    double inDb = 0.0;   // inSmoothed in dB

    // autogain: running means of K-weighted energy and of energy x compression gain (dB) over active audio
    double agIn = 0.0, agGainDb = 0.0, agSmoothed = 1.0, agBlend = 0.0, deltaSmoothed = 0.0;
    int agCount = 0, autoGainWindow = 1, autoGainRelearn = 1, autoGainMin = 1, autoGainInput = 1;
    int agInputHold = 0;   // heard samples left with the short memory after an Input move
};

} // namespace dlc
