#include "PluginEditor.h"
#include "EmbeddedDesign.h"

namespace
{
constexpr int editorWidth = 1000, editorHeight = 636;

// Key names for the choice parameters (the registry keeps the host-facing names).
juce::StringArray keyNames (const juce::String& id, const juce::StringArray& fallback)
{
    if (id == "mode")       return { "PARALLEL", "SERIES", "FAST-LED", "MIX" };
    if (id == "detector")   return { "LUFS", "RMS" };
    if (id == "slowWindow") return { "400 MS", "3 S" };
    return fallback;
}

// Positions of the switches and key banks, relative to their section (knobs come from the design CSV).
juce::Rectangle<int> controlBounds (const juce::String& id)
{
    if (id == "mode")       return { 8, 44, 284, 32 };
    if (id == "detector")   return { 110, 86, 182, 28 };
    if (id == "slowOn")     return { 232, 6, 80, 26 };
    if (id == "slowWindow") return { 110, 240, 200, 28 };
    if (id == "fastOn")     return { 236, 6, 80, 26 };
    return {};
}
} // namespace

std::map<std::string, glui::Item> DualLoudnessEditor::designItems()
{
    std::map<std::string, glui::Item> items;
    std::istringstream in (dualLoudnessDesign);
    for (auto& item : glui::readDesign (in))
        items[item.parameter] = item;
    return items;
}

DualLoudnessEditor::DualLoudnessEditor (DualLoudnessProcessor& p)
    : AudioProcessorEditor (p), owner (p)
{
    setOpaque (true);

    header = { 0, 0, editorWidth, 72 };
    readoutArea = { editorWidth - 3 * 150 - 16, 8, 3 * 150, 56 };
    sections = {
        { "Main", "MAIN", "THRESHOLD // MODE", { 16, 288, 300, 336 }, theme::yellow },
        { "Slow engine (loudness)", "SLOW", "LOUDNESS LEVELLER", { 328, 288, 320, 336 }, theme::cyan },
        { "Fast engine (crest)", "FAST", "CREST // TRANSIENTS", { 660, 288, 324, 336 }, theme::magenta },
    };
    captions = { { "DETECTOR", { 16 + 12, 288 + 86, 96, 28 } }, { "WINDOW", { 328 + 12, 288 + 240, 96, 28 } } };

    for (auto* well : { &inWell, &grWell, &outWell })
        addAndMakeVisible (*well);
    inWell.setBounds (16, 80, 312, 196);
    grWell.setBounds (344, 80, 312, 196);
    outWell.setBounds (672, 80, 312, 196);
    inWell.rows[0].name = outWell.rows[0].name = "L";
    inWell.rows[1].name = outWell.rows[1].name = "R";
    grWell.rows[0] = { "SLOW", 0.0f, 0.0f, 0.0f, theme::cyan };
    grWell.rows[1] = { "FAST", 0.0f, 0.0f, 0.0f, theme::magenta };

    const auto design = designItems();
    for (const auto& def : params::all())
    {
        const auto& section = sectionFor (def.group);
        const auto origin = section.bounds.getTopLeft();
        juce::Component* control = nullptr;

        switch (def.kind)
        {
            case params::Kind::Float:
            {
                const auto it = design.find (def.id);
                jassert (it != design.end());   // every float parameter needs a row in Designs/DualLoudnessComp.csv
                if (it == design.end())
                    continue;
                const auto& item = it->second;
                auto knob = std::make_unique<NeonKnob> (item, section.accent);
                sliderAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (owner.state, def.id, *knob));
                knob->setDoubleClickReturnValue (true, def.def);
                knob->setBounds (juce::Rectangle<float> (item.x, item.y, item.width, item.height).toNearestInt() + origin);
                control = knob.get();
                knobs.push_back (std::move (knob));
                break;
            }
            case params::Kind::Bool:
            {
                auto toggle = std::make_unique<NeonToggle> (section.accent);
                buttonAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (owner.state, def.id, *toggle));
                toggle->setBounds (controlBounds (def.id) + origin);
                control = toggle.get();
                toggles.push_back (std::move (toggle));
                break;
            }
            case params::Kind::Choice:
            {
                auto bank = std::make_unique<KeyBank> (*owner.state.getParameter (def.id), keyNames (def.id, def.choices), section.accent);
                bank->setBounds (controlBounds (def.id) + origin);
                control = bank.get();
                banks.push_back (std::move (bank));
                break;
            }
        }
        control->setComponentID (def.id);
        control->setTitle (def.name);   // accessibility and hosts' control lists
        addAndMakeVisible (*control);
    }

    setSize (editorWidth, editorHeight);
    timerCallback();
    startTimerHz (30);
}

const DualLoudnessEditor::Section& DualLoudnessEditor::sectionFor (const juce::String& group) const
{
    for (const auto& s : sections)
        if (s.group == group)
            return s;
    return sections.front();
}

