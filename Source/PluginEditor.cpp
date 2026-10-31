#include "PluginEditor.h"
#include "EmbeddedDesign.h"

namespace
{
constexpr int editorWidth = 1000, editorHeight = 636;
const juce::Identifier skinProperty { "skin" };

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

// The look chosen last on this machine, for new instances.
std::unique_ptr<juce::PropertiesFile> machineSettings()
{
    juce::PropertiesFile::Options o;
    o.applicationName = "Dual Loudness Comp";
    o.filenameSuffix = ".settings";
    o.folderName = "MinComp";
    o.osxLibrarySubFolder = "Application Support";
    return std::make_unique<juce::PropertiesFile> (o);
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
        { "Main", "MAIN", "THRESHOLD // MODE", { 16, 288, 300, 336 } },
        { "Slow engine (loudness)", "SLOW", "LOUDNESS LEVELLER", { 328, 288, 320, 336 } },
        { "Fast engine (crest)", "FAST", "CREST // TRANSIENTS", { 660, 288, 324, 336 } },
    };
    captions = { { "DETECTOR", { 16 + 12, 288 + 86, 96, 28 } }, { "WINDOW", { 328 + 12, 288 + 240, 96, 28 } } };

    for (auto* well : { &inWell, &grWell, &outWell })
        addAndMakeVisible (*well);
    inWell.setBounds (16, 80, 312, 196);
    grWell.setBounds (344, 80, 312, 196);
    outWell.setBounds (672, 80, 312, 196);
    inWell.rows[0].name = outWell.rows[0].name = "L";
    inWell.rows[1].name = outWell.rows[1].name = "R";
    grWell.rows[0].name = "SLOW";
    grWell.rows[1].name = "FAST";

    const auto design = designItems();
    for (const auto& def : params::all())
    {
        const auto origin = sectionFor (def.group).bounds.getTopLeft();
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
                auto knob = std::make_unique<NeonKnob> (item);
                sliderAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (owner.state, def.id, *knob));
                knob->setDoubleClickReturnValue (true, def.def);
                knob->setBounds (juce::Rectangle<float> (item.x, item.y, item.width, item.height).toNearestInt() + origin);
                control = knob.get();
                knobs.push_back (std::move (knob));
                break;
            }
            case params::Kind::Bool:
            {
                auto toggle = std::make_unique<NeonToggle>();
                buttonAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (owner.state, def.id, *toggle));
                toggle->setBounds (controlBounds (def.id) + origin);
                control = toggle.get();
                toggles.push_back (std::move (toggle));
                break;
            }
            case params::Kind::Choice:
            {
                auto bank = std::make_unique<KeyBank> (*owner.state.getParameter (def.id), keyNames (def.id, def.choices));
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

    // look: the session's choice, else the one last chosen on this machine
    const auto saved = owner.state.state.getProperty (skinProperty);
    const int initial = saved.isVoid() ? machineSettings()->getIntValue ("skin", 0) : (int) saved;
    look = &theme::look (initial == 1 ? theme::Skin::modern : theme::Skin::cyber);
    skinSwitch = std::make_unique<SkinSwitch> (initial == 1 ? 1 : 0, [this] (int i) { setSkin (i == 1 ? theme::Skin::modern : theme::Skin::cyber); });
    skinSwitch->setComponentID ("skin");
    skinSwitch->setTitle ("Look");
    skinSwitch->setBounds (400, 42, 132, 22);
    addAndMakeVisible (*skinSwitch);
    applyLook();

    setSize (editorWidth, editorHeight);
    timerCallback();
    startTimerHz (30);
}

void DualLoudnessEditor::setSkin (theme::Skin skin, bool rememberOnThisMachine)
{
    look = &theme::look (skin);
    const int index = skin == theme::Skin::modern ? 1 : 0;
    owner.state.state.setProperty (skinProperty, index, nullptr);
    if (rememberOnThisMachine)
    {
        auto settings = machineSettings();
        settings->setValue ("skin", index);
        settings->saveIfNeeded();
    }
    applyLook();
}

