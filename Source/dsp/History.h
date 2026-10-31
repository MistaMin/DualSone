#pragma once

// Level and gain-reduction history for the waterfall view: one point per 5 ms of audio, written on the audio
// thread into a wait-free single-producer/single-consumer ring and read on the message thread.
// The input is delayed by the plugin's latency inside this stream, so input, output and gain reduction in one
// point all describe the same moment of audio.

#include <atomic>
#include <cmath>
#include <vector>

namespace dlc
{

struct HistoryPoint
{
    float inPeak = -200.0f, inRms = -200.0f;    // dBFS, the input that is playing now
    float outPeak = -200.0f, outRms = -200.0f;  // dBFS
    float slowGr = 0.0f, fastGr = 0.0f;         // dB (<= 0), deepest in the interval
};

class HistoryRing
{
public:
    explicit HistoryRing (int capacity = 8192) : points ((size_t) capacity) {}

    // audio thread; drops the point when the reader has fallen a whole ring behind
    void push (const HistoryPoint& p) noexcept
    {
        const auto w = write.load (std::memory_order_relaxed);
        if (w - read.load (std::memory_order_acquire) >= points.size())
            return;
        points[w % points.size()] = p;
        write.store (w + 1, std::memory_order_release);
    }

    // message thread
    template <typename Fn>
    void drain (Fn&& fn)
    {
        auto r = read.load (std::memory_order_relaxed);
        const auto w = write.load (std::memory_order_acquire);
        for (; r < w; ++r)
            fn (points[r % points.size()]);
        read.store (r, std::memory_order_release);
    }

private:
    std::vector<HistoryPoint> points;
    std::atomic<size_t> write { 0 }, read { 0 };
};

// Builds points from per-sample input/output magnitudes and the core's per-sample gain traces.
class HistoryBuilder
{
public:
    static constexpr double pointSeconds = 0.005;

    void prepare (double sampleRate, int latencySamples)
    {
        stride = std::max (1, (int) std::lround (pointSeconds * sampleRate));
        inputDelayPoints = std::max (0, (int) std::lround ((double) latencySamples / stride));
        inputDelay.assign ((size_t) inputDelayPoints + 1, {});
        delayPos = 0;
        reset();
    }

    void reset() noexcept
    {
        count = 0;
        inPeak = outPeak = 0.0f;
        inSq = outSq = 0.0;
        slow = fast = 0.0f;
        std::fill (inputDelay.begin(), inputDelay.end(), Input {});
    }

    // per sample: largest |input| and |output| over the channels, their summed squares, the gains in dB
    void add (float inMag, double inSquares, float outMag, double outSquares, float slowGr, float fastGr, int channels, HistoryRing& ring) noexcept
    {
        inPeak = std::max (inPeak, inMag);
        outPeak = std::max (outPeak, outMag);
        inSq += inSquares / std::max (1, channels);
        outSq += outSquares / std::max (1, channels);
        slow = std::min (slow, slowGr);
        fast = std::min (fast, fastGr);
        if (++count < stride)
            return;

        // the input that is playing now entered `inputDelayPoints` points ago
        inputDelay[delayPos] = { toDb (inPeak), toDb (std::sqrt (inSq / stride)) };
        delayPos = (delayPos + 1) % inputDelay.size();
        const auto& playing = inputDelay[delayPos];

        ring.push ({ playing.peak, playing.rms, toDb (outPeak), toDb (std::sqrt (outSq / stride)), slow, fast });
        count = 0;
        inPeak = outPeak = 0.0f;
        inSq = outSq = 0.0;
        slow = fast = 0.0f;
    }

private:
    struct Input { float peak = -200.0f, rms = -200.0f; };

    static float toDb (double v) noexcept { return v > 1.0e-10 ? (float) (20.0 * std::log10 (v)) : -200.0f; }

    int stride = 240, count = 0, inputDelayPoints = 0;
    size_t delayPos = 0;
    std::vector<Input> inputDelay;
    float inPeak = 0.0f, outPeak = 0.0f, slow = 0.0f, fast = 0.0f;
    double inSq = 0.0, outSq = 0.0;
};

} // namespace dlc
