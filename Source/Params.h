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
        { "slowWindow",    "Slow Window",     "Slow engine (loudness)", Kind::Choice, 0, 2, 1, 0, "", { "200 ms", "400 ms", "3 s" } },

        { "fastOn",        "Fast On",         "Fast engine (crest)", Kind::Bool,  0, 1, 1, 0, "" },
        { "fastCrest",     "Fast Crest",      "Fast engine (crest)", Kind::Float, 0, 24, 6, 0, "dB" },
        { "fastRatio",     "Fast Ratio",      "Fast engine (crest)", Kind::Float, 1, 20, 3, 4, ":1" },
        { "fastAttack",    "Fast Attack",     "Fast engine (crest)", Kind::Float, 0.5f, 30, 10, 6, "ms" },
        { "fastRelease",   "Fast Release",    "Fast engine (crest)", Kind::Float, 5, 1000, 100, 100, "ms" },
        { "fastLookahead", "Fast Lookahead",  "Fast engine (crest)", Kind::Float, 0, 100, 100, 0, "%" },

        // Added in 1.0.1, at the end so existing parameter order and sessions are unchanged.
        { "input",         "Input",           "Main", Kind::Float,  -24, 24, 0, 0, "dB" },

        // Added in 1.2.0, at the end for the same reason.
        { "autoGain",      "Autogain",        "Main", Kind::Bool,   0, 1, 0, 0, "" },
        { "delta",         "Delta",           "Main", Kind::Bool,   0, 1, 0, 0, "" },
    };
    return defs;
}

// Display rules (OpenGrid QA): at most three digits, whole steps for dB, LUFS and ratios, and no "0.x" values.
// Times switch to seconds at 1000 ms and to microseconds below 1 ms; percentages show whole numbers.
inline bool wholeSteps (const juce::String& unit) { return unit == "dB" || unit == "LUFS" || unit == ":1"; }

// String (double, 0) is not "zero decimal places" in JUCE 8.0.15: doubleToString only applies
// fixed precision when numDecPlaces > 0, so 0 falls back to the stream default of six significant
// digits ("111.079" instead of "111"). Round explicitly for the integer branch.
inline juce::String threeDigits (double v)
{
    const double a = std::abs (v);
    if (a >= 99.95)
        return juce::String (std::lround (v));
    return juce::String (v, a < 9.995 ? 2 : 1);
}

inline juce::String formatValue (float value, const juce::String& unit)
{
    if (unit == "ms")
    {
        if (std::lround (value * 1000.0f) < 1000)
            return juce::String (std::lround (value * 1000.0f)) + juce::String (juce::CharPointer_UTF8 (" \xc2\xb5s"));
        if (value < 999.5f)
            return threeDigits (value) + " ms";
        return threeDigits (value * 0.001) + " s";
    }
    if (unit == ":1")
        return juce::String (std::lround (value)) + ":1";
    if (unit == "%" || wholeSteps (unit))
        return juce::String ((int) std::lround (value) == 0 ? 0 : (int) std::lround (value)) + " " + unit;
    return threeDigits (value) + " " + unit;
}

// Typed values: "2.5 s", "500 us" or "500 µs" for times, "4:1" for ratios, plain numbers otherwise.
inline float parseValue (const juce::String& text, const juce::String& unit)
{
    const auto t = text.trim().toLowerCase();
    float v = t.getFloatValue();
    if (unit == "ms")
    {
        if (t.endsWith ("us") || t.endsWith (juce::CharPointer_UTF8 ("\xc2\xb5s")))
            v *= 0.001f;
        else if (t.endsWith ("s") && ! t.endsWith ("ms"))
            v *= 1000.0f;
    }
    return v;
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
                const juce::String unit (d.unit);
                // Same start, end and skew as 1.0.0, so saved normalised values map to the same place; whole-step
                // units only add snapping.
                juce::NormalisableRange<float> range (d.min, d.max, wholeSteps (unit) ? 1.0f : 0.0f);
                if (d.skewCentre > 0)
                    range.setSkewForCentre (d.skewCentre);
                layout.add (std::make_unique<juce::AudioParameterFloat> (
                    pid, d.name, range, d.def,
                    juce::AudioParameterFloatAttributes().withLabel (unit)
                        .withStringFromValueFunction ([unit] (float v, int) { return formatValue (v, unit); })
                        .withValueFromStringFunction ([unit] (const juce::String& t) { return parseValue (t, unit); })));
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
    s.inputDb         = v ("input");
    s.slowOn          = v ("slowOn") > 0.5f;
    s.thresholdDb     = v ("threshold");
    s.slowRatio       = v ("slowRatio");
    s.slowAttackMs    = v ("slowAttack");
    s.slowReleaseMs   = v ("slowRelease");
    // 0 = 200 ms, 1 = 400 ms (default, BS.1770 momentary), 2 = 3 s (short-term)
    const int window = juce::jlimit (0, 2, (int) std::lround (v ("slowWindow")));
    s.slowWindowSeconds = window == 0 ? 0.2f : window == 2 ? 3.0f : 0.4f;
    s.fastOn          = v ("fastOn") > 0.5f;
    s.fastCrestDb     = v ("fastCrest");
    s.fastRatio       = v ("fastRatio");
    s.fastAttackMs    = v ("fastAttack");
    s.fastReleaseMs   = v ("fastRelease");
    s.lookahead       = v ("fastLookahead") * 0.01f;
    s.autoGain        = v ("autoGain") > 0.5f;
    s.delta           = v ("delta") > 0.5f;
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
