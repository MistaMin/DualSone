// Core tests: run without JUCE so they exercise exactly the code the plugin and render tool share.

#include "dsp/DualLoudnessCore.h"
#include "dsp/LevelMeter.h"
#include "dsp/ReadoutWindow.h"

#include <cstdio>
#include <functional>
#include <limits>
#include <random>
#include <string>

namespace
{

int failures = 0;

void check (bool ok, const std::string& name, const std::string& detail = {})
{
    std::printf ("%s  %s%s%s\n", ok ? "PASS" : "FAIL", name.c_str(), detail.empty() ? "" : "  -- ", detail.c_str());
    failures += ok ? 0 : 1;
}

std::string fmt (const char* f, double a, double b = 0, double c = 0)
{
    char buf[256];
    std::snprintf (buf, sizeof buf, f, a, b, c);
    return buf;
}

constexpr double fs = 48000.0;
constexpr double pi = 3.14159265358979323846;

struct Signal
{
    std::vector<float> l, r;
    explicit Signal (size_t n) : l (n, 0.0f), r (n, 0.0f) {}
    size_t size() const { return l.size(); }
};

struct Run
{
    std::vector<float> l, r, gS, gF, lSlow, lFast, ref, tF;
    int latency = 0;
};

// Settings with both engines switched off and unity everything; tests turn on what they need.
dlc::Settings quiet()
{
    dlc::Settings s;
    s.slowOn = false;
    s.fastOn = false;
    return s;
}

Run run (const Signal& in, const dlc::Settings& s, int block = 256,
         std::function<void (dlc::DualLoudnessCore&, size_t)> beforeBlock = {})
{
    dlc::DualLoudnessCore core;
    core.setSettings (s);
    core.prepare (fs, 2);

    Run r;
    r.l = in.l;
    r.r = in.r;
    const size_t n = in.size();
    for (auto* v : { &r.gS, &r.gF, &r.lSlow, &r.lFast, &r.ref, &r.tF })
        v->assign (n, 0.0f);
    r.latency = core.latencySamples();

    for (size_t start = 0; start < n; start += (size_t) block)
    {
        if (beforeBlock)
            beforeBlock (core, start);
        const int len = (int) std::min ((size_t) block, n - start);
        float* ch[2] = { r.l.data() + start, r.r.data() + start };
        dlc::Trace t { r.gS.data() + start, r.gF.data() + start, r.lSlow.data() + start,
                       r.lFast.data() + start, r.ref.data() + start, r.tF.data() + start };
        core.process (ch, 2, len, &t);
    }
    return r;
}

Signal sine (size_t n, double freq, double dbfs)
{
    Signal s (n);
    const double a = std::pow (10.0, dbfs / 20.0);
    for (size_t i = 0; i < n; ++i)
        s.l[i] = s.r[i] = (float) (a * std::sin (2.0 * pi * freq * (double) i / fs));
    return s;
}

Signal noise (size_t n, double dbfs, unsigned seed = 1)
{
    Signal s (n);
    std::mt19937 rng (seed);
    std::normal_distribution<float> d (0.0f, (float) std::pow (10.0, dbfs / 20.0));
    for (size_t i = 0; i < n; ++i)
    {
        s.l[i] = d (rng);
        s.r[i] = d (rng);
    }
    return s;
}

void addBurst (Signal& s, size_t start, size_t len, double freq, double dbfs)
{
    const double a = std::pow (10.0, dbfs / 20.0);
    for (size_t i = start; i < start + len && i < s.size(); ++i)
    {
        const auto v = (float) (a * std::sin (2.0 * pi * freq * (double) (i - start) / fs));
        s.l[i] += v;
        s.r[i] += v;
    }
}

double mean (const std::vector<float>& v, size_t a, size_t b)
{
    double s = 0;
    for (size_t i = a; i < b; ++i)
        s += v[i];
    return s / (double) (b - a);
}

struct Dip { size_t first = 0, last = 0, minAt = 0; float depth = 0; };

Dip findDip (const std::vector<float>& g, float below = -0.01f)
{
    Dip d;
    bool found = false;
    for (size_t i = 0; i < g.size(); ++i)
    {
        if (g[i] < below)
        {
            if (! found) d.first = i;
            d.last = i;
            found = true;
        }
        if (g[i] < d.depth) { d.depth = g[i]; d.minAt = i; }
    }
    return d;
}

// A loud 2 ms 1 kHz burst on a quiet bed: only the fast engine should react.
dlc::Settings burstSettings (float attackMs, float releaseMs, float lookahead, bool kWeighted = false)
{
    auto s = quiet();
    s.kWeighted = kWeighted;   // flat by default, so envelope tests see the envelope and not the K-filter's group delay
    s.fastOn = true;
    s.thresholdDb = -60.0f;   // floor out of the way: these tests look at the crest behaviour
    s.fastCrestDb = 6.0f;
    s.fastRatio = 8.0f;
    s.fastAttackMs = attackMs;
    s.fastReleaseMs = releaseMs;
    s.lookahead = lookahead;
    return s;
}

Signal burstSignal (size_t burstAt)
{
    auto s = sine (48000, 220.0, -50.0);
    addBurst (s, burstAt, 96, 1000.0, -6.0);
    return s;
}

// THD+N (dB) of the output's last second: least squares on [sin, cos, u sin, u cos] at the input frequency,
// so a slow amplitude trend (the leveller settling) is not counted as distortion.
double thdN (const std::vector<float>& y, double f)
{
    const size_t b = y.size(), a = b - (size_t) fs;
    double m[4][4] = {}, v[4] = {};
    auto basis = [&] (size_t i, double* e)
    {
        const double ph = 2.0 * pi * f * (double) i / fs, u = 2.0 * (double) (i - a) / (double) (b - a) - 1.0;
        e[0] = std::sin (ph); e[1] = std::cos (ph); e[2] = u * e[0]; e[3] = u * e[1];
    };
    for (size_t i = a; i < b; ++i)
    {
        double e[4];
        basis (i, e);
        for (int r = 0; r < 4; ++r)
        {
            v[r] += e[r] * y[i];
            for (int c = 0; c < 4; ++c)
                m[r][c] += e[r] * e[c];
        }
    }
    for (int c = 0; c < 4; ++c)
        for (int r = c + 1; r < 4; ++r)
        {
            const double k = m[r][c] / m[c][c];
            for (int q = c; q < 4; ++q)
                m[r][q] -= k * m[c][q];
            v[r] -= k * v[c];
        }
    double x[4];
    for (int r = 3; r >= 0; --r)
    {
        double t = v[r];
        for (int q = r + 1; q < 4; ++q)
            t -= m[r][q] * x[q];
        x[r] = t / m[r][r];
    }
    double res = 0, fund = 0;
    for (size_t i = a; i < b; ++i)
    {
        double e[4];
        basis (i, e);
        const double fit = x[0] * e[0] + x[1] * e[1] + x[2] * e[2] + x[3] * e[3];
        res += (y[i] - fit) * (y[i] - fit);
        fund += fit * fit;
    }
    return 10.0 * std::log10 (res / fund + 1e-30);
}

// BS.1770-4 integrated loudness (400 ms blocks, 75 % overlap, -70 LUFS absolute and -10 LU relative gates)
// of samples [a, b), measured independently of the core so autogain is checked against the standard.
double integratedLufs (const std::vector<float>& l, const std::vector<float>& r, size_t a, size_t b)
{
    dlc::KWeighting kl, kr;
    kl.prepare (fs);
    kr.prepare (fs);
    std::vector<double> e;
    for (size_t i = a; i < b; ++i)
    {
        const double x = kl.process (l[i]), y = kr.process (r[i]);
        e.push_back (x * x + y * y);
    }
    const size_t block = (size_t) (0.4 * fs), hop = block / 4;
    std::vector<double> blocks;
    for (size_t s = (size_t) (0.5 * fs); s + block <= e.size(); s += hop)   // skip the filters' first 0.5 s
    {
        double sum = 0.0;
        for (size_t i = s; i < s + block; ++i)
            sum += e[i];
        blocks.push_back (sum / (double) block);
    }
    auto lufs = [] (double ms) { return -0.691 + 10.0 * std::log10 (ms + 1e-30); };
    auto gatedMean = [&] (double gate)
    {
        double sum = 0.0;
        int count = 0;
        for (double m : blocks)
            if (lufs (m) > gate) { sum += m; ++count; }
        return count > 0 ? sum / count : 0.0;
    };
    return lufs (gatedMean (lufs (gatedMean (-70.0)) - 10.0));
}

const dlc::Mode allModes[] = { dlc::Mode::parallel, dlc::Mode::series, dlc::Mode::fastLed, dlc::Mode::mix };
const char* modeName (dlc::Mode m)
{
    switch (m)
    {
        case dlc::Mode::series:  return "series";
        case dlc::Mode::fastLed: return "fast-led";
        case dlc::Mode::mix:     return "mix";
        default:                 return "parallel";
    }
}

} // namespace