void DualLoudnessEditor::paint (juce::Graphics& g)
{
    theme::backdrop (g, getLocalBounds().toFloat());

    // header: title, then LOUDNESS / CREST / LATENCY readouts
    auto h = header.toFloat().reduced (20.0f, 8.0f);
    theme::glitchTitle (g, "DUAL//LOUDNESS", h.withHeight (34.0f), 27.0f);
    g.setColour (theme::textDim);
    g.setFont (theme::font (10.5f));
    g.drawText ("PHASE-CLEAN DUAL-ENGINE COMPRESSOR  //  DELAY x GAIN", h.withTrimmedTop (36.0f).withHeight (16.0f),
                juce::Justification::centredLeft, false);

    struct Readout { const char* label; float value; juce::Colour colour; const char* unit; };
    const double rate = owner.getSampleRate() > 0.0 ? owner.getSampleRate() : 48000.0;
    const Readout readouts[] = {
        { "LOUDNESS", loudness, theme::cyan, "LUFS" },
        { "CREST", crest, theme::magenta, "dB" },
        { "LATENCY", (float) (owner.getLatencySamples() * 1000.0 / rate), theme::yellow, "ms" },
    };
    float x = (float) editorWidth - 3.0f * 150.0f - 16.0f;
    for (const auto& r : readouts)
    {
        auto box = juce::Rectangle<float> (x, 10.0f, 142.0f, 52.0f);
        g.setColour (juce::Colour (0xff020407));
        g.fillPath (gj::retro::chamfer (box, 8.0f));
        gj::retro::glowStroke (g, gj::retro::chamfer (box, 8.0f), r.colour.withAlpha (0.6f), 1.0f, 0.4f);
        g.setColour (theme::textDim);
        g.setFont (theme::font (9.0f));
        g.drawText (r.label, box.reduced (10.0f, 4.0f).removeFromTop (12.0f), juce::Justification::centredLeft, false);
        g.drawText (r.unit, box.reduced (10.0f, 4.0f).removeFromBottom (14.0f), juce::Justification::bottomRight, false);
        ArcWell::digitalValue (g, { box.getX() + 10.0f, box.getY() + 20.0f }, 22.0f, r.value, 5, r.colour);
        x += 150.0f;
    }

    for (const auto& s : sections)
    {
        auto r = s.bounds.toFloat();
        theme::sectionPlate (g, r, s.accent);
        auto title = r.reduced (16.0f, 0.0f).removeFromTop (36.0f);
        theme::neonText (g, s.title, title.removeFromLeft (70.0f), s.accent, theme::font (17.0f));
        g.setColour (theme::textDim);
        g.setFont (theme::font (9.5f));
        g.drawText (s.subtitle, title, juce::Justification::centredLeft, false);
    }
    for (const auto& [text, r] : captions)
    {
        g.setColour (theme::textDim);
        g.setFont (theme::font (10.0f));
        g.drawText (text, r, juce::Justification::centredLeft, false);
    }
}

void DualLoudnessEditor::timerCallback()
{
    auto setLevels = [] (ArcWell& well, const DualLoudnessProcessor::Levels& lv)
    {
        for (int c = 0; c < 2; ++c)
        {
            well.rows[(size_t) c].level = lv.vu[c].load();
            well.rows[(size_t) c].peak = lv.peak[c].load();
            well.rows[(size_t) c].number = lv.value[c].load();
        }
        well.refresh();
    };
    setLevels (inWell, owner.inputLevels);
    setLevels (outWell, owner.outputLevels);

    // gain reduction: falls at once, recovers 24 dB per second; the peak lamp holds the deepest for 2 s
    const float recover = 24.0f / 30.0f;
    auto follow = [recover] (float shown, float value) { return value < shown ? value : juce::jmin (value, shown + recover); };
    auto hold = [] (float& deep, int& age, float shown)
    {
        if (shown <= deep || ++age > 60) { deep = shown; age = 0; }
    };
    shownSlow = follow (shownSlow, owner.slowGr.load());
    shownFast = follow (shownFast, owner.fastGr.load());
    hold (deepSlow, deepSlowAge, shownSlow);
    hold (deepFast, deepFastAge, shownFast);
    grWell.rows[0].level = shownSlow;
    grWell.rows[0].peak = deepSlow;
    grWell.rows[0].number = shownSlow;
    grWell.rows[1].level = shownFast;
    grWell.rows[1].peak = deepFast;
    grWell.rows[1].number = shownFast;
    grWell.refresh();

    const float newLoudness = owner.loudness.load(), newCrest = juce::jmax (0.0f, owner.crest.load());
    if (std::abs (newLoudness - loudness) >= 0.05f || std::abs (newCrest - crest) >= 0.05f)
    {
        loudness = newLoudness;
        crest = newCrest;
        repaint (readoutArea);
    }

    // an engine switched off greys its knobs
    const bool slowOn = paramOn ("slowOn"), fastOn = paramOn ("fastOn");
    for (auto& k : knobs)
    {
        const auto id = k->getComponentID();
        k->setActive (id.startsWith ("slow") ? slowOn : id.startsWith ("fast") ? fastOn : true);
    }
}
