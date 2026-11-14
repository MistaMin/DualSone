// Plugin-level tests: the real AudioProcessor and editor, linked from the plugin's shared code.
//
//   dlc_plugin_tests [snapshot.png]

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <atomic>
#include <cstdlib>
#include <new>

// Allocation counter for the audio callback: armed only around processBlock on this thread.
static thread_local bool countAllocations = false;
static std::atomic<int> callbackAllocations { 0 };
void* operator new (std::size_t size)
{
    if (countAllocations)
        callbackAllocations.fetch_add (1);
    if (void* p = std::malloc (size == 0 ? 1 : size))
        return p;
    throw std::bad_alloc();
}
void operator delete (void* p) noexcept
{
    if (countAllocations && p != nullptr)
        callbackAllocations.fetch_add (1);
    std::free (p);
}
void operator delete (void* p, std::size_t) noexcept { operator delete (p); }

namespace
{
int failures = 0;

void check (bool ok, const juce::String& name, const juce::String& detail = {})
{
    std::cout << (ok ? "PASS  " : "FAIL  ") << name << (detail.isEmpty() ? "" : "  -- " + detail) << std::endl;
    failures += ok ? 0 : 1;
}
} // namespace

int main (int argc, char* argv[])
{
    // Unbuffered, so a crash still shows the last check that ran (CI logs keep nothing that was buffered).
    std::setvbuf (stdout, nullptr, _IONBF, 0);
    std::printf ("plugin tests: starting\n");
    juce::ScopedJuceInitialiser_GUI juceInit;
    std::printf ("plugin tests: JUCE initialised\n");

    auto pOwner = std::make_unique<DualLoudnessProcessor>();   // on the heap, as in a host (265 KB each)
    auto& p = *pOwner;
    check (p.getParameters().size() == (int) params::all().size(), "every registry entry is a host parameter",
           juce::String (p.getParameters().size()) + " parameters");

    p.setPlayConfigDetails (2, 2, 44100.0, 512);
    p.prepareToPlay (44100.0, 512);
    const int expectLatency = (int) (std::lround (0.030 * 44100.0) | 1) + (int) (std::lround (0.005 * 44100.0) | 1) - 2
                            + (int) std::lround (0.020 * 44100.0 / 2.0);
    check (p.getLatencySamples() == expectLatency, "latency is reported to the host", juce::String (p.getLatencySamples()) + " samples");

    // Process noise hard enough to compress with every parameter at a non-default value.
    auto set = [&] (const char* id, float value)
    {
        auto* param = p.state.getParameter (id);
        param->setValueNotifyingHost (param->convertTo0to1 (value));
    };
    set ("threshold", -30.0f);
    set ("fastCrest", 3.0f);
    set ("fastAttack", 5.0f);
    set ("slowRelease", 1200.0f);
    set ("mix", 80.0f);

    juce::Random rng (7);
    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    bool finite = true;
    float peak = 0.0f;
    for (int block = 0; block < 400; ++block)
    {
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 512; ++i)
                buffer.setSample (c, i, (rng.nextFloat() * 2.0f - 1.0f) * 0.5f);
        p.processBlock (buffer, midi);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 512; ++i)
                finite = finite && std::isfinite (buffer.getSample (c, i));
        peak = std::max (peak, buffer.getMagnitude (0, 512));
    }
    check (finite && peak > 0.0f, "processBlock output is finite");
    check (p.slowGr.load() < -1.0f, "meters report gain reduction", "slow " + juce::String (p.slowGr.load(), 2) + " dB");

    // State round trip.
    juce::MemoryBlock state;
    p.getStateInformation (state);
    auto qOwner = std::make_unique<DualLoudnessProcessor>();   // on the heap, as in a host (265 KB each)
    auto& q = *qOwner;
    q.setStateInformation (state.getData(), (int) state.getSize());
    bool same = true;
    for (const auto& d : params::all())
        same = same && std::abs (p.state.getRawParameterValue (d.id)->load() - q.state.getRawParameterValue (d.id)->load()) < 1e-6f;
    check (same, "state round trip restores every parameter");

    // Host bypass keeps the latency (the host compensates for it either way) and crossfades without a click:
    // after settling, the bypassed output is the input delayed by the latency, bit for bit.
    {
        auto bpOwner = std::make_unique<DualLoudnessProcessor>();   // on the heap, as in a host (265 KB each)
        auto& bp = *bpOwner;
        bp.setPlayConfigDetails (2, 2, 48000.0, 512);
        bp.prepareToPlay (48000.0, 512);
        auto* threshold = bp.state.getParameter ("threshold");
        threshold->setValueNotifyingHost (threshold->convertTo0to1 (-35.0f));   // compressing hard
        const int latency = bp.getLatencySamples();
        juce::Random noise (11);
        std::vector<float> in, out;
        juce::AudioBuffer<float> b (2, 512);
        juce::MidiBuffer m;
        for (int i = 0; i < 400; ++i)
        {
            for (int n = 0; n < 512; ++n)
            {
                const float v = (noise.nextFloat() * 2.0f - 1.0f) * 0.4f;
                b.setSample (0, n, v);
                b.setSample (1, n, v);
                in.push_back (v);
            }
            if (i < 100)
                bp.processBlock (b, m);
            else
                bp.processBlockBypassed (b, m);
            for (int n = 0; n < 512; ++n)
                out.push_back (b.getSample (0, n));
        }
        // the last second, bypassed: exact delayed input
        bool exact = true;
        for (size_t n = out.size() - 48000; n < out.size(); ++n)
            exact = exact && juce::exactlyEqual (out[n], in[n - (size_t) latency]);
        // around the switch: no jump beyond the signal's own sample-to-sample movement
        float worstJump = 0.0f, signalJump = 0.0f;
        for (size_t n = 100 * 512 - 512; n < 100 * 512 + 4800; ++n)
        {
            worstJump = std::max (worstJump, std::abs (out[n] - out[n - 1]));
            signalJump = std::max (signalJump, std::abs (in[n - (size_t) latency] - in[n - 1 - (size_t) latency]));
        }
        check (exact && worstJump <= signalJump, "host bypass keeps the latency and crossfades click-free",
               juce::String ("bypassed output ") + (exact ? "is" : "is NOT") + " the input delayed by " + juce::String (latency)
                   + " samples; largest step " + juce::String (worstJump, 3) + " vs signal " + juce::String (signalJump, 3));
    }

    // Autogain and Delta under host bypass: both glide out, so bypass is still the exact delayed input, and the
    // autogain measurement is frozen, so leaving bypass finds the make-up where it was.
    {
        auto agOwner = std::make_unique<DualLoudnessProcessor>();   // on the heap, as in a host (265 KB each)
        auto& ag = *agOwner;
        ag.setPlayConfigDetails (2, 2, 48000.0, 512);
        ag.prepareToPlay (48000.0, 512);
        auto setParam = [&ag] (const char* id, float value)
        {
            auto* param = ag.state.getParameter (id);
            param->setValueNotifyingHost (param->convertTo0to1 (value));
        };
        setParam ("threshold", -35.0f);
        setParam ("autoGain", 1.0f);
        const int latency = ag.getLatencySamples();
        juce::Random noise (5);
        std::vector<float> in, out;
        juce::AudioBuffer<float> b (2, 512);
        juce::MidiBuffer m;
        float madeUp = 0.0f, afterBypass = 0.0f, deltaPeak = 0.0f;
        for (int i = 0; i < 700; ++i)
        {
            if (i == 300)
                setParam ("delta", 1.0f);
            for (int n = 0; n < 512; ++n)
            {
                const float v = (noise.nextFloat() * 2.0f - 1.0f) * 0.4f;
                b.setSample (0, n, v);
                b.setSample (1, n, v);
                in.push_back (v);
            }
            const bool bypassed = i >= 400 && i < 600;
            if (bypassed)
                ag.processBlockBypassed (b, m);
            else
                ag.processBlock (b, m);
            if (i == 399)
                madeUp = ag.autoGainDb.load();
            if (i > 320 && i < 400)
                deltaPeak = juce::jmax (deltaPeak, b.getMagnitude (0, 0, 512));
            for (int n = 0; n < 512; ++n)
                out.push_back (b.getSample (0, n));
        }
        setParam ("delta", 0.0f);
        b.clear();
        ag.processBlock (b, m);
        ag.processBlock (b, m);
        afterBypass = ag.autoGainDb.load();   // silence: frozen, so this is the make-up bypass found
        bool exact = true;
        for (size_t n = 590 * 512; n < 600 * 512; ++n)
            exact = exact && juce::exactlyEqual (out[n], in[n - (size_t) latency]);
        check (madeUp > 3.0f && deltaPeak > 0.01f && exact && std::abs (afterBypass - madeUp) < 0.5f,
               "Autogain and Delta: bypass is the exact delayed input, and leaves the autogain measurement where it was",
               "make-up " + juce::String (madeUp, 2) + " dB before bypass, " + juce::String (afterBypass, 2) + " dB after; delta peak "
                   + juce::String (deltaPeak, 3) + (exact ? "; bypass exact" : "; bypass NOT exact"));
    }

    // Realtime safety: no allocation or free inside processBlock / processBlockBypassed, steady state and while
    // parameters (including the slow window and the attack, which resize running windows) change.
    {
        auto rtOwner = std::make_unique<DualLoudnessProcessor>();   // on the heap, as in a host (265 KB each)
        auto& rt = *rtOwner;
        rt.setPlayConfigDetails (2, 2, 48000.0, 512);
        rt.prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> b (2, 512);
        juce::MidiBuffer m;
        juce::Random r2 (5);
        int worst = 0;
        for (int i = 0; i < 400; ++i)
        {
            for (int c = 0; c < 2; ++c)
                for (int n = 0; n < 512; ++n)
                    b.setSample (c, n, (r2.nextFloat() * 2.0f - 1.0f) * 0.5f);
            if (i % 50 == 25)
                for (auto* param : rt.getParameters())
                    param->setValueNotifyingHost (r2.nextFloat());   // outside the counted scope, as a host would
            callbackAllocations = 0;
            countAllocations = true;
            if (i % 7 == 3)
                rt.processBlockBypassed (b, m);
            else
                rt.processBlock (b, m);
            countAllocations = false;
            worst = juce::jmax (worst, callbackAllocations.load());
        }
        check (worst == 0, "no allocation or free in the audio callback (400 blocks, parameter changes, bypass)",
               "worst block: " + juce::String (worst) + " allocations/frees");
    }

    // Hostile block sizes: 0, 1, odd, changing, larger than the 2048-sample scratch; output identical to fixed blocks.
    {
        auto render = [&] (std::vector<int> sizes)
        {
            auto hbOwner = std::make_unique<DualLoudnessProcessor>();   // on the heap, as in a host (265 KB each)
            auto& hb = *hbOwner;
            hb.setPlayConfigDetails (2, 2, 48000.0, 4096);
            hb.prepareToPlay (48000.0, 4096);
            auto* thr = hb.state.getParameter ("threshold");
            thr->setValueNotifyingHost (thr->convertTo0to1 (-30.0f));
            juce::Random r3 (21);
            std::vector<float> out;
            const int total = 48000 * 3;
            int done = 0;
            size_t k = 0;
            juce::MidiBuffer m;
            while (done < total)
            {
                const int n = juce::jmin (sizes[k++ % sizes.size()], total - done);
                juce::AudioBuffer<float> b (2, juce::jmax (1, n));
                for (int i = 0; i < n; ++i)
                {
                    const float burst = ((done + i) % 12000) < 1500 ? 0.9f : 0.1f;
                    const float v = (r3.nextFloat() * 2.0f - 1.0f) * burst;
                    b.setSample (0, i, v);
                    b.setSample (1, i, -v);
                }
                juce::AudioBuffer<float> view (b.getArrayOfWritePointers(), 2, n);
                hb.processBlock (view, m);
                for (int i = 0; i < n; ++i)
                    out.push_back (view.getSample (0, i));
                done += n;
            }
            return out;
        };
        const auto fixed = render ({ 512 });
        const auto hostile = render ({ 0, 1, 7, 4096, 3, 2049, 0, 511, 2048, 1 });
        size_t differ = 0;
        for (size_t i = 0; i < fixed.size(); ++i)
            differ += juce::exactlyEqual (fixed[i], hostile[i]) ? 0 : 1;
        check (fixed.size() == hostile.size() && differ == 0, "hostile block sizes (0, 1, odd, > scratch) give bit-identical output",
               juce::String ((int) differ) + " of " + juce::String ((int) fixed.size()) + " samples differ");
    }

    // State: garbage, truncated or wrong-tag data keeps the current valid state (never half-applied).
    {
        auto stOwner = std::make_unique<DualLoudnessProcessor>();   // on the heap, as in a host (265 KB each)
        auto& st = *stOwner;
        auto* thr = st.state.getParameter ("threshold");
        thr->setValueNotifyingHost (thr->convertTo0to1 (-27.0f));
        juce::MemoryBlock good;
        st.getStateInformation (good);
        const char junk[] = "not a plugin state at all";
        st.setStateInformation (junk, (int) sizeof junk);
        st.setStateInformation (good.getData(), (int) good.getSize() / 2);
        auto wrong = std::make_unique<juce::XmlElement> ("SomethingElse");
        wrong->setAttribute ("threshold", 0.0);
        juce::MemoryBlock wrongBlock;
        juce::AudioProcessor::copyXmlToBinary (*wrong, wrongBlock);
        st.setStateInformation (wrongBlock.getData(), (int) wrongBlock.getSize());
        const float after = st.state.getRawParameterValue ("threshold")->load();
        check (std::abs (after + 27.0f) < 1.0e-3f, "malformed, truncated or foreign state is rejected; the current state stays",
               "threshold after three bad loads: " + juce::String (after, 2));
    }

    // Registry round trip: normalised <-> physical at the ends, interior points and every choice step.
    {
        auto rpOwner = std::make_unique<DualLoudnessProcessor>();   // on the heap, as in a host (265 KB each)
        auto& rp = *rpOwner;
        juce::StringArray bad;
        for (const auto& d : params::all())
        {
            auto* param = dynamic_cast<juce::RangedAudioParameter*> (rp.state.getParameter (d.id));
            std::vector<float> values;
            if (d.kind == params::Kind::Float)
                values = { d.min, d.max, d.def, param->getNormalisableRange().snapToLegalValue (d.min + 0.37f * (d.max - d.min)) };
            else
                for (int i = 0; i <= (int) d.max; ++i)
                    values.push_back ((float) i);
            for (float v : values)
            {
                const float back = param->convertFrom0to1 (param->convertTo0to1 (v));
                if (std::abs (back - v) > 1.0e-3f * juce::jmax (1.0f, std::abs (v)))
                    bad.add (juce::String (d.id) + "@" + juce::String (v));
            }
            if (std::abs (param->convertFrom0to1 (param->getDefaultValue()) - d.def) > 1.0e-3f * juce::jmax (1.0f, std::abs (d.def)))
                bad.add (juce::String (d.id) + " default");
        }
        check (bad.isEmpty(), "parameter registry round-trips at ends, interior, defaults and choice steps",
               bad.isEmpty() ? juce::String ((int) params::all().size()) + " parameters" : bad.joinIntoString (", "));
    }

    // Value display (OpenGrid QA knob rules): at most three digits, whole steps for dB, LUFS and ratios, no
    // "0.x" text; typed text parses back. Checked at minimum, middle and maximum of every float control.
    {
        auto dpOwner = std::make_unique<DualLoudnessProcessor>();   // on the heap, as in a host (265 KB each)
        auto& dp = *dpOwner;
        juce::StringArray bad, shown;
        for (const auto& d : params::all())
        {
            if (d.kind != params::Kind::Float)
                continue;
            auto* param = dynamic_cast<juce::RangedAudioParameter*> (dp.state.getParameter (d.id));
            juce::StringArray texts;
            for (float norm : { 0.0f, 0.5f, 1.0f })
            {
                const auto text = param->getText (norm, 64);
                texts.add (text);
                const auto digits = text.retainCharacters ("0123456789").length();
                const bool fraction = text.containsChar ('.') && std::abs (text.getFloatValue()) < 1.0f;
                const float value = param->convertFrom0to1 (norm);
                const bool half = params::wholeSteps (d.unit) && std::abs (value - std::round (value)) > 1.0e-4f;
                const float back = param->convertFrom0to1 (param->getValueForText (text));
                const bool parses = std::abs (back - value) <= 0.006f * juce::jmax (1.0f, std::abs (value));
                if (digits > 3 + (juce::String (d.unit) == ":1" ? 1 : 0) || fraction || half || ! parses)
                    bad.add (juce::String (d.id) + " \"" + text + "\"" + (parses ? "" : " (does not parse back)"));
            }
            shown.add (juce::String (d.id) + ": " + texts.joinIntoString (" / "));
        }
        check (bad.isEmpty(), "every control shows at most three digits, whole steps for dB/LUFS/ratios, no 0.x, and parses back",
               bad.isEmpty() ? shown.joinIntoString ("; ") : bad.joinIntoString (", "));
    }

    // Input gain: +6 dB doubles the signal exactly once settled, glides without a click, and host bypass
    // ignores it (bypass is the delayed, untouched input).
    {
        auto render = [] (float inputDb, bool bypassed, float& firstHalfMaxStep)
        {
            auto ipOwner = std::make_unique<DualLoudnessProcessor>();   // on the heap, as in a host (265 KB each)
            auto& ip = *ipOwner;
            ip.setPlayConfigDetails (2, 2, 48000.0, 480);
            ip.prepareToPlay (48000.0, 480);
            auto* thr = ip.state.getParameter ("threshold");
            thr->setValueNotifyingHost (thr->convertTo0to1 (0.0f));   // below threshold: no compression
            juce::MidiBuffer m;
            std::vector<float> out;
            for (int b = 0; b < 400; ++b)
            {
                if (b == 100)
                {
                    auto* in = ip.state.getParameter ("input");
                    in->setValueNotifyingHost (in->convertTo0to1 (inputDb));
                }
                juce::AudioBuffer<float> buf (2, 480);
                for (int i = 0; i < 480; ++i)
                {
                    const float v = 0.05f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 100.0 * (b * 480 + i) / 48000.0);
                    buf.setSample (0, i, v);
                    buf.setSample (1, i, v);
                }
                if (bypassed)
                    ip.processBlockBypassed (buf, m);
                else
                    ip.processBlock (buf, m);
                for (int i = 0; i < 480; ++i)
                    out.push_back (buf.getSample (0, i));
            }
            firstHalfMaxStep = 0.0f;
            for (size_t i = 1; i < out.size(); ++i)
                firstHalfMaxStep = juce::jmax (firstHalfMaxStep, std::abs (out[i] - out[i - 1]));
            return out;
        };
        float stepRef = 0, stepGain = 0, stepByp = 0;
        const auto ref = render (0.0f, false, stepRef), gained = render (6.0f, false, stepGain), byp = render (6.0f, true, stepByp);
        double worst = 0.0, bypDiff = 0.0;
        for (size_t i = 48000 * 3; i < ref.size(); ++i)
        {
            if (std::abs (ref[i]) > 0.01f)
                worst = juce::jmax (worst, std::abs (20.0 * std::log10 (std::abs (gained[i] / ref[i])) - 20.0 * std::log10 (juce::Decibels::decibelsToGain (6.0))));
            bypDiff = juce::jmax (bypDiff, (double) std::abs (byp[i] - ref[i]));
        }
        // A 100 Hz sine at 0.05 peak moves at most 0.05 * 2 pi 100 / 48000 per sample; doubled, 0.0013.
        check (worst < 1.0e-3 && stepGain < 0.0014f && bypDiff < 1.0e-6,
               "Input gain: +6 dB is exactly x2 once settled, glides without a click, and bypass ignores it",
               "level error " + juce::String (worst, 5) + " dB, largest sample step " + juce::String (stepGain, 5)
                   + ", bypass vs untouched " + juce::String (bypDiff, 7));
    }

    // Sessions saved by 1.0.0 (no "input" parameter, values between whole steps) load with Input at 0 dB and
    // each whole-step value snapped to the nearest step.
    {
        auto oldOwner = std::make_unique<DualLoudnessProcessor>();   // on the heap, as in a host (265 KB each)
        auto& old = *oldOwner;
        juce::MemoryBlock blob;
        old.getStateInformation (blob);
        auto xml = juce::AudioProcessor::getXmlFromBinary (blob.getData(), (int) blob.getSize());
        for (auto* e = xml->getFirstChildElement(); e != nullptr;)
        {
            auto* next = e->getNextElement();
            if (e->getStringAttribute ("id") == "input")
                xml->removeChildElement (e, true);
            else if (e->getStringAttribute ("id") == "threshold")
                e->setAttribute ("value", -17.6);
            e = next;
        }
        juce::MemoryBlock v100;
        juce::AudioProcessor::copyXmlToBinary (*xml, v100);
        auto loadedOwner = std::make_unique<DualLoudnessProcessor>();   // on the heap, as in a host (265 KB each)
        auto& loaded = *loadedOwner;
        auto* in = loaded.state.getParameter ("input");
        in->setValueNotifyingHost (in->convertTo0to1 (9.0f));
        loaded.setStateInformation (v100.getData(), (int) v100.getSize());
        const float input = loaded.state.getRawParameterValue ("input")->load();
        const float threshold = loaded.state.getRawParameterValue ("threshold")->load();
        check (std::abs (input) < 1.0e-6f && std::abs (threshold + 18.0f) < 1.0e-4f,
               "a 1.0.0 session loads with Input at 0 dB and Threshold -17.6 snapped to -18",
               "input " + juce::String (input, 2) + " dB, threshold " + juce::String (threshold, 2));
    }

    // Sessions saved by 1.1.0 (no Autogain or Delta) load with both off, whatever the instance had.
    {
        auto oldOwner = std::make_unique<DualLoudnessProcessor>();   // on the heap, as in a host (265 KB each)
        juce::MemoryBlock blob;
        oldOwner->getStateInformation (blob);
        auto xml = juce::AudioProcessor::getXmlFromBinary (blob.getData(), (int) blob.getSize());
        for (auto* e = xml->getFirstChildElement(); e != nullptr;)
        {
            auto* next = e->getNextElement();
            if (e->getStringAttribute ("id") == "autoGain" || e->getStringAttribute ("id") == "delta")
                xml->removeChildElement (e, true);
            e = next;
        }
        juce::MemoryBlock v110;
        juce::AudioProcessor::copyXmlToBinary (*xml, v110);
        auto loadedOwner = std::make_unique<DualLoudnessProcessor>();   // on the heap, as in a host (265 KB each)
        auto& loaded = *loadedOwner;
        for (auto* id : { "autoGain", "delta" })
            loaded.state.getParameter (id)->setValueNotifyingHost (1.0f);
        loaded.setStateInformation (v110.getData(), (int) v110.getSize());
        const bool off = loaded.state.getRawParameterValue ("autoGain")->load() < 0.5f && loaded.state.getRawParameterValue ("delta")->load() < 0.5f;
        check (off, "a 1.1.0 session loads with Autogain and Delta off");
    }

    // Random parameter states set mid-stream (host automation, a test suite's random states): the output
    // must stay finite and audible, and no state may stick after the values change.
    {
        juce::StringArray bad;
        for (int seed = 1; seed <= 40; ++seed)
        {
            auto fuzzOwner = std::make_unique<DualLoudnessProcessor>();   // on the heap, as in a host (265 KB each)
            auto& fuzz = *fuzzOwner;
            fuzz.setPlayConfigDetails (2, 2, 48000.0, 512);
            fuzz.prepareToPlay (48000.0, 512);
            juce::Random noise (seed), values (seed * 7919);
            juce::AudioBuffer<float> b (2, 512);
            juce::MidiBuffer m;
            auto block = [&] (int i)
            {
                const float level = (i / 40) % 2 == 0 ? 0.3f : 0.05f;   // loud and quiet sections
                for (int ch = 0; ch < 2; ++ch)
                    for (int n = 0; n < 512; ++n)
                        b.setSample (ch, n, (noise.nextFloat() * 2.0f - 1.0f) * level * (n % 97 == 0 ? 3.0f : 1.0f));
                fuzz.processBlock (b, m);
            };
            for (int i = 0; i < 200; ++i)
                block (i);
            for (auto* param : fuzz.getParameters())
            {
                const auto name = param->getName (64).toLowerCase();
                // Delta plays only what is taken away, so it is rightly silent when a state compresses nothing.
                if (! (name.contains ("mix") || name.contains ("output") || name.contains ("bypass") || name.contains ("delta")))
                    param->setValueNotifyingHost (values.nextFloat());
            }
            bool stateFinite = true;
            float statePeak = 0.0f;
            for (int i = 200; i < 950; ++i)
            {
                block (i);
                for (int ch = 0; ch < 2; ++ch)
                    for (int n = 0; n < 512; ++n)
                        stateFinite = stateFinite && std::isfinite (b.getSample (ch, n));
                if (i > 300)
                    statePeak = std::max (statePeak, b.getMagnitude (0, 512));
            }
            if (! stateFinite || statePeak < 1.0e-3f)
                bad.add ("seed " + juce::String (seed) + (stateFinite ? " silent" : " non-finite"));
        }
        check (bad.isEmpty(), "40 random parameter states set mid-stream: output stays finite and audible",
               bad.isEmpty() ? juce::String() : bad.joinIntoString (", "));
    }

    // Editor: one visible control per parameter, inside the window and not overlapping another.
    std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditorAndMakeActive());
    juce::Array<juce::Rectangle<int>> boxes;
    juce::StringArray missing;
    for (const auto& d : params::all())
    {
        auto* c = editor->findChildWithID (d.id);
        if (c == nullptr || ! c->isVisible() || c->getWidth() < 20 || ! editor->getLocalBounds().contains (c->getBounds()))
        {
            missing.add (d.id);
            continue;
        }
        for (auto& b : boxes)
            if (b.intersects (c->getBounds()))
                missing.add (juce::String (d.id) + " (overlaps)");
        boxes.add (c->getBounds());
    }
    check (missing.isEmpty(), "editor has a visible, non-overlapping control for every parameter",
           missing.isEmpty() ? juce::String (boxes.size()) + " controls" : "missing: " + missing.joinIntoString (", "));

    // The GoodLookinUI design file has a knob row for exactly the float parameters.
    {
        const auto design = DualLoudnessEditor::designItems();
        juce::StringArray designMissing, orphans;
        int floats = 0;
        for (const auto& d : params::all())
            if (d.kind == params::Kind::Float)
            {
                ++floats;
                if (design.count (d.id) == 0)
                    designMissing.add (d.id);
            }
        for (const auto& [id, item] : design)
        {
            bool known = false;
            for (const auto& d : params::all())
                known = known || (d.kind == params::Kind::Float && id == d.id);
            if (! known)
                orphans.add (juce::String (id));
        }
        check (designMissing.isEmpty() && orphans.isEmpty() && (int) design.size() == floats,
               "design file has a knob for every float parameter and nothing else",
               juce::String ((int) design.size()) + " knobs" + (designMissing.isEmpty() ? "" : "; designMissing " + designMissing.joinIntoString (","))
                   + (orphans.isEmpty() ? "" : "; orphans " + orphans.joinIntoString (",")));
    }

    // Paint cost: the meters and header repaint 30 times a second; a full frame happens on open and resize.
    {
        auto meterFrame = [&]
        {
            juce::Image img (juce::Image::ARGB, editor->getWidth(), editor->getHeight(), true);
            juce::Graphics g (img);
            for (auto* child : editor->getChildren())
                if (dynamic_cast<ArcWell*> (child) != nullptr)
                {
                    juce::Graphics::ScopedSaveState save (g);
                    g.setOrigin (child->getPosition());
                    child->paintEntireComponent (g, false);
                }
        };
        auto fullFrame = [&] { editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f); };
        auto timeIt = [] (auto&& f, int n)
        {
            f();
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            for (int i = 0; i < n; ++i)
                f();
            return (juce::Time::getMillisecondCounterHiRes() - t0) / n;
        };
        const double meters = timeIt (meterFrame, 60), full = timeIt (fullFrame, 20);
        check (meters < 8.0, "meter refresh paints well inside a 30 Hz frame",
               "meters " + juce::String (meters, 2) + " ms per frame (" + juce::String (meters * 30.0 / 10.0, 1)
                   + " % of one core at 30 Hz), full editor " + juce::String (full, 1) + " ms");
    }

    auto* dlc = dynamic_cast<DualLoudnessEditor*> (editor.get());

    // The look is saved with the session (a state property, not a host parameter).
    {
        dlc->setSkin (theme::Skin::modern, false);
        juce::MemoryBlock saved;
        p.getStateInformation (saved);
        auto reopenedOwner = std::make_unique<DualLoudnessProcessor>();   // on the heap, as in a host (265 KB each)
        auto& reopened = *reopenedOwner;
        reopened.setStateInformation (saved.getData(), (int) saved.getSize());
        std::unique_ptr<juce::AudioProcessorEditor> e2 (reopened.createEditorAndMakeActive());
        const bool kept = dynamic_cast<DualLoudnessEditor*> (e2.get())->getSkin() == theme::Skin::modern;
        reopened.editorBeingDeleted (e2.get());
        e2.reset();
        check (kept && reopened.getParameters().size() == p.getParameters().size(),
               "the chosen look is restored with the session and adds no host parameter");
    }

    // Every look paints; snapshots of each (editor.png, editor-modern.png, editor-dark.png, editor-matrix.png).
    for (int i = 0; i < theme::numSkins; ++i)
    {
        const auto skin = (theme::Skin) i;
        dlc->setSkin (skin, false);
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
        const auto ms = juce::Time::getMillisecondCounterHiRes() - t0;
        const auto name = juce::String (theme::skinNames[i]).toLowerCase();
        check (ms < 250.0 && dlc->getSkin() == skin, "the " + name + " look paints the whole editor",
               juce::String (ms, 1) + " ms at 2x (first frame, caches built)");
        if (argc > 1)
        {
            auto out = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]);
            if (i > 0)
                out = out.getSiblingFile (out.getFileNameWithoutExtension() + "-" + name + out.getFileExtension());
            out.deleteFile();
            juce::FileOutputStream stream (out);
            juce::PNGImageFormat().writeImageToStream (image, stream);
            std::cout << "snapshot: " << out.getFullPathName() << std::endl;
        }
    }

    // Visual sweep in every look, in process (deterministic, unlike a hidden host): moving each parameter to its
    // other extreme through the host-facing API must change the editor's pixels.
    {
        auto snapshot = [&] { return editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f); };
        auto changedShare = [] (const juce::Image& first, const juce::Image& second)
        {
            int changed = 0;
            for (int y = 0; y < first.getHeight(); ++y)
                for (int x = 0; x < first.getWidth(); ++x)
                {
                    const auto c1 = first.getPixelAt (x, y), c2 = second.getPixelAt (x, y);
                    changed += std::abs (c1.getRed() - c2.getRed()) + std::abs (c1.getGreen() - c2.getGreen()) + std::abs (c1.getBlue() - c2.getBlue()) > 72;
                }
            return (double) changed / (double) (first.getWidth() * first.getHeight());
        };
        juce::StringArray notShown;
        for (int i = 0; i < theme::numSkins; ++i)
        {
            dlc->setSkin ((theme::Skin) i, false);
            for (auto* param : p.getParameters())
            {
                const float before = param->getValue();
                const auto shotBefore = snapshot();
                param->setValueNotifyingHost (before < 0.5f ? 1.0f : 0.0f);
                const auto shotAfter = snapshot();
                param->setValueNotifyingHost (before);
                if (changedShare (shotBefore, shotAfter) < 0.00005)
                    notShown.add (juce::String (theme::skinNames[i]).toLowerCase() + ":" + param->getName (32));
            }
        }
        check (notShown.isEmpty(), "every parameter visibly changes the editor in all four looks",
               notShown.isEmpty() ? juce::String (p.getParameters().size()) + " parameters x 4 looks" : notShown.joinIntoString (", "));
    }

    // Waterfall: input and output in one history point describe the same audio (the input is delayed by the
    // latency in the stream). With nothing compressing they must match; then a snapshot with compression.
    {
        auto wOwner = std::make_unique<DualLoudnessProcessor>();   // on the heap, as in a host (265 KB each)
        auto& w = *wOwner;
        w.setPlayConfigDetails (2, 2, 48000.0, 512);
        w.prepareToPlay (48000.0, 512);
        auto* thr = w.state.getParameter ("threshold");
        thr->setValueNotifyingHost (thr->convertTo0to1 (0.0f));   // 0 LUFS: nothing compresses
        auto* crestP = w.state.getParameter ("fastCrest");
        crestP->setValueNotifyingHost (crestP->convertTo0to1 (24.0f));
        juce::Random hitRng (3);
        juce::AudioBuffer<float> b (2, 512);
        juce::MidiBuffer m;
        auto feed = [&] (int blocks, float base)
        {
            for (int i = 0; i < blocks; ++i)
            {
                for (int n = 0; n < 512; ++n)
                {
                    const int t = i * 512 + n;
                    const float burst = (t % 24000) < 2400 ? 0.8f : base;   // a loud hit every 0.5 s
                    const float v = (hitRng.nextFloat() * 2.0f - 1.0f) * burst;
                    b.setSample (0, n, v);
                    b.setSample (1, n, v * 0.8f);
                }
                w.processBlock (b, m);
            }
        };
        feed (940, 0.05f);   // 10 s
        std::vector<dlc::HistoryPoint> pts;
        w.history.drain ([&] (const dlc::HistoryPoint& pt) { pts.push_back (pt); });
        int matched = 0, compared = 0;
        for (size_t i = 200; i < pts.size(); ++i)
        {
            ++compared;
            matched += std::abs (pts[i].inPeak - pts[i].outPeak) < 0.5f ? 1 : 0;
        }
        check (compared > 1500 && matched >= compared * 95 / 100, "waterfall: input and output of a point are the same audio (latency aligned)",
               juce::String (matched) + " of " + juce::String (compared) + " points within 0.5 dB");

        // 3D waterfall from a music-like signal (kick, bass, chord, hats), one slice per 3 blocks (~32 ms)
        std::unique_ptr<juce::AudioProcessorEditor> we (w.createEditorAndMakeActive());
        auto* wed = dynamic_cast<DualLoudnessEditor*> (we.get());
        auto& panel = wed->getWaterfall();
        juce::Random hatRng (9);
        double phase = 0.0;
        auto music = [&] (int blocks)
        {
            for (int i = 0; i < blocks; ++i)
            {
                for (int n = 0; n < 512; ++n)
                {
                    const double tm = (phase += 1.0) / 48000.0;
                    const double beat = std::fmod (tm, 0.5), half = std::fmod (tm, 0.25);
                    const double kick = 0.8 * std::exp (-beat / 0.08) * std::sin (2 * juce::MathConstants<double>::pi * (55.0 + 90.0 * std::exp (-beat / 0.02)) * beat);
                    const double bass = 0.15 * std::sin (2 * juce::MathConstants<double>::pi * 110.0 * tm);
                    double chord = 0.0;
                    for (double f : { 440.0, 554.4, 659.3 })
                        chord += 0.05 * std::sin (2 * juce::MathConstants<double>::pi * f * tm);
                    const double hat = 0.12 * std::exp (-half / 0.015) * (hatRng.nextFloat() * 2.0 - 1.0);
                    const float v = (float) (kick + bass + chord + hat);
                    b.setSample (0, n, v);
                    b.setSample (1, n, v);
                }
                w.processBlock (b, m);
                if (i % 3 == 2)
                    wed->updateWaterfall (true);
            }
        };
        music (300);   // nothing compresses yet: each slice's input and output spectra must be the same audio
        const auto& newest = panel.view3d().slice (0);
        int matching = 0, audible = 0;
        for (size_t col = 0; col < (size_t) Waterfall3D::columns; ++col)
            if (newest.in[col] > -80.0f)
            {
                ++audible;
                matching += std::abs (newest.in[col] - newest.out[col]) < 0.5f ? 1 : 0;
            }
        // The view keeps `depth` slices; this signal is sparse above the hats, so 30+ audible columns is plenty.
        check (panel.view3d().size() == Waterfall3D::depth && audible > 30 && matching == audible,
               "3D waterfall: a slice's input and output spectra are the same audio (latency aligned)",
               juce::String (panel.view3d().size()) + " slices; " + juce::String (matching) + " of " + juce::String (audible) + " audible columns within 0.5 dB");

        thr->setValueNotifyingHost (thr->convertTo0to1 (-30.0f));
        crestP->setValueNotifyingHost (crestP->convertTo0to1 (3.0f));
        music (300);
        // the 3D wall shows the slow and the total gain reduction, as the 2D view does: both must be recorded
        int slowSlices = 0, fastBeyondSlow = 0;
        for (int age = 0; age < panel.view3d().size(); ++age)
        {
            const auto& sl = panel.view3d().slice (age);
            slowSlices += sl.slowGr < -1.0f ? 1 : 0;
            fastBeyondSlow += sl.totalGr < sl.slowGr - 1.0f ? 1 : 0;
        }
        check (slowSlices > 40 && fastBeyondSlow > 5, "3D waterfall slices carry the slow and the total gain reduction",
               juce::String (slowSlices) + " slices with slow GR, " + juce::String (fastBeyondSlow) + " with fast GR beyond it");

        panel.setSize (960, 520);
        for (int i : { 0, 3, 1 })   // cyber, matrix, modern
        {
            panel.setLook (theme::look ((theme::Skin) i));
            if (argc > 1)
            {
                auto out = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]);
                out = out.getSiblingFile ("waterfall3d-" + juce::String (theme::skinNames[i]).toLowerCase() + ".png");
                out.deleteFile();
                juce::FileOutputStream stream (out);
                juce::PNGImageFormat().writeImageToStream (panel.createComponentSnapshot (panel.getLocalBounds(), true, 2.0f), stream);
                std::cout << "snapshot: " << out.getFullPathName() << std::endl;
            }
        }
        panel.view2d().setThreshold (-30.0f);
        panel.view2d().setSize (960, 520);
        if (argc > 1)
        {
            panel.view2d().setLook (theme::look (theme::Skin::cyber));
            auto out = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]).getSiblingFile ("waterfall2d-cyber.png");
            out.deleteFile();
            juce::FileOutputStream stream (out);
            juce::PNGImageFormat().writeImageToStream (panel.view2d().createComponentSnapshot (panel.view2d().getLocalBounds(), true, 2.0f), stream);
        }
        w.editorBeingDeleted (we.get());
        we.reset();
    }

    dlc->setSkin (theme::Skin::cyber, false);

    p.editorBeingDeleted (editor.get());   // what a host's wrapper does before destroying the editor
    editor.reset();
    std::cout << std::endl << (failures == 0 ? "ALL PASSED" : "FAILURES") << " (" << failures << " failed)" << std::endl;
    return failures == 0 ? 0 : 1;
}
