// Offline render through the same core the plugin runs, with loudness statistics and gain traces.
//
//   dlc_render <input> <output.flac|.wav|-> [--stats file.json] [--trace file.csv] [id=value ...]
//
// Parameter IDs, ranges and defaults come from the plugin's registry (Source/Params.h); a value outside it is an
// error, and whole-step values snap as the host's parameter does. The output is latency-compensated so it lines up
// with the input sample for sample. "-" skips writing audio. Everything is checked before any file is written, the
// audio is written to a temporary sibling and replaces the output only once it reads back complete, and any file
// that cannot be written makes the exit status nonzero.

#include <JuceHeader.h>
#include "Params.h"
#include <optional>

namespace
{

// BS.1770-4 / EBU Tech 3341-3342 measurement: 100 ms sub-blocks, 400 ms momentary, 3 s short-term.
class LoudnessMeter
{
public:
    LoudnessMeter (double fs, int channels)
        : hop ((int) std::lround (fs * 0.1)), shortHop ((int) std::lround (fs * 0.005)), kw ((size_t) channels)
    {
        for (auto& k : kw)
            k.prepare (fs);
    }

    void push (const float* const* ch, int numChannels, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            for (int c = 0; c < numChannels; ++c)
            {
                const double w = kw[(size_t) c].process (ch[c][i]);
                acc += w * w;
                shortAcc += w * w;
            }
            if (++count == hop)
            {
                sub.push_back (acc / hop);
                acc = 0.0;
                count = 0;
            }
            if (++shortCount == shortHop)
            {
                fine.push_back (shortAcc / shortHop);
                shortAcc = 0.0;
                shortCount = 0;
            }
        }
    }

    std::vector<double> blocks (int subBlocks) const   // mean square per window, hop 100 ms
    {
        std::vector<double> out;
        for (size_t i = (size_t) subBlocks; i <= sub.size(); ++i)
        {
            double s = 0.0;
            for (size_t k = i - (size_t) subBlocks; k < i; ++k)
                s += sub[k];
            out.push_back (s / subBlocks);
        }
        return out;
    }

    double integrated() const
    {
        auto b = blocks (4);
        auto gatedMean = [&] (double gateLufs)
        {
            double s = 0.0;
            int n = 0;
            for (double m : b)
                if (dlc::loudnessOf (m) > gateLufs) { s += m; ++n; }
            return n > 0 ? s / n : 0.0;
        };
        const double rel = dlc::loudnessOf (gatedMean (-70.0)) - 10.0;
        return dlc::loudnessOf (gatedMean (std::max (-70.0, rel)));
    }

    double range() const   // EBU Tech 3342 loudness range
    {
        auto b = blocks (30);
        std::vector<double> kept;
        double s = 0.0;
        for (double m : b)
            if (dlc::loudnessOf (m) > -70.0) { kept.push_back (m); s += m; }
        if (kept.empty())
            return 0.0;
        const double rel = dlc::loudnessOf (s / kept.size()) - 20.0;
        std::vector<double> l;
        for (double m : kept)
            if (dlc::loudnessOf (m) > rel)
                l.push_back (dlc::loudnessOf (m));
        if (l.size() < 2)
            return 0.0;
        std::sort (l.begin(), l.end());
        auto pct = [&] (double p) { return l[(size_t) std::lround (p * (double) (l.size() - 1))]; };
        return pct (0.95) - pct (0.10);
    }

    // Median over 3 s windows (hop 1 s) of: 95th percentile of the 5 ms loudness minus the window's
    // short-term loudness. This is the crest the fast engine works on; unlike sample-peak PSR it is not
    // pinned by a limiter ceiling.
    double crest95() const
    {
        const auto st = blocks (30);
        const size_t perSub = fine.size() / std::max<size_t> (1, sub.size());
        std::vector<double> crests;
        for (size_t i = 0; i < st.size(); i += 10)
        {
            if (dlc::loudnessOf (st[i]) <= -70.0f || perSub == 0)
                continue;
            std::vector<double> l;
            for (size_t k = i * perSub; k < (i + 30) * perSub && k < fine.size(); ++k)
                l.push_back (dlc::loudnessOf (fine[k]));
            std::sort (l.begin(), l.end());
            crests.push_back (l[(size_t) (0.95 * (double) (l.size() - 1))] - dlc::loudnessOf (st[i]));
        }
        if (crests.empty())
            return 0.0;
        std::sort (crests.begin(), crests.end());
        return crests[crests.size() / 2];
    }

private:
    int hop, shortHop;
    std::vector<dlc::KWeighting> kw;
    std::vector<double> sub, fine;
    double acc = 0.0, shortAcc = 0.0;
    int count = 0, shortCount = 0;
};