void DualLoudnessEditor::applyLook()
{
    const auto& l = *look;
    for (auto* well : { &inWell, &grWell, &outWell })
        well->setLook (l);
    grWell.rows[0].colour = l.slow;
    grWell.rows[1].colour = l.fast;

    auto accentOf = [&l] (const juce::Component& c)
    {
        for (const auto& def : params::all())
            if (c.getComponentID() == def.id)
                return theme::accentFor (l, def.group);
        return l.main;
    };
    for (auto& k : knobs)   k->setLook (l, accentOf (*k));
    for (auto& t : toggles) t->setLook (l, accentOf (*t));
    for (auto& b : banks)   b->setLook (l, accentOf (*b));
    skinSwitch->setLook (l, l.neon ? l.slow : l.main);
    skinSwitch->setSelected (l.skin == theme::Skin::modern ? 1 : 0);
    repaint();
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
    const auto& l = *look;
    theme::backdrop (g, l, getLocalBounds().toFloat());

    // header: title, then LOUDNESS / CREST / LATENCY readouts
    auto h = header.toFloat().reduced (20.0f, 8.0f);
    theme::title (g, l, h.withHeight (34.0f));
    g.setColour (l.textDim);
    g.setFont (theme::font (l.neon ? 10.5f : 10.0f, l.neon));
    g.drawText (l.neon ? "PHASE-CLEAN DUAL-ENGINE COMPRESSOR  //  DELAY x GAIN" : "Phase-clean dual-engine compressor",
                h.withTrimmedTop (36.0f).withHeight (16.0f).withWidth (360.0f), juce::Justification::centredLeft, false);

    struct Readout { const char* label; float value; juce::Colour colour; const char* unit; };
    const double rate = owner.getSampleRate() > 0.0 ? owner.getSampleRate() : 48000.0;
    const Readout readouts[] = {
        { "LOUDNESS", loudness, l.slow, "LUFS" },
        { "CREST", crest, l.fast, "dB" },
        { "LATENCY", (float) (owner.getLatencySamples() * 1000.0 / rate), l.neon ? l.main : l.textDim, "ms" },
    };
    float x = (float) readoutArea.getX();
    for (const auto& r : readouts)
    {
        auto box = juce::Rectangle<float> (x, 10.0f, 142.0f, 52.0f);
        if (l.neon)
        {
            g.setColour (juce::Colour (0xff020407));
            g.fillPath (gj::retro::chamfer (box, 8.0f));
            gj::retro::glowStroke (g, gj::retro::chamfer (box, 8.0f), r.colour.withAlpha (0.6f), 1.0f, 0.4f);
        }
        else
        {
            theme::card (g, l, box, 8.0f);
        }
        g.setColour (l.textDim);
        g.setFont (theme::font (9.0f));
        g.drawText (r.label, box.reduced (10.0f, 4.0f).removeFromTop (12.0f), juce::Justification::centredLeft, false);
        g.drawText (r.unit, box.reduced (10.0f, 4.0f).removeFromBottom (14.0f), juce::Justification::bottomRight, false);
        if (l.neon)
        {
            ArcWell::digitalValue (g, { box.getX() + 10.0f, box.getY() + 20.0f }, 22.0f, r.value, 5, r.colour);
        }
        else
        {
            g.setColour (r.value < -99.0f ? l.textDim : l.text);
            g.setFont (juce::Font (juce::FontOptions (24.0f, juce::Font::bold)));
            g.drawText (r.value < -99.0f ? juce::String ("--") : juce::String (r.value, 1),
                        box.reduced (10.0f, 0.0f).withTrimmedTop (16.0f).withTrimmedRight (34.0f), juce::Justification::centredLeft, false);
        }
        x += 150.0f;
    }

    for (const auto& s : sections)
    {
        auto r = s.bounds.toFloat();
        const auto accent = theme::accentFor (l, s.group);
        theme::sectionPlate (g, l, r, accent);
        auto title = r.reduced (l.neon ? 16.0f : 26.0f, 0.0f).removeFromTop (l.neon ? 36.0f : 38.0f);
        if (l.neon)
        {
            theme::label (g, l, s.title, title.removeFromLeft (70.0f), accent, theme::font (17.0f));
            g.setColour (l.textDim);
            g.setFont (theme::font (9.5f));
            g.drawText (s.subtitle, title, juce::Justification::centredLeft, false);
        }
        else
        {
            g.setColour (l.text);
            g.setFont (juce::Font (juce::FontOptions (15.0f, juce::Font::bold)));
            g.drawText (s.title.substring (0, 1) + s.title.substring (1).toLowerCase(), title.removeFromLeft (60.0f), juce::Justification::centredLeft, false);
            g.setColour (l.textDim);
            g.setFont (theme::font (9.5f, false));
            g.drawText (s.subtitle.toLowerCase().replace ("//", "/").replaceSection (0, 1, s.subtitle.substring (0, 1)), title,
                        juce::Justification::centredLeft, false);
        }
    }
    for (const auto& [text, r] : captions)
    {
        g.setColour (l.textDim);
        g.setFont (theme::font (l.neon ? 10.0f : 9.5f, l.neon));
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
