// Plugin-level tests: the real AudioProcessor and editor, linked from the plugin's shared code.
//
//   dlc_plugin_tests [snapshot.png]

#include <JuceHeader.h>
#include "PluginProcessor.h"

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
    juce::ScopedJuceInitialiser_GUI juceInit;

    DualLoudnessProcessor p;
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
    DualLoudnessProcessor q;
    q.setStateInformation (state.getData(), (int) state.getSize());
    bool same = true;
    for (const auto& d : params::all())
        same = same && std::abs (p.state.getRawParameterValue (d.id)->load() - q.state.getRawParameterValue (d.id)->load()) < 1e-6f;
    check (same, "state round trip restores every parameter");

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

    if (argc > 1)
    {
        const juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
        auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
        out.deleteFile();
        juce::FileOutputStream stream (out);
        juce::PNGImageFormat().writeImageToStream (image, stream);
        std::cout << "snapshot: " << out.getFullPathName() << std::endl;
    }

    editor.reset();
    std::cout << std::endl << (failures == 0 ? "ALL PASSED" : "FAILURES") << " (" << failures << " failed)" << std::endl;
    return failures == 0 ? 0 : 1;
}