float peakDb (const juce::AudioBuffer<float>& b)
{
    float p = 0.0f;
    for (int c = 0; c < b.getNumChannels(); ++c)
        p = std::max (p, b.getMagnitude (c, 0, b.getNumSamples()));
    return juce::Decibels::gainToDecibels (p, -200.0f);
}

int fail (const juce::String& msg)
{
    std::cerr << msg << std::endl;
    return 1;
}

// A command-line value for registry entry d, as the host's parameter would hold it; empty when invalid.
std::optional<float> parseParameter (const params::Def& d, const juce::String& text)
{
    const auto t = text.trim();
    char* end = nullptr;
    const double v = std::strtod (t.toRawUTF8(), &end);
    if (t.isEmpty() || end == nullptr || *end != '\0' || ! std::isfinite (v) || v < d.min || v > d.max)
        return std::nullopt;
    if (d.kind != params::Kind::Float)   // a switch or a choice: an index, nothing between
        return std::abs (v - std::round (v)) < 1.0e-9 ? std::optional<float> ((float) std::round (v)) : std::nullopt;
    const juce::NormalisableRange<float> range (d.min, d.max, params::wholeSteps (d.unit) ? 1.0f : 0.0f);
    return range.snapToLegalValue ((float) v);
}

} // namespace

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI juceInit;   // CoreAudio format readers need the message manager

    if (argc < 3)
        return fail ("usage: dlc_render <input> <output.flac|.wav|-> [--stats f.json] [--trace f.csv] [id=value ...]");

    const juce::File input (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
    const juce::String outputArg (argv[2]);
    juce::File statsFile, traceFile;

    std::map<juce::String, float> values;
    for (const auto& d : params::all())
        values[d.id] = d.def;

    for (int i = 3; i < argc; ++i)
    {
        const juce::String a (argv[i]);
        if (a == "--stats" && i + 1 < argc)
            statsFile = juce::File::getCurrentWorkingDirectory().getChildFile (argv[++i]);
        else if (a == "--trace" && i + 1 < argc)
            traceFile = juce::File::getCurrentWorkingDirectory().getChildFile (argv[++i]);
        else if (a.contains ("="))
        {
            const auto id = a.upToFirstOccurrenceOf ("=", false, false);
            const auto def = std::find_if (params::all().begin(), params::all().end(), [&] (const params::Def& d) { return id == d.id; });
            if (def == params::all().end())
                return fail ("unknown parameter: " + id);
            const auto v = parseParameter (*def, a.fromFirstOccurrenceOf ("=", false, false));
            if (! v)
                return fail ("invalid value for " + id + ": " + a.fromFirstOccurrenceOf ("=", false, false) + " (allowed " + juce::String (def->min)
                             + " to " + juce::String (def->max) + (def->kind == params::Kind::Float ? juce::String() : juce::String (", whole numbers")) + ")");
            values[id] = *v;
        }
        else
            return fail ("unknown argument: " + a);
    }

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();

    // The output format is known before anything is read or written.
    const juce::File outFile = outputArg == "-" ? juce::File() : juce::File::getCurrentWorkingDirectory().getChildFile (outputArg);
    auto* format = outputArg == "-" ? nullptr : formats.findFormatForFileExtension (outFile.getFileExtension());
    if (outputArg != "-" && format == nullptr)
        return fail ("no writer for " + outFile.getFileName() + " (use .wav or .flac); nothing written");

    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (input));
    if (reader == nullptr)
        return fail ("cannot read " + input.getFullPathName());

    const double fs = reader->sampleRate;
    if (! std::isfinite (fs) || fs < 8000.0 || fs > 768000.0)
        return fail ("unsupported sample rate " + juce::String (fs) + " Hz in " + input.getFileName() + " (8 kHz to 768 kHz)");
    if (reader->numChannels == 0)
        return fail (input.getFileName() + " has no audio channels");
    const int numChannels = (int) juce::jmin (2u, reader->numChannels);
    // AudioBuffer counts samples in int, and the render appends the latency (at most 0.1 s) to flush the delay.
    if (reader->lengthInSamples <= 0)
        return fail (input.getFileName() + " has no samples");
    if (reader->lengthInSamples > std::numeric_limits<int>::max() - (juce::int64) (0.1 * fs) - 1)
        return fail (input.getFileName() + " is too long to render in one piece (" + juce::String (reader->lengthInSamples) + " samples)");
    const int length = (int) reader->lengthInSamples;

    juce::AudioBuffer<float> audio, dry, work;
    try
    {
        audio.setSize (numChannels, length);
        work.setSize (numChannels, length + (int) (0.1 * fs) + 1);
    }
    catch (const std::bad_alloc&)
    {
        return fail ("not enough memory to render " + input.getFileName());
    }
    if (! reader->read (&audio, 0, length, 0, true, numChannels > 1))
        return fail ("cannot read the audio of " + input.getFullPathName());
    dry.makeCopyOf (audio);

    const auto settings = params::toSettings ([&] (const char* id) { return values.at (id); });
    dlc::DualLoudnessCore core;
    core.setSettings (settings);
    core.prepare (fs, numChannels);
    const int latency = core.latencySamples();

    // Process with the latency flushed at the end, in host-sized blocks.
    work.setSize (numChannels, length + latency, false, true, true);
    work.clear();
    for (int c = 0; c < numChannels; ++c)
        work.copyFrom (c, 0, audio, c, 0, length);

    std::vector<float> slowGr ((size_t) work.getNumSamples()), fastGr (slowGr.size()), lSlow (slowGr.size()),
                       lFast (slowGr.size()), ref (slowGr.size());

    const int blockSize = 512;
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    for (int start = 0; start < work.getNumSamples(); start += blockSize)
    {
        const int n = std::min (blockSize, work.getNumSamples() - start);
        float* ptrs[2] = { work.getWritePointer (0, start), work.getWritePointer (numChannels > 1 ? 1 : 0, start) };
        dlc::Trace t { slowGr.data() + start, fastGr.data() + start, lSlow.data() + start, lFast.data() + start, ref.data() + start };
        core.process (ptrs, numChannels, n, &t);
    }
    const double seconds = (juce::Time::getMillisecondCounterHiRes() - t0) * 0.001;

    juce::AudioBuffer<float> out (numChannels, length);
    for (int c = 0; c < numChannels; ++c)
        out.copyFrom (c, 0, work, c, latency, length);

    if (format != nullptr)
    {
        // Into a uniquely named sibling; the existing output is replaced only once that file reads back complete.
        // TemporaryFile deletes the sibling on every early return.
        juce::TemporaryFile temp (outFile);
        {
            std::unique_ptr<juce::OutputStream> stream (temp.getFile().createOutputStream());
            if (stream == nullptr)
                return fail ("cannot create " + temp.getFile().getFullPathName() + "; " + outFile.getFileName() + " left as it was");
            const int bits = outFile.hasFileExtension ("wav") ? 32 : 24;
            auto writer = format->createWriterFor (stream, juce::AudioFormatWriterOptions()
                                                               .withSampleRate (fs)
                                                               .withNumChannels (numChannels)
                                                               .withBitsPerSample (bits)
                                                               .withSampleFormat (bits == 32 ? juce::AudioFormatWriterOptions::SampleFormat::floatingPoint
                                                                                             : juce::AudioFormatWriterOptions::SampleFormat::integral));
            if (writer == nullptr || ! writer->writeFromAudioSampleBuffer (out, 0, length))
                return fail ("cannot write " + outFile.getFullPathName() + "; left as it was");
        }   // the writer finishes the file here
        std::unique_ptr<juce::AudioFormatReader> check (formats.createReaderFor (temp.getFile()));
        if (check == nullptr || check->lengthInSamples != length || (int) check->numChannels != numChannels)
            return fail ("the written audio does not read back complete; " + outFile.getFileName() + " left as it was");
        check.reset();
        if (! temp.overwriteTargetFileWithTemporary())
            return fail ("cannot replace " + outFile.getFullPathName() + "; left as it was");
    }


    // Gain traces are aligned to the output (the core's gain at output index n + latency).
    auto at = [&] (const std::vector<float>& v, int n) { return v[(size_t) (n + latency)]; };
    double slowSum = 0, fastSum = 0;
    float slowMin = 0, fastMin = 0;
    int64_t fastActive = 0;
    for (int n = 0; n < length; ++n)
    {
        slowSum += at (slowGr, n);
        fastSum += at (fastGr, n);
        slowMin = std::min (slowMin, at (slowGr, n));
        fastMin = std::min (fastMin, at (fastGr, n));
        fastActive += at (fastGr, n) < -1.0f;
    }

    LoudnessMeter inMeter (fs, numChannels), outMeter (fs, numChannels);
    inMeter.push (dry.getArrayOfReadPointers(), numChannels, length);
    outMeter.push (out.getArrayOfReadPointers(), numChannels, length);

    if (traceFile != juce::File())
    {
        // 10 ms rows: worst-case fast GR and peak fast level per row, the rest sampled. Detector columns are
        // taken at core index n + half the fast window, the detection that the gain at output n is centred on.
        juce::String csv ("t,slow_loudness,fast_loudness,reference,slow_gr,fast_gr,in_momentary,out_momentary\n");
        const int step = (int) std::lround (fs * 0.01);
        const auto inM = inMeter.blocks (4), outM = outMeter.blocks (4);
        for (int n = 0; n + step <= length; n += step)
        {
            float fMin = 0.0f, lfMax = -200.0f;
            for (int k = n; k < n + step; ++k)
            {
                fMin = std::min (fMin, at (fastGr, k));
                lfMax = std::max (lfMax, lFast[(size_t) k + (size_t) (core.fastWindowSamples() - 1) / 2]);
            }
            const size_t blk = (size_t) (n / (fs * 0.1));
            const float om = blk >= 4 && blk - 4 < outM.size() ? dlc::loudnessOf (outM[blk - 4]) : -200.0f;
            const float im = blk >= 4 && blk - 4 < inM.size() ? dlc::loudnessOf (inM[blk - 4]) : -200.0f;
            const size_t d = (size_t) n + (size_t) (core.fastWindowSamples() - 1) / 2;
            csv << juce::String (n / fs, 3) << "," << juce::String (lSlow[d], 2) << "," << juce::String (lfMax, 2) << ","
                << juce::String (ref[d], 2) << "," << juce::String (at (slowGr, n), 3) << "," << juce::String (fMin, 3) << ","
                << juce::String (im, 2) << "," << juce::String (om, 2) << "\n";
        }
        if (! traceFile.replaceWithText (csv))
            return fail ("cannot write the trace " + traceFile.getFullPathName());
    }

    // Median PSR: sample peak in each 3 s window minus its short-term loudness (hop 100 ms, gated at -70 LUFS).
    // Whole-song PLR is dominated by one peak; this tracks the crest the fast engine actually shapes.
    auto medianPsr = [&] (const juce::AudioBuffer<float>& b, const LoudnessMeter& m)
    {
        const auto st = m.blocks (30);
        const int hop = (int) std::lround (fs * 0.1);
        std::vector<double> v;
        for (size_t i = 0; i < st.size(); ++i)
        {
            if (dlc::loudnessOf (st[i]) <= -70.0f)
                continue;
            float pk = 0.0f;
            for (int c = 0; c < b.getNumChannels(); ++c)
                pk = std::max (pk, b.getMagnitude (c, (int) i * hop, 30 * hop));
            v.push_back (juce::Decibels::gainToDecibels (pk, -200.0f) - dlc::loudnessOf (st[i]));
        }
        if (v.empty())
            return 0.0;
        std::nth_element (v.begin(), v.begin() + (long) v.size() / 2, v.end());
        return v[v.size() / 2];
    };

    const double inI = inMeter.integrated(), outI = outMeter.integrated();
    const float inPk = peakDb (dry), outPk = peakDb (out);

    juce::DynamicObject::Ptr s = new juce::DynamicObject();
    s->setProperty ("file", input.getFileName());
    s->setProperty ("sample_rate", fs);
    s->setProperty ("channels", numChannels);
    s->setProperty ("seconds", length / fs);
    s->setProperty ("latency_samples", latency);
    s->setProperty ("realtime_factor", (length / fs) / std::max (1.0e-9, seconds));
    s->setProperty ("in_integrated_lufs", inI);
    s->setProperty ("out_integrated_lufs", outI);
    s->setProperty ("in_lra_lu", inMeter.range());
    s->setProperty ("out_lra_lu", outMeter.range());
    s->setProperty ("in_peak_dbfs", inPk);
    s->setProperty ("out_peak_dbfs", outPk);
    s->setProperty ("in_plr_db", inPk - inI);
    s->setProperty ("out_plr_db", outPk - outI);
    s->setProperty ("in_crest95_db", inMeter.crest95());
    s->setProperty ("out_crest95_db", outMeter.crest95());
    s->setProperty ("in_psr_median_db", medianPsr (dry, inMeter));
    s->setProperty ("out_psr_median_db", medianPsr (out, outMeter));
    s->setProperty ("slow_gr_mean_db", slowSum / length);
    s->setProperty ("slow_gr_max_db", slowMin);
    s->setProperty ("fast_gr_mean_db", fastSum / length);
    s->setProperty ("fast_gr_max_db", fastMin);
    s->setProperty ("fast_active_pct", 100.0 * (double) fastActive / length);

    juce::DynamicObject::Ptr p = new juce::DynamicObject();
    for (const auto& [id, v] : values)
        p->setProperty (id, v);
    s->setProperty ("params", p.get());

    const auto json = juce::JSON::toString (juce::var (s.get()), true);
    if (statsFile != juce::File() && ! statsFile.replaceWithText (json))
        return fail ("cannot write the statistics " + statsFile.getFullPathName());
    std::cout << json << std::endl;
    return 0;
}