int main()
{
    // ---------------------------------------------------------------- detector
    {
        dlc::KWeighting k;
        k.prepare (48000.0);
        const bool ok = std::abs (k.shelf.b0 - 1.53512485958697) < 1e-9 && std::abs (k.shelf.b1 + 2.69169618940638) < 1e-9
                     && std::abs (k.shelf.b2 - 1.19839281085285) < 1e-9 && std::abs (k.shelf.a1 + 1.69065929318241) < 1e-9
                     && std::abs (k.shelf.a2 - 0.73248077421585) < 1e-9 && std::abs (k.highPass.a1 + 1.99004745483398) < 1e-9
                     && std::abs (k.highPass.a2 - 0.99007225036621) < 1e-9;
        check (ok, "K-weighting matches BS.1770 coefficients at 48 kHz");
    }
    {
        // EBU Tech 3341 case 1: stereo 1 kHz sine at -23 dBFS reads -23.0 LUFS momentary and short-term.
        auto in = sine ((size_t) (fs * 4), 1000.0, -23.0);
        auto s = quiet();
        auto m = run (in, s);
        s.slowWindowSeconds = 3.0f;
        auto st = run (in, s);
        const float lm = m.lSlow.back(), ls = st.lSlow.back();
        check (std::abs (lm + 23.0f) < 0.1f && std::abs (ls + 23.0f) < 0.1f, "EBU 3341 -23 dBFS 1 kHz stereo reads -23.0 LUFS",
               fmt ("momentary %.3f, short-term %.3f", lm, ls));
    }

    // ---------------------------------------------------------------- audio path
    {
        Signal in (4096);
        in.l[100] = 1.0f;
        in.r[100] = -0.5f;
        auto r = run (in, quiet());
        bool exact = true;
        for (size_t i = 0; i < in.size(); ++i)
        {
            const float el = i == 100 + (size_t) r.latency ? 1.0f : 0.0f;
            const float er = i == 100 + (size_t) r.latency ? -0.5f : 0.0f;
            exact = exact && r.l[i] == el && r.r[i] == er;
        }
        const int expect = (int) (std::lround (0.030 * fs) | 1) + (int) (std::lround (0.005 * fs) | 1) - 2 + (int) std::lround (0.010 * fs);
        check (exact && r.latency == expect, "impulse comes out unchanged, delayed by the reported latency",
               fmt ("latency %.0f samples (%.2f ms)", r.latency, 1000.0 * r.latency / fs));
    }
    {
        // Engines on, signal far below both thresholds: bit-exact delayed copy (no phase, no gain).
        auto in = noise ((size_t) fs * 2, -60.0);
        double maxErr = 0;
        for (auto mode : allModes)
        {
            dlc::Settings s;
            s.mode = mode;
            s.thresholdDb = -10.0f;
            s.fastCrestDb = 24.0f;
            auto r = run (in, s);
            for (size_t i = (size_t) r.latency; i < in.size(); ++i)
                maxErr = std::max ({ maxErr, (double) std::abs (r.l[i] - in.l[i - (size_t) r.latency]),
                                     (double) std::abs (r.r[i] - in.r[i - (size_t) r.latency]) });
        }
        check (maxErr == 0.0, "every mode, below threshold: output is a bit-exact delayed input", fmt ("max error %.3g", maxErr));
    }
    {
        // Mix 0 while compressing hard: the dry path is still exact (parallel compression is phase-coherent).
        auto in = noise ((size_t) fs * 2, -6.0);
        dlc::Settings s;
        s.thresholdDb = -40.0f;
        s.fastCrestDb = 0.0f;
        s.mix = 0.0f;
        auto r = run (in, s);
        double maxErr = 0;
        for (size_t i = (size_t) r.latency; i < in.size(); ++i)
            maxErr = std::max (maxErr, (double) std::abs (r.l[i] - in.l[i - (size_t) r.latency]));
        check (maxErr == 0.0 && findDip (r.gS).depth < -3.0f, "mix 0 while compressing: output is the exact delayed dry signal",
               fmt ("max error %.3g, slow GR %.1f dB", maxErr, findDip (r.gS).depth));
    }
    {
        // Gain is computed per sample with state kept across blocks: block size must not matter.
        auto in = noise ((size_t) fs * 3, -12.0);
        addBurst (in, 70000, 500, 2000.0, -1.0);
        dlc::Settings s;
        auto a = run (in, s, 64), b = run (in, s, 1024);
        check (a.l == b.l && a.r == b.r, "output identical with 64- and 1024-sample blocks");
    }

    // ---------------------------------------------------------------- fast engine envelope
    const size_t burstAt = 20000;
    const auto burst = burstSignal (burstAt);
    const double burstCentre = (double) burstAt + 47.5;
    {
        auto r = run (burst, burstSettings (10.0f, 0.0f, 1.0f));
        const auto d = findDip (r.gF);
        const double centre = 0.5 * (double) (d.first + d.last);
        double asym = 0;
        for (size_t k = 0; k <= (d.last - d.first) / 2; ++k)
            asym = std::max (asym, (double) std::abs (r.gF[d.first + k] - r.gF[d.last - k]));
        check (asym < 0.01, "fast envelope is time-symmetric (release 0)", fmt ("max asymmetry %.4f dB, depth %.1f dB", asym, d.depth));
        check (std::abs (centre - (burstCentre + r.latency)) <= 1.0, "fast envelope is centred on the delayed burst",
               fmt ("dip centre %.1f, delayed burst centre %.1f", centre, burstCentre + r.latency));
    }
    {
        // Never late: with full lookahead, every audio sample inside a detection window plays with at least
        // that window's gain reduction (detection k covers audio k - W + 1 .. k).
        bool ok = true;
        double worst = -1e9;
        const size_t w = (size_t) (std::lround (0.005 * fs) | 1);
        for (auto mode : allModes)
        for (float release : { 0.0f, 100.0f })
            for (float attack : { 0.5f, 10.0f, 30.0f })
            {
                auto st = burstSettings (attack, release, 1.0f);
                st.mode = mode;
                auto r = run (burst, st);
                for (size_t k = w; k + (size_t) r.latency < r.gF.size(); ++k)
                {
                    if (r.tF[k] > -1e-3f)
                        continue;
                    for (size_t m = k + 1 - w; m <= k; ++m)
                    {
                        const double late = r.gF[m + (size_t) r.latency] - r.tF[k];
                        worst = std::max (worst, late);
                        ok = ok && late <= 1e-4;
                    }
                }
            }
        check (ok, "lookahead 100%, every mode: every sample of a loud window gets its gain reduction in time",
               fmt ("worst gain above target %.2g dB", worst));
    }
    {
        // Attack sets the ramp; latency does not move.
        auto rampOf = [&] (float attackMs)
        {
            auto r = run (burst, burstSettings (attackMs, 0.0f, 1.0f));
            const auto d = findDip (r.gF);
            size_t full = d.first;
            while (r.gF[full] > d.depth + 0.01f)
                ++full;
            return std::make_pair ((double) (full - d.first) / fs * 1000.0, r.latency);
        };
        // The ramp is the attack plus the fast detector's own rise, so compare the difference. The S-curve's
        // first and last few percent sit inside the 0.01 dB detection margin, a fixed fraction of the ramp,
        // so allow 10% of the 18 ms difference.
        const auto a = rampOf (2.0f), b = rampOf (20.0f);
        check (std::abs ((b.first - a.first) - 18.0) < 1.8 && a.second == b.second, "Fast Attack sets the ramp time, latency unchanged",
               fmt ("ramp %.2f ms at 2 ms, %.2f ms at 20 ms, latency %.0f", a.first, b.first, a.second));
    }
    {
        // Lookahead 0 moves the whole envelope later by the ramp, so the transient plays before the gain falls.
        auto a = run (burst, burstSettings (10.0f, 0.0f, 1.0f));
        auto b = run (burst, burstSettings (10.0f, 0.0f, 0.0f));
        const double shift = (double) findDip (b.gF).first - (double) findDip (a.gF).first;
        const double h = (double) (std::lround (0.010 * fs) | 1) + (double) (std::lround (0.005 * fs) | 1) - 2 + std::lround (0.010 * fs);
        const float atOnset = b.gF[burstAt + (size_t) b.latency];
        check (std::abs (shift - h) <= 1.0 && atOnset > -0.05f, "Lookahead 0% lets the transient through before the gain falls",
               fmt ("shift %.0f samples (expected %.0f), gain at burst onset %.3f dB", shift, h, atOnset));
    }
    {
        // Fast Release sets recovery after the hold.
        auto recovery = [&] (float releaseMs)
        {
            auto r = run (burst, burstSettings (2.0f, releaseMs, 1.0f));
            const auto d = findDip (r.gF);
            size_t i = d.minAt;
            while (i < r.gF.size() && r.gF[i] < d.depth * 0.1f)
                ++i;
            return (double) (i - d.minAt) / fs * 1000.0;
        };
        const double a = recovery (20.0f), b = recovery (200.0f);
        check (b > 5.0 * a, "Fast Release sets the recovery time", fmt ("90%% recovery %.1f ms at 20 ms, %.1f ms at 200 ms", a, b));
    }
    {
        // Attack automation while compressing: the length glide keeps gain steps small.
        auto in = noise ((size_t) fs * 2, -10.0);
        for (size_t k = 0; k < 40; ++k)
            addBurst (in, 2000 + k * 2300, 200, 1500.0, -1.0);
        auto s = burstSettings (2.0f, 50.0f, 1.0f);
        auto r = run (in, s, 256, [&] (dlc::DualLoudnessCore& core, size_t start)
        {
            auto t = s;
            t.fastAttackMs = (start / 256) % 2 == 0 ? 2.0f : 30.0f;   // flip every block, worst case
            t.lookahead = (start / 512) % 2 == 0 ? 1.0f : 0.0f;
            core.setSettings (t);
        });
        auto steady = run (in, s);
        double maxStep = 0, steadyStep = 0;
        for (size_t i = 1; i < r.gF.size(); ++i)
        {
            maxStep = std::max (maxStep, (double) std::abs (r.gF[i] - r.gF[i - 1]));
            steadyStep = std::max (steadyStep, (double) std::abs (steady.gF[i] - steady.gF[i - 1]));
        }
        check (maxStep < 2.0 * steadyStep + 0.05, "attack/lookahead automation does not jump the gain",
               fmt ("max step %.3f dB/sample (static settings %.3f)", maxStep, steadyStep));
    }

    {
        // reset() starts from scratch: a render after it is bit-identical to a fresh core's, whatever was
        // processed before (here a sample count that is not a multiple of the 32-sample reference schedule).
        auto in = noise ((size_t) fs * 3, -20.0);
        for (size_t i = 0; i < in.size(); ++i)
            if (i % 12000 < 800) { in.l[i] *= 3.0f; in.r[i] *= 3.0f; }
        dlc::Settings s;
        s.thresholdDb = -30.0f;
        s.fastCrestDb = 3.0f;
        auto render = [&] (int warmSamples)
        {
            dlc::DualLoudnessCore core;
            core.setSettings (s);
            core.prepare (fs, 2);
            std::vector<float> wl ((size_t) warmSamples, 0.1f), wr (wl);
            float* w[2] = { wl.data(), wr.data() };
            core.process (w, 2, warmSamples);
            core.reset();
            auto l = in.l, r = in.r;
            float* ch[2] = { l.data(), r.data() };
            core.process (ch, 2, (int) l.size());
            return l;
        };
        const auto fresh = render (0), used = render (4813);
        size_t differ = 0;
        for (size_t i = 0; i < fresh.size(); ++i)
            differ += fresh[i] == used[i] ? 0 : 1;
        check (differ == 0, "reset(): the next render is bit-identical to a fresh core's", fmt ("%.0f samples differ", (double) differ));
    }

    // ---------------------------------------------------------------- slow engine
    {
        // The 200 ms window hears a level change sooner than 400 ms, and 400 ms sooner than 3 s.
        auto in = noise ((size_t) fs * 10, -40.0);
        for (size_t i = (size_t) fs * 2; i < in.size(); ++i) { in.l[i] *= 30.0f; in.r[i] *= 30.0f; }
        auto reach = [&] (float windowSeconds)
        {
            auto s = quiet();
            s.slowOn = true;
            s.thresholdDb = -30.0f;
            s.slowAttackMs = 50.0f;
            s.slowWindowSeconds = windowSeconds;
            auto r = run (in, s);
            const float final = r.gS.back();
            size_t i = (size_t) fs * 2;
            while (r.gS[i] > 0.5f * final)
                ++i;
            return (double) (i - (size_t) fs * 2) / fs * 1000.0;
        };
        const double w200 = reach (0.2f), w400 = reach (0.4f), w3 = reach (3.0f);
        // On a level step the window only has to fill a few percent before the loudness (in dB) has risen most of
        // the way, so the 50 ms attack dominates; the claim is the ordering, with a clear margin.
        check (w200 < w400 - 10.0 && w400 < w3 - 50.0, "slow windows: 200 ms reacts before 400 ms, 400 ms before 3 s",
               fmt ("50%% of the GR after %.0f / %.0f / %.0f ms", w200, w400, w3));
    }
    {
        // Switching to a longer window mid-stream: the loudness of steady noise must not move (the longer window
        // is already filled with the audio heard so far).
        auto in = noise ((size_t) fs * 12, -30.0);
        auto s = quiet();
        s.slowWindowSeconds = 0.4f;
        auto r = run (in, s, 256, [&] (dlc::DualLoudnessCore& core, size_t start)
        {
            if (start >= (size_t) fs * 8 && s.slowWindowSeconds < 3.0f)
            {
                s.slowWindowSeconds = 3.0f;
                core.setSettings (s);
            }
        });
        const float before = r.lSlow[(size_t) fs * 8 - 1];
        float worst = 0.0f;
        for (size_t i = (size_t) fs * 8; i < in.size(); ++i)
            worst = std::max (worst, std::abs (r.lSlow[i] - before));
        check (worst < 1.0f, "slow window switched 400 ms -> 3 s mid-stream: steady loudness does not jump",
               fmt ("largest move %.2f LU", worst));
    }
    {
        // Level step: Slow Attack sets how fast the leveller pulls down.
        auto in = noise ((size_t) fs * 12, -40.0);
        for (size_t i = (size_t) fs * 2; i < in.size(); ++i) { in.l[i] *= 30.0f; in.r[i] *= 30.0f; }
        auto halfTime = [&] (float attackMs)
        {
            auto s = quiet();
            s.slowOn = true;
            s.thresholdDb = -30.0f;
            s.slowAttackMs = attackMs;
            auto r = run (in, s);
            const float final = r.gS.back();
            size_t i = (size_t) fs * 2;
            while (r.gS[i] > 0.5f * final)
                ++i;
            return std::make_pair ((double) (i - (size_t) fs * 2) / fs * 1000.0, final);
        };
        const auto a = halfTime (100.0f), b = halfTime (2000.0f);
        check (b.first > 3.0 * a.first && a.second < -3.0f, "Slow Attack sets how fast the leveller pulls down",
               fmt ("50%% at %.0f ms (attack 100 ms), %.0f ms (attack 2 s); GR %.1f dB", a.first, b.first, a.second));
    }
    {
        // Slow Release, and the gate: in a pause the leveller holds instead of releasing.
        auto in = noise ((size_t) fs * 16, -6.0);
        for (size_t i = (size_t) fs * 6; i < (size_t) fs * 10; ++i) { in.l[i] = 0.0f; in.r[i] = 0.0f; }          // silence
        for (size_t i = (size_t) fs * 10; i < in.size(); ++i) { in.l[i] *= 0.1f; in.r[i] *= 0.1f; }              // -20 dB
        auto s = quiet();
        s.slowOn = true;
        s.thresholdDb = -30.0f;
        s.slowReleaseMs = 500.0f;
        auto r = run (in, s);
        const float before = r.gS[(size_t) fs * 6 - 1], inPause = r.gS[(size_t) fs * 10 - 1], after = r.gS.back();
        check (std::abs (inPause - before) < 0.1f && after > before + 5.0f, "leveller holds through a pause, then releases",
               fmt ("GR %.2f before, %.2f end of pause, %.2f after", before, inPause, after));
    }

    // ---------------------------------------------------------------- engine independence
    {
        // A +6 dB level change should move the slow engine, not the fast one.
        auto in = noise ((size_t) fs * 16, -24.0);
        for (size_t i = (size_t) fs * 8; i < in.size(); ++i) { in.l[i] *= 2.0f; in.r[i] *= 2.0f; }
        dlc::Settings s;
        s.thresholdDb = -30.0f;
        s.fastCrestDb = 6.0f;
        auto r = run (in, s);
        const double slowA = mean (r.gS, (size_t) fs * 6, (size_t) fs * 8), slowB = mean (r.gS, (size_t) fs * 14, (size_t) fs * 16);
        const double fastA = mean (r.gF, (size_t) fs * 6, (size_t) fs * 8), fastB = mean (r.gF, (size_t) fs * 14, (size_t) fs * 16);
        check (std::abs (slowB - slowA) > 2.0 && std::abs (fastB - fastA) < 0.25, "level step moves only the slow engine",
               fmt ("slow %.2f dB, fast %.2f dB", slowB - slowA, fastB - fastA));
    }
    {
        // Same loudness, more crest: should move the fast engine, not the slow one.
        auto steady = sine ((size_t) fs * 8, 1000.0, -20.0);
        Signal clicks ((size_t) fs * 8);
        for (size_t i = 0; i < clicks.size(); i += 4800)
            addBurst (clicks, i, 48, 1000.0, 0.0);
        // Match loudness via the detector itself.
        auto s = quiet();
        const float lSteady = run (steady, s).lSlow.back(), lClicks = run (clicks, s).lSlow.back();
        const float gainUp = std::pow (10.0f, (lSteady - lClicks) / 20.0f);
        for (size_t i = 0; i < clicks.size(); ++i) { clicks.l[i] *= gainUp; clicks.r[i] *= gainUp; }

        dlc::Settings t;
        t.thresholdDb = -30.0f;
        t.fastCrestDb = 6.0f;
        auto a = run (steady, t), b = run (clicks, t);
        const double slowDiff = mean (b.gS, (size_t) fs * 4, (size_t) fs * 8) - mean (a.gS, (size_t) fs * 4, (size_t) fs * 8);
        std::vector<float> settledA (a.gF.begin() + (long) fs * 2, a.gF.end()), settledB (b.gF.begin() + (long) fs * 2, b.gF.end());
        const double fastA = findDip (settledA).depth, fastB = findDip (settledB).depth;
        check (std::abs (slowDiff) < 1.0 && fastB < -3.0 && fastA > -0.5, "crest change at equal loudness moves only the fast engine",
               fmt ("slow diff %.2f dB, fast GR steady %.2f / clicks %.2f dB", slowDiff, fastA, fastB));
    }
    {
        // K-weighting (an IIR in the sidechain) only shifts detection by its group delay; keep that small.
        // Measured at half depth: the K-filter's high-pass rings for a few ms after the burst's hard edges,
        // which stretches the faint tail of the dip without moving where the gain actually sits.
        auto r = run (burst, burstSettings (10.0f, 0.0f, 1.0f, true));
        const auto d = findDip (r.gF);
        const auto half = findDip (r.gF, 0.5f * d.depth);
        const double offsetMs = (0.5 * (double) (half.first + half.last) - (burstCentre + r.latency)) / fs * 1000.0;
        check (std::abs (offsetMs) < 0.5 && d.depth < -3.0f, "K-weighted detector keeps the envelope within 0.5 ms of the burst",
               fmt ("offset %.3f ms, depth %.1f dB", offsetMs, d.depth));
    }
    {
        // First notes after silence (song start, playback from mid-song) must not be crushed by the fast engine.
        Signal in ((size_t) fs * 3);
        auto tone = sine ((size_t) fs * 2, 440.0, -14.0);
        for (size_t i = 0; i < tone.size(); ++i) { in.l[i + (size_t) fs] = tone.l[i]; in.r[i + (size_t) fs] = tone.r[i]; }
        dlc::Settings s;
        s.slowOn = false;
        auto r = run (in, s);
        check (findDip (r.gF).depth > -1.0f, "entry after silence is not over-compressed by the fast engine",
               fmt ("worst fast GR %.2f dB", findDip (r.gF).depth));
    }
    {
        // Quiet intro: a transient that stands far out of a quiet passage but stays under the threshold is left alone;
        // the same transient with the threshold below it is compressed.
        auto in = noise ((size_t) fs * 3, -60.0);
        addBurst (in, (size_t) fs * 2, 240, 1000.0, -30.0);
        dlc::Settings s;
        s.slowOn = false;
        auto above = run (in, s);
        s.thresholdDb = -50.0f;
        auto below = run (in, s);
        check (findDip (above.gF).depth > -0.5f && findDip (below.gF).depth < -6.0f,
               "transients under the threshold are not compressed, however quiet the passage",
               fmt ("fast GR %.2f dB (threshold -18), %.2f dB (threshold -50)", findDip (above.gF).depth, findDip (below.gF).depth));
    }
    {
        // Sparse beat: a hit's fast GR should not depend on how long the gap before it was (up to the
        // 2 s reference hold), so one hit per bar is treated like one hit per 400 ms.
        auto hits = [&] (double everySeconds)
        {
            auto in = noise ((size_t) fs * 12, -40.0);
            for (double t = 1.0; t < 12.0; t += everySeconds)
                addBurst (in, (size_t) (t * fs), 480, 80.0, -3.0);
            dlc::Settings s;
            s.slowOn = false;
            s.thresholdDb = -40.0f;
            auto r = run (in, s);
            std::vector<float> late (r.gF.begin() + (long) fs * 6, r.gF.end());
            return findDip (late).depth;
        };
        const float dense = hits (0.4), sparse = hits (1.5);
        check (std::abs (sparse - dense) < 1.5f, "sparse hits are not squashed harder than dense ones",
               fmt ("fast GR every 0.4 s %.2f dB, every 1.5 s %.2f dB", dense, sparse));
    }
    // ---------------------------------------------------------------- modes
    {
        // Series: the slow engine hears what the fast engine left, so heavy fast work means less slow work;
        // with the fast engine off, Series levels exactly like Parallel (to within the 35 ms detector shift).
        auto in = noise ((size_t) fs * 12, -24.0);
        for (size_t t = 0; t < in.size(); t += 4800)
            addBurst (in, t, 960, 120.0, -2.0);
        auto at = [&] (dlc::Mode m, bool fastOn)
        {
            dlc::Settings s;
            s.mode = m;
            s.fastOn = fastOn;
            s.thresholdDb = -30.0f;
            s.fastCrestDb = 2.0f;
            s.fastRatio = 6.0f;
            auto r = run (in, s);
            return std::make_pair (mean (r.gS, (size_t) fs * 8, in.size()), mean (r.gF, (size_t) fs * 8, in.size()));
        };
        const auto par = at (dlc::Mode::parallel, true), ser = at (dlc::Mode::series, true);
        const auto parOff = at (dlc::Mode::parallel, false), serOff = at (dlc::Mode::series, false);
        check (ser.first > par.first + 0.5 && std::abs (ser.second - par.second) < 0.01 && std::abs (serOff.first - parOff.first) < 0.1,
               "Series: the slow engine depends on the fast engine's work",
               fmt ("slow GR parallel %.2f, series %.2f dB; fast off: %.2f vs %.2f dB", par.first, ser.first, serOff.first));
    }
    {
        // Fast-led: on steady loud material (no crest) the fast engine takes over most of the reduction;
        // Mix lands between Parallel and Fast-led for both engines.
        auto in = noise ((size_t) fs * 12, -12.0);
        auto at = [&] (dlc::Mode m)
        {
            dlc::Settings s;
            s.mode = m;
            s.thresholdDb = -30.0f;
            auto r = run (in, s);
            return std::make_pair (mean (r.gS, (size_t) fs * 8, in.size()), mean (r.gF, (size_t) fs * 8, in.size()));
        };
        const auto par = at (dlc::Mode::parallel), led = at (dlc::Mode::fastLed), mix = at (dlc::Mode::mix);
        const double shareLed = led.second / (led.first + led.second), sharePar = par.second / (par.first + par.second);
        check (shareLed > 0.5 && sharePar < 0.05, "Fast-led: the fast engine does most of the work",
               fmt ("fast share parallel %.0f%%, fast-led %.0f%%", 100 * sharePar, 100 * shareLed));
        auto between = [] (double v, double a, double b) { return v > std::min (a, b) && v < std::max (a, b); };
        check (between (mix.first, par.first, led.first) && between (mix.second, par.second, led.second),
               "Mix sits between Parallel and Fast-led for both engines",
               fmt ("slow %.2f < %.2f < %.2f dB (fast likewise)", led.first, mix.first, par.first));
    }
    {
        // Switching modes while compressing glides: no gain step bigger than the music itself causes.
        auto in = noise ((size_t) fs * 6, -12.0);
        for (size_t t = 0; t < in.size(); t += 3000)
            addBurst (in, t, 300, 900.0, -1.0);
        dlc::Settings s;
        s.thresholdDb = -30.0f;
        double staticStep = 0;
        for (auto mode : allModes)
        {
            s.mode = mode;
            auto r = run (in, s);
            for (size_t i = 1; i < r.l.size(); ++i)
                staticStep = std::max (staticStep, (double) std::abs ((r.gS[i] + r.gF[i]) - (r.gS[i - 1] + r.gF[i - 1])));
        }
        auto r = run (in, s, 256, [&] (dlc::DualLoudnessCore& core, size_t start)
        {
            auto t = s;
            t.mode = allModes[(start / 2048) % 4];   // a new mode every 43 ms
            core.setSettings (t);
        });
        double step = 0;
        for (size_t i = 1; i < r.l.size(); ++i)
            step = std::max (step, (double) std::abs ((r.gS[i] + r.gF[i]) - (r.gS[i - 1] + r.gF[i - 1])));
        check (step < 1.5 * staticStep + 0.01, "switching modes while compressing does not jump the gain",
               fmt ("max step %.3f dB/sample (static modes %.3f)", step, staticStep));
    }

    // ---------------------------------------------------------------- artifacts: any signal
    {
        // A steady tone under 5-18 dB of reduction comes out undistorted: every mode, both detectors, the
        // fastest and the default attack/release, 20 Hz to 15 kHz. The 5 ms window ripples at twice a bass
        // note's frequency; without the ripple hold this fails below 50 Hz.
        double worst = -300;
        std::string where;
        for (auto mode : allModes)
            for (bool k : { true, false })
                for (float attack : { 0.5f, 10.0f })
                    for (double f : { 20.0, 30.0, 50.0, 100.0, 1000.0, 5000.0, 15000.0 })
                    {
                        auto in = sine ((size_t) fs * 12, f, -6.0);   // 12 s: the leveller has settled for the last second
                        dlc::Settings s;
                        s.mode = mode;
                        s.kWeighted = k;
                        s.thresholdDb = -30.0f;
                        s.fastCrestDb = mode == dlc::Mode::parallel || mode == dlc::Mode::series ? 0.0f : 6.0f;
                        s.fastRatio = 4.0f;
                        s.fastAttackMs = attack;
                        s.fastReleaseMs = attack < 1.0f ? 5.0f : 100.0f;
                        auto r = run (in, s);
                        const double d = thdN (r.l, f);
                        if (d > worst)
                        {
                            worst = d;
                            where = fmt ("%.0f Hz, attack %.1f ms", f, attack) + ", " + modeName (mode) + (k ? ", K" : ", RMS");
                        }
                    }
        check (worst < -100.0, "steady tones under compression: no distortion, 20 Hz - 15 kHz, all modes and settings",
               fmt ("worst THD+N %.1f dB", worst) + " (" + where + ")");
    }
    {
        // A new hit arriving while the gain is still releasing joins it smoothly instead of at a corner: with a
        // 100 ms release, the gain's content above 200 Hz is no higher than with a 20 ms release (where the gain
        // has recovered before the next hit). Without the join it was 15 dB higher.
        auto hfShare = [] (const std::vector<float>& gDb)
        {
            // Energy above 200 Hz of the linear gain: subtract a 200 Hz windowed-sinc low-pass (2001 taps).
            const int taps = 2001, half = taps / 2;
            std::vector<double> h ((size_t) taps);
            double sum = 0;
            for (int i = 0; i < taps; ++i)
            {
                const double x = i - half, w = 0.42 - 0.5 * std::cos (2 * pi * i / (taps - 1)) + 0.08 * std::cos (4 * pi * i / (taps - 1));
                h[(size_t) i] = w * (x == 0 ? 2 * 200.0 / fs : std::sin (2 * pi * 200.0 / fs * x) / (pi * x));
                sum += h[(size_t) i];
            }
            const size_t a = (size_t) fs * 2, b = (size_t) fs * 4;
            double high = 0, total = 0;
            for (size_t n = a; n < b; ++n)
            {
                double lp = 0;
                for (int i = 0; i < taps; ++i)
                    lp += h[(size_t) i] / sum * std::pow (10.0, gDb[n + (size_t) i - (size_t) half] / 20.0);
                const double g = std::pow (10.0, gDb[n] / 20.0);
                high += (g - lp) * (g - lp);
                total += g * g;
            }
            return 10.0 * std::log10 (high / total);
        };
        Signal in ((size_t) fs * 5);
        for (size_t i = 0; i < in.size(); ++i)
        {
            const size_t ph = i % 12000;
            const double env = 0.1 + (ph < 1440 ? 0.694 * 0.5 * (1 - std::cos (2 * pi * (double) ph / 1440.0)) : 0.0);
            in.l[i] = in.r[i] = (float) (env * std::sin (2 * pi * 1000.0 * (double) i / fs));
        }
        auto withRelease = [&] (float releaseMs)
        {
            dlc::Settings s;
            s.mode = dlc::Mode::fastLed;
            s.slowOn = false;
            s.thresholdDb = -30.0f;
            s.fastCrestDb = 0.0f;
            s.fastRatio = 6.0f;
            s.fastAttackMs = 2.0f;
            s.fastReleaseMs = releaseMs;
            return hfShare (run (in, s).gF);
        };
        const double shortRel = withRelease (20.0f), longRel = withRelease (100.0f);
        check (longRel < shortRel + 3.0, "a hit during a release joins it smoothly (no corner splatter)",
               fmt ("gain energy above 200 Hz: release 20 ms %.1f dB, 100 ms %.1f dB", shortRel, longRel));
    }
    {
        // Long time constants at high sample rates: the leveller still reaches its target (recursive state in
        // double; with float state it stalled 0.4-0.9 dB short at 192 kHz).
        const double rate = 192000.0;
        double worst = 0;
        for (int phase = 0; phase < 2; ++phase)
        {
            const size_t n = (size_t) (rate * 36.0);
            std::vector<float> l (n), r (n), ls (n), gs (n);
            std::mt19937 rng (1);
            std::normal_distribution<float> d (0.0f, 0.1f);
            for (size_t i = 0; i < n; ++i)
            {
                const float k = phase == 1 && i < (size_t) (rate * 4) ? 4.0f : 1.0f;   // phase 1: loud first, then release
                l[i] = d (rng) * k;
                r[i] = d (rng) * k;
            }
            dlc::DualLoudnessCore core;
            dlc::Settings s;
            s.fastOn = false;
            s.thresholdDb = -40.0f;
            s.slowRatio = 4.0f;
            s.slowAttackMs = 2000.0f;
            s.slowReleaseMs = 4000.0f;
            s.slowWindowSeconds = 3.0f;
            core.setSettings (s);
            core.prepare (rate, 2);
            for (size_t st = 0; st < n; st += 512)
            {
                const int k = (int) std::min<size_t> (512, n - st);
                float* ch[2] = { l.data() + st, r.data() + st };
                dlc::Trace t {};
                t.slowGainDb = gs.data() + st;
                t.slowLoudness = ls.data() + st;
                core.process (ch, 2, k, &t);
            }
            double e = 0;
            for (size_t i = n - (size_t) rate; i < n; ++i)
                e += gs[i] - dlc::gainComputer (ls[i], s.thresholdDb, s.slowRatio, dlc::DualLoudnessCore::slowKneeDb);
            worst = std::max (worst, std::abs (e / rate));
        }
        check (worst < 0.03, "192 kHz, 2 s attack / 4 s release: the leveller reaches its target", fmt ("worst error %.3f dB", worst));
    }
    {
        // NaN or infinity from the host passes out with the delayed audio and leaves no trace in the detector.
        auto in = noise ((size_t) fs * 4, -12.0);
        in.l[48000] = std::numeric_limits<float>::quiet_NaN();
        in.r[48001] = std::numeric_limits<float>::infinity();
        dlc::Settings s;
        s.thresholdDb = -30.0f;
        auto r = run (in, s);
        auto clean = noise ((size_t) fs * 4, -12.0);
        auto ref = run (clean, s);
        bool finiteAfter = true;
        for (size_t i = 48002 + (size_t) r.latency; i < r.l.size(); ++i)
            finiteAfter = finiteAfter && std::isfinite (r.l[i]) && std::isfinite (r.r[i]) && std::isfinite (r.gS[i]) && std::isfinite (r.gF[i]);
        const double grDiff = std::abs (mean (r.gS, (size_t) fs * 3, r.gS.size()) - mean (ref.gS, (size_t) fs * 3, ref.gS.size()));
        check (finiteAfter && grDiff < 0.5, "a NaN/inf input sample does not poison the compressor",
               fmt ("output finite after it passes; slow GR differs from clean run by %.2f dB", grDiff));
    }
    {
        // Stereo link is symmetric: swapping channels swaps the outputs and leaves the gain unchanged.
        auto in = noise ((size_t) fs * 2, -40.0);
        for (size_t i = 30000; i < 30200; ++i)
            in.l[i] += 0.8f * (float) std::sin (2.0 * pi * 1000.0 * (double) i / fs);
        Signal swapped (in.size());
        swapped.l = in.r;
        swapped.r = in.l;
        dlc::Settings s;
        auto a = run (in, s), b = run (swapped, s);
        check (a.gF == b.gF && a.gS == b.gS && a.l == b.r && a.r == b.l, "stereo link is symmetric under a channel swap");
    }

    // ---- Meter ballistics (plugin-qa meter checks; reference: ArcVu VU, IEC 60268-17 / ANSI C16.5) ----
    // The VU reading of a sine is its RMS; a step reaches 99 % in 300 ms (+/-10 %) with 1-1.5 % overshoot and
    // falls the same way; the peak lamp holds 3 s, then falls with a 1.6 s time constant; PEAK holds 5 s.
    {
        struct Trace { std::vector<double> vu, peak, value; };
        auto meter = [] (double rate, int block, const std::function<double (size_t)>& x, double seconds)
        {
            dlc::LevelMeter m;
            m.prepare (rate, 2);
            Trace t;
            const size_t n = (size_t) (seconds * rate);
            std::vector<float> l ((size_t) block), r ((size_t) block);
            for (size_t i = 0; i < n; i += (size_t) block)
            {
                const int len = (int) std::min ((size_t) block, n - i);
                for (int k = 0; k < len; ++k) { l[(size_t) k] = (float) x (i + (size_t) k); r[(size_t) k] = 0.0f; }
                const float* ch[] = { l.data(), r.data() };
                for (int k = 0; k < len; ++k)
                {
                    const float* one[] = { ch[0] + k, ch[1] + k };
                    m.process (one, 2, 1);
                    t.vu.push_back (std::pow (10.0, m.vuDb (0) / 20.0));
                    t.peak.push_back (m.peakDb (0));
                    t.value.push_back (m.valueDb (0));
                }
            }
            return t;
        };
        const double amp = std::pow (10.0, -6.0 / 20.0), rms = amp / std::sqrt (2.0);

        double worstCal = 0.0;
        for (double rate : { 44100.0, 48000.0, 96000.0 })
            for (double f : { 100.0, 1000.0, 10000.0 })
            {
                auto t = meter (rate, 512, [&] (size_t i) { return amp * std::sin (2.0 * pi * f * (double) i / rate); }, 3.0);
                double sum = 0.0; const size_t a = (size_t) (2.0 * rate);
                for (size_t i = a; i < t.vu.size(); ++i) sum += t.vu[i];
                worstCal = std::max (worstCal, std::abs (20.0 * std::log10 (sum / (double) (t.vu.size() - a) / rms)));
            }
        check (worstCal < 0.2, "VU calibration: a sine reads its RMS at 100 Hz, 1 kHz, 10 kHz and 44.1 / 48 / 96 kHz",
               fmt ("worst error %.3f dB (limit 0.2 dB)", worstCal));

        auto stepTimes = [&] (double rate, int block, double& riseMs, double& overshootPct, double& fallMs)
        {
            const double on = 2.0;
            auto t = meter (rate, block, [&] (size_t i) { return (double) i < on * rate ? amp * std::sin (2.0 * pi * 1000.0 * (double) i / rate) : 0.0; }, 4.0);
            double fin = 0.0; for (size_t i = (size_t) (1.5 * rate); i < (size_t) (on * rate); ++i) fin += t.vu[i];
            fin /= 0.5 * rate;
            size_t i99 = 0; while (i99 < t.vu.size() && t.vu[i99] < 0.99 * fin) ++i99;
            double mx = 0.0; for (size_t i = 0; i < (size_t) (on * rate); ++i) mx = std::max (mx, t.vu[i]);
            size_t j = (size_t) (on * rate); while (j < t.vu.size() && t.vu[j] > 0.01 * fin) ++j;
            riseMs = 1000.0 * (double) i99 / rate; overshootPct = 100.0 * (mx / fin - 1.0); fallMs = 1000.0 * ((double) j / rate - on);
        };
        double rise = 0, over = 0, fall = 0, rise2 = 0, over2 = 0, fall2 = 0;
        stepTimes (48000.0, 512, rise, over, fall);
        stepTimes (96000.0, 37, rise2, over2, fall2);
        check (rise > 270.0 && rise < 330.0, "VU rise: a step reaches 99 % in 300 ms +/- 10 %", fmt ("%.1f ms", rise));
        check (over >= 0.5 && over <= 1.5, "VU overshoot within the instrument's 1-1.5 % (ArcVu: about 1 %)", fmt ("%.2f %%", over));
        check (fall > 270.0 && fall < 330.0, "VU fall: back to 1 % in 300 ms +/- 10 % (rise and fall share the movement)", fmt ("%.1f ms", fall));
        check (std::abs (rise - rise2) < 1.0 && std::abs (fall - fall2) < 1.0 && std::abs (over - over2) < 0.05,
               "VU ballistics do not depend on sample rate or block size (48 kHz / 512 vs 96 kHz / 37)",
               fmt ("rise %.1f vs %.1f ms, fall %.1f ms", rise, rise2, fall2));

        {
            const double rate = 48000.0;
            auto t = meter (rate, 256, [&] (size_t i) { return i == 4800 ? 0.5 : (i == 9600 ? 2.0 : 0.0); }, 12.0);
            auto at = [&] (const std::vector<double>& v, double sec) { return v[(size_t) (sec * rate)]; };
            const double held = at (t.peak, 0.2 + 2.95), fallen = at (t.peak, 0.2 + 3.0 + 1.6);
            check (std::abs (held - 6.0206) < 0.01 && std::abs (fallen - (6.0206 - 8.6859)) < 0.1,
                   "peak lamp: holds 3 s, then falls with a 1.6 s time constant (8.7 dB in 1.6 s, as ArcVu)",
                   fmt ("held %.2f dB, 1.6 s after the hold %.2f dB (expected %.2f)", held, fallen, 6.0206 - 8.6859));
            check (std::abs (at (t.value, 0.2 + 4.95) - 6.0206) < 0.01 && at (t.value, 0.2 + 5.05) < -150.0,
                   "PEAK number holds the highest sample 5 s, then drops to the live value",
                   fmt ("%.2f dB at 4.95 s, %.1f dB at 5.05 s", at (t.value, 5.15), at (t.value, 5.25)));
            check (at (t.peak, 0.21) > 6.0 && std::isfinite (at (t.peak, 0.21)),
                   "over-full-scale input (+6 dBFS) reads above 0 dB without wrapping", fmt ("%.2f dB", at (t.peak, 0.21)));
        }
        {
            dlc::LevelMeter m; m.prepare (48000.0, 2);
            std::vector<float> l (48000, 0.0f), r (48000, 0.0f);
            for (size_t i = 0; i < l.size(); ++i) l[i] = (float) (amp * std::sin (2.0 * pi * 1000.0 * (double) i / 48000.0));
            const float* ch[] = { l.data(), r.data() };
            m.process (ch, 2, (int) l.size());
            const bool silentFloor = m.vuDb (1) <= -150.0f && m.peakDb (1) <= -150.0f && std::isfinite (m.vuDb (1));
            check (silentFloor && m.vuDb (0) > -10.0f, "silence reads the floor (never NaN); channels are metered independently (loud L, silent R)",
                   fmt ("L %.1f dB, R %.0f dB", m.vuDb (0), m.vuDb (1)));
        }
    }

    // ---------------------------------------------------------------- autogain and delta
    {
        // Noise with a loud and a quiet section, compressed by both engines.
        auto programme = [] (size_t seconds)
        {
            auto s = noise ((size_t) fs * seconds, -12.0, 7);
            for (size_t i = 0; i < s.size(); ++i)
                if ((i / (size_t) (4 * fs)) % 2 == 1)
                {
                    s.l[i] *= 0.3f;
                    s.r[i] *= 0.3f;
                }
            return s;
        };
        auto compressing = [] (dlc::Mode m)
        {
            dlc::Settings s;
            s.mode = m;
            s.thresholdDb = -30.0f;
            s.slowRatio = 4.0f;
            s.fastCrestDb = 3.0f;
            return s;
        };
        // Steady material: the output's integrated loudness matches the input's, in every mode.
        {
            const auto steady = noise ((size_t) fs * 20, -12.0, 7);
            const size_t from = (size_t) (6 * fs), to = steady.size();
            double worstLu = 0.0, worstOff = 0.0;
            std::string perMode;
            for (auto m : allModes)
            {
                auto s = compressing (m);
                const auto off = run (steady, s);
                s.autoGain = true;
                const auto on = run (steady, s);
                const auto lat = (size_t) on.latency;
                const double lin = integratedLufs (steady.l, steady.r, from - lat, to - lat);
                const double d = integratedLufs (on.l, on.r, from, to) - lin;
                worstLu = std::max (worstLu, std::abs (d));
                worstOff = std::max (worstOff, lin - integratedLufs (off.l, off.r, from, to));
                perMode += std::string (modeName (m)) + fmt (" %+.2f ", d);
            }
            check (worstLu < 0.5 && worstOff > 10.0, "autogain: steady compressed output is as loud as the input (BS.1770 integrated), every mode",
                   perMode + fmt ("LU (without autogain up to %.1f dB quieter)", worstOff));
        }

        // Loud and quiet sections: autogain makes up the average, it does not undo the leveller's work between them.
        const auto in = programme (32);
        const size_t from = (size_t) (8 * fs), to = in.size();
        {
            double worstContrast = 0.0, worstLu = 0.0;
            for (auto m : allModes)
            {
                auto s = compressing (m);
                const auto off = run (in, s);
                s.autoGain = true;
                const auto on = run (in, s);
                const auto lat = (size_t) on.latency;
                // sections 16-20 s (loud) and 20-24 s (quiet), skipping each section's first second
                auto contrast = [&] (const Run& r)
                {
                    return integratedLufs (r.l, r.r, (size_t) (17 * fs) + lat, (size_t) (20 * fs) + lat)
                         - integratedLufs (r.l, r.r, (size_t) (21 * fs) + lat, (size_t) (24 * fs) + lat);
                };
                worstContrast = std::max (worstContrast, std::abs (contrast (on) - contrast (off)));
                worstLu = std::max (worstLu, std::abs (integratedLufs (on.l, on.r, from, to) - integratedLufs (in.l, in.r, from - lat, to - lat)));
            }
            check (worstContrast < 1.0 && worstLu < 1.0, "autogain on 4 s loud/quiet sections: keeps the leveller's contrast, matches integrated loudness",
                   fmt ("contrast changed by at most %.2f dB, integrated within %.2f LU", worstContrast, worstLu));
        }

        // Input gain drives the compressor; autogain matches the loudness of what came in, before Input.
        {
            auto s = compressing (dlc::Mode::parallel);
            s.autoGain = true;
            s.inputDb = 12.0f;
            dlc::DualLoudnessCore core;
            core.setSettings (s);
            core.prepare (fs, 2);
            Run r;
            r.l = in.l;
            r.r = in.r;
            for (size_t start = 0; start < in.size(); start += 256)
            {
                const int len = (int) std::min ((size_t) 256, in.size() - start);
                float* ch[2] = { r.l.data() + start, r.r.data() + start };
                core.process (ch, 2, len);
            }
            const int lat = core.latencySamples();
            const double d = integratedLufs (r.l, r.r, from, to) - integratedLufs (in.l, in.r, from - (size_t) lat, to - (size_t) lat);
            check (std::abs (d) < 0.5, "autogain with +12 dB Input: output matches the loudness before Input", fmt ("%.2f LU", d));
        }

        // Nothing compressed: autogain on leaves the output a bit-exact delayed input.
        {
            auto s = quiet();
            s.autoGain = true;
            const auto in2 = noise ((size_t) fs * 3, -20.0, 3);
            const auto r = run (in2, s);
            double maxErr = 0.0;
            for (size_t i = (size_t) r.latency; i < in2.size(); ++i)
                maxErr = std::max (maxErr, (double) std::abs (r.l[i] - in2.l[i - (size_t) r.latency]));
            check (maxErr == 0.0, "autogain on, nothing compressed: output is still a bit-exact delayed input", fmt ("max error %.3g", maxErr));
        }

        // Pauses and breaks: the measurement is gated, so autogain holds instead of swelling in the silence.
        {
            auto s = compressing (dlc::Mode::parallel);
            s.autoGain = true;
            auto withGap = noise ((size_t) fs * 20, -12.0, 9);
            for (size_t i = (size_t) (10 * fs); i < (size_t) (15 * fs); ++i)
                withGap.l[i] = withGap.r[i] = 0.0f;
            std::vector<float> agDb;
            dlc::DualLoudnessCore core;
            core.setSettings (s);
            core.prepare (fs, 2);
            auto copy = withGap;
            for (size_t start = 0; start < copy.size(); start += 480)
            {
                float* ch[2] = { copy.l.data() + start, copy.r.data() + start };
                core.process (ch, 2, (int) std::min ((size_t) 480, copy.size() - start));
                agDb.push_back (core.meterAutoGainDb);
            }
            auto at = [&] (double t) { return agDb[(size_t) (t * fs / 480.0)]; };
            const float before = at (9.9), inGap = at (14.9), after = at (16.0);
            check (before > 3.0f && std::abs (inGap - before) < 0.1f && std::abs (after - before) < 0.5f,
                   "autogain holds through a 5 s pause (no swell in the silence)", fmt ("%.2f dB before, %.2f in the gap, %.2f after", before, inGap, after));
        }

        // A threshold move is followed within seconds, although the average otherwise spans 10 s: 6 s after the move
        // (the leveller is still letting go, release 2.5 s) the make-up is within 1 dB of the reduction applied then.
        {
            auto s = compressing (dlc::Mode::parallel);
            s.autoGain = true;
            const auto steady = noise ((size_t) fs * 30, -12.0, 11);
            float before = 0.0f, after = 0.0f;
            const auto r = run (steady, s, 480, [&] (dlc::DualLoudnessCore& core, size_t start)
            {
                if (start == (size_t) (20 * fs))
                {
                    before = core.meterAutoGainDb;
                    auto t = s;
                    t.thresholdDb = -20.0f;
                    core.setSettings (t);
                }
                if (start == (size_t) (26 * fs))
                    after = core.meterAutoGainDb;
            });
            auto reduction = [&] (double t)   // mean reduction over the 0.5 s before t
            {
                double sum = 0.0;
                const size_t a0 = (size_t) ((t - 0.5) * fs), a1 = (size_t) (t * fs);
                for (size_t i = a0; i < a1; ++i)
                    sum += r.gS[i] + r.gF[i];
                return -sum / (double) (a1 - a0);
            };
            const double was = reduction (20.0), now = reduction (26.0);
            check (std::abs (before - was) < 1.0 && was - now > 2.0 && std::abs (after - now) < 1.0,
                   "autogain follows a threshold change: within 1 dB of the reduction 6 s later",
                   fmt ("reduction %.2f -> %.2f dB, make-up %.2f -> ", was, now, before) + fmt ("%.2f dB", after));
        }

        // An Input move with Autogain on (Input is drive at constant loudness): the leveller is not frozen by it (an
        // Input drop is not a quiet passage), and the make-up memory is held short while the leveller settles. From
        // 3 s on the output stays within 1 LU of the input's loudness (before Input) and is within 0.5 LU at 10 s, both
        // ways. Before 2026-11-25: -12.1 LU for 4 s after +24 -> 0 dB, then +4.2 LU at 10 s; with the long memory
        // +2.4 LU at 6 s, and -5.9 LU 1 s after 0 -> +24. Left: the first ~2 s of +24 -> 0 hit the 24 dB make-up limit.
        {
            const auto steady = noise ((size_t) fs * 30, -12.0, 13);
            std::string curves;
            double worstLate = 0.0, worstEnd = 0.0;
            for (auto [fromDb, toDb] : { std::pair { 24.0f, 0.0f }, std::pair { 18.0f, 0.0f }, std::pair { 0.0f, 24.0f } })
            {
                auto s = compressing (dlc::Mode::parallel);
                s.autoGain = true;
                s.inputDb = fromDb;
                const auto r = run (steady, s, 480, [&] (dlc::DualLoudnessCore& core, size_t start)
                {
                    if (start == (size_t) (15 * fs))
                    {
                        auto t = s;
                        t.inputDb = toDb;
                        core.setSettings (t);
                    }
                });
                const auto lat = (size_t) r.latency;
                auto excess = [&] (double t)   // output minus input loudness over the second before t
                {
                    const size_t a = (size_t) ((t - 1.0) * fs), b = (size_t) (t * fs);
                    return integratedLufs (r.l, r.r, a + lat, b + lat) - integratedLufs (steady.l, steady.r, a, b);
                };
                curves += fmt ("%+.0f->%+.0f dB:", fromDb, toDb);
                for (double after : { 1.0, 2.0, 3.0, 4.0, 6.0, 8.0, 10.0 })
                {
                    curves += fmt (" %+.1f", excess (15.0 + after));
                    if (after >= 3.0)
                        worstLate = std::max (worstLate, std::abs (excess (15.0 + after)));
                }
                curves += " LU; ";
                worstEnd = std::max (worstEnd, std::abs (excess (25.0)));
            }
            check (worstLate < 1.0 && worstEnd < 0.5, "autogain follows an Input move: no frozen leveller, matched again within 3 s (1-10 s curves)", curves);
        }

        // Host bypass while compressing, with Input/Output set, Autogain, Mix and Delta: every sample's gain (output
        // over the delayed input) lies between the processed gain and 1 (the dry signal), so entering and leaving
        // bypass is a crossfade and never a blast or a drop. Reported: how far outside that interval it strays.
        {
            const auto prog = noise ((size_t) fs * 6, -12.0, 17);
            double worstDb = 0.0;
            int combos = 0;
            for (auto [inDb, outDb] : { std::pair { 12.0f, -6.0f }, std::pair { -12.0f, 6.0f } })
                for (bool ag : { false, true })
                    for (float mix : { 1.0f, 0.5f })
                        for (bool delta : { false, true })
                        {
                            auto s = compressing (dlc::Mode::parallel);
                            s.inputDb = inDb;
                            s.outputDb = outDb;
                            s.autoGain = ag;
                            s.mix = mix;
                            s.delta = delta;
                            // The reference freezes the autogain measurement over the same second, as bypass does.
                            auto script = [&] (bool bypass)
                            {
                                return [&, bypass] (dlc::DualLoudnessCore& core, size_t start)
                                {
                                    auto t = s;
                                    t.learnAutoGain = ! (start >= (size_t) (3 * fs) && start < (size_t) (4 * fs));
                                    t.bypass = bypass && ! t.learnAutoGain;
                                    core.setSettings (t);
                                };
                            };
                            const auto processed = run (prog, s, 256, script (false));
                            const auto bypassed = run (prog, s, 256, script (true));
                            const auto lat = (size_t) processed.latency;
                            for (size_t i = (size_t) (2.5 * fs); i < (size_t) (5 * fs); ++i)
                            {
                                const double dry = prog.l[i - lat];
                                if (std::abs (dry) < 1.0e-3)
                                    continue;
                                const double gp = processed.l[i] / dry, gb = bypassed.l[i] / dry;
                                const double lo = std::min (gp, 1.0), hi = std::max (gp, 1.0);
                                if (gb > hi * 1.0001 || gb < lo * 0.9999)
                                    worstDb = std::max (worstDb, std::abs (20.0 * std::log10 (std::max (1.0e-9, gb > hi ? gb / hi : lo / gb))));
                            }
                            ++combos;
                        }
            check (worstDb < 0.1, "host bypass while compressing (Input/Output, Autogain, Mix, Delta): a crossfade between processed and dry",
                   fmt ("%.0f combinations; largest step outside the processed..dry interval %.3f dB", combos, worstDb));
        }

        // Delta: what the compression takes away. Compressed + delta nulls against the delayed input; below
        // threshold delta is exact silence; Output and Autogain do not leak into it.
        {
            auto s = compressing (dlc::Mode::parallel);
            s.mix = 0.7f;
            const auto wet = run (in, s);
            s.delta = true;
            const auto delta = run (in, s);
            s.outputDb = 6.0f;
            s.autoGain = true;
            const auto deltaTrimmed = run (in, s);
            const auto lat = (size_t) wet.latency;
            double nullErr = 0.0, trimErr = 0.0, deltaPeak = 0.0;
            for (size_t i = lat + (size_t) fs; i < in.size(); ++i)
            {
                nullErr = std::max (nullErr, (double) std::abs (wet.l[i] + delta.l[i] - in.l[i - lat]));
                trimErr = std::max (trimErr, (double) std::abs (deltaTrimmed.l[i] - delta.l[i]));
                deltaPeak = std::max (deltaPeak, (double) std::abs (delta.l[i]));
            }
            auto q = quiet();
            q.delta = true;
            const auto silent = run (noise ((size_t) fs, -20.0, 5), q);
            double silentPeak = 0.0;
            for (float v : silent.l)
                silentPeak = std::max (silentPeak, (double) std::abs (v));
            check (nullErr < 1.0e-6 && deltaPeak > 0.05 && trimErr < 1.0e-6 && silentPeak == 0.0,
                   "delta: compressed + delta = delayed input; silent when nothing is compressed; Output and Autogain stay out",
                   fmt ("null %.2g, peak %.3f, trim leak %.2g", nullErr, deltaPeak, trimErr));

            // Input +10 dB with Autogain on: Delta gives the Input gain back (exactly -10 dB against Autogain off,
            // same compression), so driving Input does not make Delta jump in level on switching.
            auto d = compressing (dlc::Mode::series);
            d.inputDb = 10.0f;
            d.delta = true;
            const auto driven = run (in, d);
            d.autoGain = true;
            const auto drivenAg = run (in, d);
            const float back = std::pow (10.0f, -10.0f / 20.0f);
            double driveErr = 0.0, drivenPeak = 0.0;
            for (size_t i = lat + (size_t) fs; i < in.size(); ++i)
            {
                driveErr = std::max (driveErr, (double) std::abs (drivenAg.l[i] - driven.l[i] * back));
                drivenPeak = std::max (drivenPeak, (double) std::abs (driven.l[i]));
            }
            check (driveErr < 1.0e-6 && drivenPeak > 0.05, "delta with Autogain gives back the Input gain",
                   fmt ("error %.2g against delta x -10 dB (peak %.3f)", driveErr, drivenPeak));
        }

        // Toggling Delta and Autogain mid-stream glides (no click).
        {
            auto s = compressing (dlc::Mode::parallel);
            const auto tone = sine ((size_t) fs * 6, 100.0, -12.0);
            const auto r = run (tone, s, 256, [&] (dlc::DualLoudnessCore& core, size_t start)
            {
                auto t = s;
                t.autoGain = start >= (size_t) (2 * fs);
                t.delta = start >= (size_t) (4 * fs) && start < (size_t) (5 * fs);
                core.setSettings (t);
            });
            float maxStep = 0.0f;
            for (size_t i = (size_t) fs; i < r.l.size(); ++i)
                maxStep = std::max (maxStep, std::abs (r.l[i] - r.l[i - 1]));
            // A 100 Hz sine at -12 dBFS moves at most 0.25 * 2 pi 100 / 48000 = 0.0033 per sample before make-up.
            check (maxStep < 0.012f, "switching Autogain and Delta mid-stream glides without a click", fmt ("largest sample step %.4f", maxStep));
        }
    }

    // CREST after silence: lFast - lSlow is only a crest once the slow detector has heard a fast window (before that
    // lSlow is the -200 floor and the difference read ~190 dB). Silence -> noise with a hit, then a pause and again,
    // through the readout as the plugin feeds it, at two rates, three windows and two block sizes.
    {
        float worst = -1000.0f, hit = 1000.0f;
        for (double rate : { 44100.0, 96000.0 })
            for (float window : { 0.2f, 0.4f, 3.0f })
                for (int block : { 32, 512 })
                {
                    dlc::Settings s;
                    s.slowWindowSeconds = window;
                    dlc::DualLoudnessCore core;
                    core.setSettings (s);
                    core.prepare (rate, 2);
                    dlc::ReadoutWindow readout;
                    readout.prepare (rate);
                    std::mt19937 rng (3);
                    std::normal_distribution<float> d (0.0f, 0.05f);
                    std::vector<float> l ((size_t) block), r ((size_t) block);
                    float maxCrest = -1000.0f, hitCrest = -1000.0f;
                    const size_t total = (size_t) (8.0 * rate);
                    for (size_t start = 0; start < total; start += (size_t) block)
                    {
                        for (int i = 0; i < block; ++i)
                        {
                            const double t = (double) (start + (size_t) i) / rate;
                            const bool sound = (t >= 1.0 && t < 4.0) || t >= 6.0;   // silence, sound, pause, sound
                            const bool isHit = std::fmod (t, 1.0) > 0.5 && std::fmod (t, 1.0) < 0.505;
                            l[(size_t) i] = r[(size_t) i] = sound ? d (rng) * (isHit ? 10.0f : 1.0f) : 0.0f;
                        }
                        float* ch[2] = { l.data(), r.data() };
                        core.setSettings (s);   // every block, as the plugin does
                        core.process (ch, 2, block);
                        readout.add (core.meterLoudness, core.meterCrest, block);
                        maxCrest = std::max (maxCrest, readout.crest());
                        if ((double) start / rate > 3.0 && (double) start / rate < 3.6)
                            hitCrest = std::max (hitCrest, readout.crest());
                    }
                    worst = std::max (worst, maxCrest);
                    hit = std::min (hit, hitCrest);
                }
        check (worst < 40.0f && hit > 10.0f, "CREST after silence: no reading before the detector has context; hits still read",
               fmt ("largest crest %.1f dB (190 before the fix), smallest hit %.1f dB", worst, hit));
    }

    // The running means rebuild their sums every window, so rounding left by an extreme passage does not stay. The
    // plugin calls setSettings every block: an unchanged length must not restart the rebuild (it never finished).
    {
        auto residue = [] (auto& mean, auto&& keepLength)
        {
            for (int i = 0; i < 20000; ++i)
            {
                if (i % 512 == 0)
                    keepLength();
                mean.push (i < 1000 ? 1.0e16 : 1.0e-3);   // an extreme finite burst, then ordinary energy
            }
            double worstErr = 0.0;
            for (int i = 0; i < 3000; ++i)
                worstErr = std::max (worstErr, std::abs (mean.push (1.0e-3) - 1.0e-3));
            return worstErr;
        };
        dlc::MovingMean box;
        box.prepare (3000);
        box.setLength (3000);
        const double boxErr = residue (box, [&] { box.setLength (3000); });
        dlc::SlowMeans slow;
        const int lengths[] = { 1500, 3000, 6000 };
        slow.prepare (lengths);
        slow.select (1);
        const double slowErr = residue (slow, [&] { slow.select (1); });
        check (boxErr < 1.0e-12 && slowErr < 1.0e-12, "running means recover exactly from an extreme passage (setLength / select every block)",
               fmt ("error after 1e16: %.2g, %.2g (was 1e-3, the whole mean, before the fix)", boxErr, slowErr));
    }

    // LOUDNESS and CREST readouts: 2 s window. Loudness alternating -10 / -30 LUFS every 100 ms reads their
    // energy mean steadily (not jumping 20 dB); silence is skipped; a crest spike holds for 2 s, then lets go.
    {
        const double fs = 48000.0;
        const int block = 480;   // 10 ms
        dlc::ReadoutWindow w;
        w.prepare (fs);
        float lo = 1000.0f, hi = -1000.0f;
        for (int b = 0; b < 600; ++b)   // 6 s
        {
            w.add ((b / 10) % 2 == 0 ? -10.0f : -30.0f, 3.0f, block);
            if (b >= 200)
            {
                lo = std::min (lo, w.loudness());
                hi = std::max (hi, w.loudness());
            }
        }
        const float expected = (float) (10.0 * std::log10 (0.5 * (0.1 + 0.001)));   // -12.97
        for (int b = 0; b < 100; ++b)
            w.add (-200.0f, -100.0f, block);   // 1 s of silence: still the music's loudness
        const float afterGap = w.loudness();
        w.add (-14.0f, 12.0f, block);          // one hit
        bool held = true;
        for (int b = 0; b < 190; ++b)          // 1.9 s later it still shows
        {
            w.add (-14.0f, 2.0f, block);
            held = held && w.crest() >= 12.0f;
        }
        for (int b = 0; b < 30; ++b)
            w.add (-14.0f, 2.0f, block);
        const float released = w.crest();
        check (hi - lo < 0.6f && std::abs (hi - expected) < 0.6f && std::abs (afterGap - expected) < 0.6f && held
                   && std::abs (released - 2.0f) < 1.0e-6f,
               "readouts: loudness is a steady 2 s energy mean that skips silence; crest holds the hit for 2 s",
               fmt ("loudness %.2f..%.2f LUFS, crest after 2.2 s %.1f dB", lo, hi, released));
    }

    std::printf ("\n%s (%d failed)\n", failures == 0 ? "ALL PASSED" : "FAILURES", failures);
    return failures == 0 ? 0 : 1;
}
