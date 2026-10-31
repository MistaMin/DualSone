#pragma once

// Parameter registry: the single source of IDs, names, ranges, defaults and editor grouping.
// The editor builds one control per entry, so a parameter cannot be left off the GUI.

#include <JuceHeader.h>
#include "dsp/DualLoudnessCore.h"

namespace params
{

enum class Kind { Float, Bool, Choice };

struct Def
{
    const char* id;
    const char* name;
    const char* group;      // editor section
    Kind kind;
    float min, max, def, skewCentre;   // skewCentre <= 0: linear
    const char* unit;
    juce::StringArray choices {};
};

inline const std::vector<Def>& all()
{
    static const std::vector<Def> defs {
        { "detector",      "Detector",        "Main", Kind::Choice, 0, 1, 0, 0, "", { "LUFS (K)", "RMS (flat)" } },
        { "mode",          "Mode",            "Main", Kind::Choice, 0, 3, 0, 0, "", { "Parallel", "Series", "Fast-led", "Mix" } },
        { "threshold",     "Threshold",       "Main", Kind::Float,  -40, 0, -18, 0, "LUFS" },
        { "mix",           "Mix",             "Main", Kind::Float,  0, 100, 100, 0, "%" },
        { "output",        "Output",          "Main", Kind::Float,  -24, 24, 0, 0, "dB" },

        { "slowOn",        "Slow On",         "Slow engine (loudness)", Kind::Bool,  0, 1, 1, 0, "" },
        { "slowRatio",     "Slow Ratio",      "Slow engine (loudness)", Kind::Float, 1, 10, 2, 2.5f, ":1" },
        { "slowAttack",    "Slow Attack",     "Slow engine (loudness)", Kind::Float, 50, 5000, 800, 500, "ms" },
        { "slowRelease",   "Slow Release",    "Slow engine (loudness)", Kind::Float, 100, 10000, 2500, 1500, "ms" },
        { "slowWindow",    "Slow Window",     "Slow engine (loudness)", Kind::Choice, 0, 2, 0, 0, "", { "400 ms", "3 s", "200 ms" } },

        { "fastOn",        "Fast On",         "Fast engine (crest)", Kind::Bool,  0, 1, 1, 0, "" },
        { "fastCrest",     "Fast Crest",      "Fast engine (crest)", Kind::Float, 0, 24, 6, 0, "dB" },
        { "fastRatio",     "Fast Ratio",      "Fast engine (crest)", Kind::Float, 1, 20, 3, 4, ":1" },
        { "fastAttack",    "Fast Attack",     "Fast engine (crest)", Kind::Float, 0.5f, 30, 10, 6, "ms" },
        { "fastRelease",   "Fast Release",    "Fast engine (crest)", Kind::Float, 5, 1000, 100, 100, "ms" },
        { "fastLookahead", "Fast Lookahead",  "Fast engine (crest)", Kind::Float, 0, 100, 100, 0, "%" },
    };
    return defs;
}

inline juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& d : all())
    {
        const juce::ParameterID pid { d.id, 1 };
        switch (d.kind)
        {
            case Kind::Float:
            {
                juce::NormalisableRange<float> range (d.min, d.max);
                if (d.skewCentre > 0)
                    range.setSkewForCentre (d.skewCentre);
                const juce::String unit (d.unit);
                layout.add (std::make_unique<juce::AudioParameterFloat> (
                    pid, d.name, range, d.def,
                    juce::AudioParameterFloatAttributes().withLabel (unit)
                        .withStringFromValueFunction ([unit] (float v, int)
                        {
                            const int decimals = std::abs (v) < 10.0f ? 2 : (std::abs (v) < 100.0f ? 1 : 0);
                            return juce::String (v, decimals) + " " + unit;
                        })));
                break;
            }
            case Kind::Bool:
                layout.add (std::make_unique<juce::AudioParameterBool> (pid, d.name, d.def > 0.5f));
                break;
            case Kind::Choice:
                layout.add (std::make_unique<juce::AudioParameterChoice> (pid, d.name, d.choices, (int) d.def));
                break;
        }
    }
    return layout;
}

// Builds the core's settings from parameter values looked up by registry ID
// (the plugin reads its APVTS, the render tool reads command-line values).
template <typename Getter>
dlc::Settings toSettings (Getter&& v)
{
    dlc::Settings s;
    s.kWeighted       = v ("detector") < 0.5f;
    s.mode            = (dlc::Mode) juce::jlimit (0, 3, (int) std::lround (v ("mode")));
    s.mix             = v ("mix") * 0.01f;
    s.outputDb        = v ("output");
    s.slowOn          = v ("slowOn") > 0.5f;
    s.thresholdDb     = v ("threshold");
    s.slowRatio       = v ("slowRatio");
    s.slowAttackMs    = v ("slowAttack");
    s.slowReleaseMs   = v ("slowRelease");
    // choices are appended (sessions keep their index): 0 = 400 ms, 1 = 3 s, 2 = 200 ms
    const int window = juce::jlimit (0, 2, (int) std::lround (v ("slowWindow")));
    s.slowWindowSeconds = window == 1 ? 3.0f : window == 2 ? 0.2f : 0.4f;
    s.fastOn          = v ("fastOn") > 0.5f;
    s.fastCrestDb     = v ("fastCrest");
    s.fastRatio       = v ("fastRatio");
    s.fastAttackMs    = v ("fastAttack");
    s.fastReleaseMs   = v ("fastRelease");
    s.lookahead       = v ("fastLookahead") * 0.01f;
    return s;
}

struct Reader
{
    explicit Reader (juce::AudioProcessorValueTreeState& s) : state (s) {}

    dlc::Settings read() const
    {
        return toSettings ([this] (const char* id) { return state.getRawParameterValue (id)->load(); });
    }

private:
    juce::AudioProcessorValueTreeState& state;
};

} // namespace params
