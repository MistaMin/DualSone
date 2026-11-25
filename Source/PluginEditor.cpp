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
    if (id == "slowWindow") return { "200 MS", "400 MS", "3 S" };
    return fallback;
}

// Positions of the switches and key banks, relative to their section (knobs come from the design CSV).
juce::Rectangle<int> controlBounds (const juce::String& id)
{
    if (id == "mode")       return { 8, 44, 284, 32 };
    if (id == "detector")   return { 110, 86, 182, 28 };
    if (id == "slowOn")     return { 232, 6, 80, 26 };
    if (id == "slowWindow") return { 98, 240, 214, 28 };
    if (id == "fastOn")     return { 236, 6, 80, 26 };
    if (id == "autoGain")   return { 72, 293, 70, 26 };
    if (id == "delta")      return { 222, 293, 70, 26 };
    return {};
}

// The look chosen last on this machine, for new instances.
std::unique_ptr<juce::PropertiesFile> machineSettings()
{
    juce::PropertiesFile::Options o;
    o.applicationName = "DualSone";
    o.filenameSuffix = ".settings";
    o.folderName = "OpenGrid";
    o.osxLibrarySubFolder = "Application Support";
    return std::make_unique<juce::PropertiesFile> (o);
}

theme::Skin skinFromIndex (int i)
{
    return (theme::Skin) juce::jlimit (0, theme::numSkins - 1, i);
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
    captions = { { "DETECTOR", { 16 + 12, 288 + 86, 96, 28 } }, { "WINDOW", { 328 + 12, 288 + 240, 86, 28 } },
                 { "AUTOGAIN", { 16 + 12, 288 + 289, 80, 18 } }, { "DELTA", { 16 + 170, 288 + 292, 50, 28 } } };
    autoGainArea = { 16 + 12, 288 + 305, 80, 14 };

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

    // look: the session's choice, else the one last chosen on this machine, which the session then keeps
    int initial = owner.sessionSkin.load();
    if (initial < 0)
    {
        initial = (int) skinFromIndex (machineSettings()->getIntValue ("skin", 0));
        int none = -1;
        if (! owner.sessionSkin.compare_exchange_strong (none, initial))
            initial = none;   // a state loaded meanwhile brought its own look
    }
    look = &theme::look (skinFromIndex (initial));
    skinSwitch = std::make_unique<CallbackKeys> (juce::StringArray (theme::skinNames, theme::numSkins), (int) look->skin,
                                                  [this] (int i) { setSkin (skinFromIndex (i)); });
    skinSwitch->setComponentID ("skin");
    skinSwitch->setTitle ("Look");
    skinSwitch->setBounds (300, 12, 228, 24);
    addAndMakeVisible (*skinSwitch);

    waterfallButton = std::make_unique<WindowButton> ("WATERFALL", [this] { setWaterfallOpen (! isWaterfallOpen()); });
    waterfallButton->setComponentID ("waterfall");
    waterfallButton->setTitle ("Waterfall");
    waterfallButton->setBounds (300, 40, 228, 24);
    addAndMakeVisible (*waterfallButton);

    applyLook();
    setSize (editorWidth, editorHeight);
    owner.history.drain ([] (const dlc::HistoryPoint&) {});   // the ring filled while no editor read it: that is old audio
    timerCallback();
    startTimerHz (30);
}

void DualLoudnessEditor::updateWaterfall (bool force)
{
    // 2D history: always collect; note the deepest gain reduction for the next 3D slice
    bool added = false;
    owner.history.drain ([this, &added] (const dlc::HistoryPoint& pt)
    {
        waterfall.view2d().add (pt);
        sliceSlow = juce::jmin (sliceSlow, pt.slowGr);
        sliceTotal = juce::jmin (sliceTotal, pt.slowGr + pt.fastGr);
        added = true;
    });
    waterfall.view2d().setThreshold (owner.state.getRawParameterValue ("threshold")->load());
    const bool open = isWaterfallOpen();
    if (added && open && ! waterfall.showing3d())
        waterfall.view2d().repaint();

    // 3D: one spectrum slice per tick while it is on screen
    if (! (force || (open && waterfall.showing3d())))
    {
        sliceSlow = sliceTotal = 0.0f;   // no slice is being built: this gain reduction must not land in a later one
        return;
    }
    if (! added)
        return;
    const double rate = owner.getSampleRate() > 0.0 ? owner.getSampleRate() : 48000.0;
    if (inAnalyser.fftSize() == 0 || ! juce::approximatelyEqual (inAnalyser.sampleRate(), rate))
    {
        for (auto* a : { &inAnalyser, &outAnalyser })
        {
            a->configure (4096, rate);
            a->setTilt (4.5f);   // pink noise reads flat
        }
        inColumns.assign (Waterfall3D::columns, 0.0f);
        outColumns.assign (Waterfall3D::columns, 0.0f);
        smoothScratch.assign (Waterfall3D::columns, 0.0f);
        smoothPrefix.assign (Waterfall3D::columns + 1, 0.0);
        rawColumns.assign (Waterfall3D::columns, 0.0f);
    }
    inAnalyser.reset();
    outAnalyser.reset();
    if (! inAnalyser.analyse (owner.spectrumIn, 0) || ! outAnalyser.analyse (owner.spectrumOut, 0))
        return;
    namespace sp = goodlookinui::spectrum;
    const float octaves = std::log2 (Waterfall3D::fMax / Waterfall3D::fMin);
    for (auto [an, cols] : { std::pair { &inAnalyser, &inColumns }, std::pair { &outAnalyser, &outColumns } })
    {
        sp::toColumns (an->displayDb().data(), an->numBins(), rate, Waterfall3D::columns, Waterfall3D::fMin, Waterfall3D::fMax, rawColumns.data());
        sp::smoothColumns (rawColumns.data(), cols->data(), Waterfall3D::columns, octaves, 6, smoothScratch.data(), smoothPrefix.data());
    }
    waterfall.view3d().addSlice (inColumns.data(), outColumns.data(), sliceSlow, sliceTotal);
    sliceSlow = sliceTotal = 0.0f;
    if (open)
        waterfall.view3d().repaint();
}

DualLoudnessEditor::~DualLoudnessEditor()
{
    waterfallWindow.reset();   // before the view it shows
}

void DualLoudnessEditor::setWaterfallOpen (bool open)
{
    if (open && waterfallWindow == nullptr)
        waterfallWindow = std::make_unique<WaterfallWindow> (waterfall, [this] { waterfallButton->setOpen (false); });
    if (waterfallWindow != nullptr)
    {
        waterfallWindow->setVisible (open);
        if (open)
            waterfallWindow->toFront (true);
    }
    waterfallButton->setOpen (open);
}

void DualLoudnessEditor::setSkin (theme::Skin skin, bool rememberOnThisMachine)
{
    look = &theme::look (skin);
    owner.sessionSkin.store ((int) skin);
    if (rememberOnThisMachine)
    {
        auto settings = machineSettings();
        settings->setValue ("skin", (int) skin);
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
    skinSwitch->setLook (l, l.flat() ? l.main : l.slow);
    skinSwitch->setSelected ((int) l.skin);
    waterfallButton->setLook (l, l.flat() ? l.main : l.fast);
    waterfall.setLook (l);
    background = {};
    repaint();
}

const DualLoudnessEditor::Section& DualLoudnessEditor::sectionFor (const juce::String& group) const
{
    for (const auto& s : sections)
        if (s.group == group)
            return s;
    return sections.front();
}

// Everything that changes only with the look or the size: backdrop, title, plates, section titles, captions.
void DualLoudnessEditor::paintStatic (juce::Graphics& g)
{
    const auto& l = *look;
    theme::backdrop (g, l, getLocalBounds().toFloat());

    auto h = header.toFloat().reduced (20.0f, 8.0f);
    theme::title (g, l, h.withHeight (34.0f));
    g.setColour (l.textDim);
    g.setFont (theme::uiFont (l, 10.5f, ! l.flat()));
    g.drawText (theme::subtitle (l), h.withTrimmedTop (36.0f).withHeight (16.0f).withWidth (260.0f), juce::Justification::centredLeft, false);

    for (const auto& s : sections)
    {
        auto r = s.bounds.toFloat();
        const auto accent = theme::accentFor (l, s.group);
        if (l.terminal())
        {
            theme::sectionPlate (g, l, r, accent, "[ " + s.title + " ]");
            g.setColour (l.textDim);
            g.setFont (theme::mono (10.0f, false));
            g.drawText ("// " + s.subtitle.toLowerCase().replace ("// ", ""), juce::Rectangle<float> (r.getX() + 18.0f, r.getY() + 12.0f, 200.0f, 16.0f),
                        juce::Justification::centredLeft, false);
            continue;
        }
        theme::sectionPlate (g, l, r, accent);
        auto title = r.reduced (l.neon() ? 16.0f : 26.0f, 0.0f).removeFromTop (l.neon() ? 36.0f : 38.0f);
        if (l.neon())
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
        g.setFont (theme::uiFont (l, l.flat() ? 9.5f : 10.0f, ! l.flat()));
        g.drawText (l.terminal() ? text.toLowerCase() + ":" : text, r, juce::Justification::centredLeft, false);
    }

    // a thin rule between the AUTOGAIN and DELTA pairs, so each caption reads with its own switch
    g.setColour (l.textDim.withAlpha (0.35f));
    g.fillRect (juce::Rectangle<float> (16.0f + 156.0f, 288.0f + 293.0f, 1.0f, 26.0f));
}

void DualLoudnessEditor::paint (juce::Graphics& g)
{
    const auto& l = *look;
    const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    if (background.isNull() || ! juce::approximatelyEqual (backgroundScale, scale))
    {
        background = juce::Image (juce::Image::ARGB, juce::roundToInt ((float) getWidth() * scale), juce::roundToInt ((float) getHeight() * scale), true);
        juce::Graphics bg (background);
        bg.addTransform (juce::AffineTransform::scale (scale));
        paintStatic (bg);
        backgroundScale = scale;
    }
    g.drawImageTransformed (background, juce::AffineTransform::scale (1.0f / scale));

    // LOUDNESS / CREST / LATENCY readouts
    struct Readout { const char* label; float value; juce::Colour colour; const char* unit; };
    const Readout readouts[] = {
        { "LOUDNESS", loudness, l.slow, loudnessUnit() },
        { "CREST", crest, l.fast, "dB" },
        { "LATENCY", latency, l.flat() ? l.textDim : l.main, "ms" },
    };
    float x = (float) readoutArea.getX();
    for (const auto& r : readouts)
    {
        auto box = juce::Rectangle<float> (x, 10.0f, 142.0f, 52.0f);
        switch (l.family)
        {
            case theme::Family::neon:
                g.setColour (juce::Colour (0xff020407));
                g.fillPath (gj::retro::chamfer (box, 8.0f));
                gj::retro::glowStroke (g, gj::retro::chamfer (box, 8.0f), r.colour.withAlpha (0.6f), 1.0f, 0.4f);
                break;
            case theme::Family::terminal:
                theme::terminalFrame (g, l, box, r.colour);
                break;
            case theme::Family::flat:
            default:
                theme::card (g, l, box, 8.0f);
        }
        g.setColour (l.textDim);
        g.setFont (theme::uiFont (l, 9.0f));
        g.drawText (l.terminal() ? juce::String (r.label).toLowerCase() : juce::String (r.label), box.reduced (10.0f, 4.0f).removeFromTop (12.0f),
                    juce::Justification::centredLeft, false);
        g.drawText (r.unit, box.reduced (10.0f, 4.0f).removeFromBottom (14.0f), juce::Justification::bottomRight, false);
        const auto text = r.value < -99.0f ? juce::String ("--") : juce::String (r.value, 1);
        auto numberArea = box.reduced (10.0f, 0.0f).withTrimmedTop (16.0f).withTrimmedRight (34.0f);
        switch (l.family)
        {
            case theme::Family::neon:
                ArcWell::digitalValue (g, { box.getX() + 10.0f, box.getY() + 20.0f }, 22.0f, r.value, 5, r.colour);
                break;
            case theme::Family::terminal:
                theme::label (g, l, text, numberArea, r.colour, theme::mono (22.0f));
                break;
            case theme::Family::flat:
            default:
                g.setColour (r.value < -99.0f ? l.textDim : l.text);
                g.setFont (juce::Font (juce::FontOptions (24.0f, juce::Font::bold)));
                g.drawText (text, numberArea, juce::Justification::centredLeft, false);
        }
        x += 150.0f;
    }

    // the make-up autogain is applying now, under its caption
    g.setColour (paramOn ("autoGain") ? l.main : l.textDim);
    g.setFont (l.terminal() ? theme::mono (10.0f) : theme::uiFont (l, 9.5f));
    g.drawText ((autoGain >= 0.05f ? "+" : "") + juce::String (std::abs (autoGain) < 0.05f ? 0.0f : autoGain, 1) + " dB",
                autoGainArea, juce::Justification::centredLeft, false);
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

    // crest below -99 is "not measured" (silence, no context yet) and shows dashes; a measured crest shows from 0 up
    const float rawCrest = owner.crest.load(), newCrest = rawCrest < -99.0f ? rawCrest : juce::jmax (0.0f, rawCrest);
    const float newLoudness = owner.loudness.load();
    const double rate = owner.getSampleRate() > 0.0 ? owner.getSampleRate() : 48000.0;
    const float newLatency = (float) (owner.getLatencySamples() * 1000.0 / rate);   // changes on prepareToPlay, also in silence
    const bool newRms = paramOn ("detector");
    if (std::abs (newLoudness - loudness) >= 0.05f || std::abs (newCrest - crest) >= 0.05f || std::abs (newLatency - latency) >= 0.05f
        || newRms != rmsShown)
    {
        loudness = newLoudness;
        crest = newCrest;
        latency = newLatency;
        rmsShown = newRms;
        repaint (readoutArea);
    }
    const float newAutoGain = owner.autoGainDb.load();
    const bool autoGainOn = paramOn ("autoGain");
    if (std::abs (newAutoGain - autoGain) >= 0.05f || autoGainOn != autoGainShownOn)
    {
        autoGain = newAutoGain;
        autoGainShownOn = autoGainOn;
        repaint (autoGainArea);
    }

    updateWaterfall();

    // a state loaded while the editor is open (session, preset) brings its own look; one without a look keeps this one
    int savedSkin = owner.sessionSkin.load();
    if (savedSkin < 0)
        owner.sessionSkin.compare_exchange_strong (savedSkin, (int) look->skin);
    else if (skinFromIndex (savedSkin) != look->skin)
        setSkin (skinFromIndex (savedSkin), false);

    // an engine switched off greys its knobs
    const bool slowOn = paramOn ("slowOn"), fastOn = paramOn ("fastOn");
    for (auto& k : knobs)
    {
        const auto id = k->getComponentID();
        k->setActive (id.startsWith ("slow") ? slowOn : id.startsWith ("fast") ? fastOn : true);
    }
}
