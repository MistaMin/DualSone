//! The parameter table: ids, names, ranges, defaults, tapers and text, exactly as the JUCE releases
//! published them, so sessions, automation and presets made with 1.0 to 1.1.1 find the same controls.
//!
//! - String ids are the JUCE `ParameterID`s (also the AAX parameter ids, which JUCE took from them).
//! - VST3 and Audio Unit ids are JUCE's 31-bit hashes of those strings, CLAP ids its 32-bit hashes
//!   (read from the 1.1.1 bundles with `openplugin-port scan`).
//! - Ranges, skews and whole steps are JUCE's `NormalisableRange` (skew from `setSkewForCentre`, in
//!   float as JUCE computed it), and hosts see JUCE's value spaces: floats as 0..1 everywhere, choices
//!   as 0..1 in CLAP and as indices in the Audio Unit. Toggles are plain 0/1, which CLAP marks stepped, as
//!   JUCE's CLAP did.
//! - The order is the 1.0.0 order with Input (1.1.0) and Autogain, Delta (1.1.1) at the end.

use openplugin::prelude::*;
use openplugin::core::{HostSpace, Skew, Taper};

use crate::dsp::core::{Mode, Settings};

const FLOATS: HostSpace = HostSpace::CLAP.union(HostSpace::SHELLS);

const fn float(id: &'static str, name: &'static str, min: f32, max: f32, default: f32) -> ParamInfo {
    ParamInfo::new(id, name, min, max, default, Unit::None).with_normalized_in(FLOATS)
}

const fn skewed(p: ParamInfo, skew: f32) -> ParamInfo {
    p.with_taper(Taper::Skew(Skew::new(skew)))
}

const fn ids(p: ParamInfo, shells: u32, clap: u32) -> ParamInfo {
    p.with_vst3_id(shells).with_au_id(shells).with_clap_id(clap)
}

pub const DETECTOR: usize = 0;
pub const MODE: usize = 1;
pub const THRESHOLD: usize = 2;
pub const MIX: usize = 3;
pub const OUTPUT: usize = 4;
pub const SLOW_ON: usize = 5;
pub const SLOW_RATIO: usize = 6;
pub const SLOW_ATTACK: usize = 7;
pub const SLOW_RELEASE: usize = 8;
pub const SLOW_WINDOW: usize = 9;
pub const FAST_ON: usize = 10;
pub const FAST_CREST: usize = 11;
pub const FAST_RATIO: usize = 12;
pub const FAST_ATTACK: usize = 13;
pub const FAST_RELEASE: usize = 14;
pub const FAST_LOOKAHEAD: usize = 15;
pub const INPUT: usize = 16;
pub const AUTO_GAIN: usize = 17;
pub const DELTA: usize = 18;
pub const COUNT: usize = 19;

pub static PARAMS: [ParamInfo; COUNT] = [
    ids(ParamInfo::new("detector", "Detector", 0.0, 1.0, 0.0, Unit::Choice).with_choices(&["LUFS (K)", "RMS (flat)"]).with_normalized_in(HostSpace::CLAP), 1048254406, 1048254406),
    ids(ParamInfo::new("mode", "Mode", 0.0, 3.0, 0.0, Unit::Choice).with_choices(&["Parallel", "Series", "Fast-led", "Mix"]).with_normalized_in(HostSpace::CLAP), 3357091, 3357091),
    ids(float("threshold", "Threshold", -40.0, 0.0, -18.0).with_steps(41).with_text(lufs, number), 602006635, 2749490283),
    ids(float("mix", "Mix", 0.0, 100.0, 100.0).with_text(percent, number), 108124, 108124),
    ids(float("output", "Output", -24.0, 24.0, 0.0).with_steps(49).with_text(db, number), 1141971201, 3289454849),
    ids(ParamInfo::new("slowOn", "Slow On", 0.0, 1.0, 1.0, Unit::Toggle), 1248032704, 3395516352),
    ids(skewed(float("slowRatio", "Slow Ratio", 1.0, 10.0, 2.0), 0.3868528).with_steps(10).with_text(ratio, number), 760385162, 760385162),
    ids(skewed(float("slowAttack", "Slow Attack", 50.0, 5000.0, 800.0), 0.28906482).with_text(ms, ms_parse), 1627946921, 1627946921),
    ids(skewed(float("slowRelease", "Slow Release", 100.0, 10000.0, 2500.0), 0.3543584).with_text(ms, ms_parse), 692699846, 692699846),
    ids(ParamInfo::new("slowWindow", "Slow Window", 0.0, 2.0, 1.0, Unit::Choice).with_choices(&["200 ms", "400 ms", "3 s"]).with_normalized_in(HostSpace::CLAP), 99970385, 2247454033),
    ids(ParamInfo::new("fastOn", "Fast On", 0.0, 1.0, 1.0, Unit::Toggle), 865811291, 3013294939),
    ids(float("fastCrest", "Fast Crest", 0.0, 24.0, 6.0).with_steps(25).with_text(db, number), 2094695355, 4242179003),
    ids(skewed(float("fastRatio", "Fast Ratio", 1.0, 20.0, 3.0), 0.37552127).with_steps(20).with_text(ratio, number), 2108055823, 4255539471),
    ids(skewed(float("fastAttack", "Fast Attack", 0.5, 30.0, 10.0), 0.4126755).with_text(ms, ms_parse), 456064452, 2603548100),
    ids(skewed(float("fastRelease", "Fast Release", 5.0, 1000.0, 100.0), 0.2950987).with_text(ms, ms_parse), 871565323, 871565323),
    ids(float("fastLookahead", "Fast Lookahead", 0.0, 100.0, 100.0).with_text(percent, number), 1097673094, 1097673094),
    ids(float("input", "Input", -24.0, 24.0, 0.0).with_steps(49).with_text(db, number), 100358090, 100358090),
    ids(ParamInfo::new("autoGain", "Autogain", 0.0, 1.0, 0.0, Unit::Toggle), 1438330318, 1438330318),
    ids(ParamInfo::new("delta", "Delta", 0.0, 1.0, 0.0, Unit::Toggle), 95468472, 95468472),
];

/// The core's settings from the plain values, in table order.
pub fn settings(v: &[f32; COUNT]) -> Settings {
    let window = (v[SLOW_WINDOW].round() as i32).clamp(0, 2);
    Settings {
        k_weighted: v[DETECTOR] < 0.5,
        mode: Mode::from_index((v[MODE].round() as i32).clamp(0, 3)),
        mix: v[MIX] * 0.01,
        output_db: v[OUTPUT],
        input_db: v[INPUT],
        slow_on: v[SLOW_ON] > 0.5,
        threshold_db: v[THRESHOLD],
        slow_ratio: v[SLOW_RATIO],
        slow_attack_ms: v[SLOW_ATTACK],
        slow_release_ms: v[SLOW_RELEASE],
        // 0 = 200 ms, 1 = 400 ms (default, BS.1770 momentary), 2 = 3 s (short-term)
        slow_window_seconds: crate::dsp::core::SLOW_WINDOWS[window as usize],
        fast_on: v[FAST_ON] > 0.5,
        fast_crest_db: v[FAST_CREST],
        fast_ratio: v[FAST_RATIO],
        fast_attack_ms: v[FAST_ATTACK],
        fast_release_ms: v[FAST_RELEASE],
        lookahead: v[FAST_LOOKAHEAD] * 0.01,
        auto_gain: v[AUTO_GAIN] > 0.5,
        delta: v[DELTA] > 0.5,
    }
}

// ---- value text (OpenGrid display rules: at most three digits, whole steps for dB, LUFS, % and ratios,
// times in seconds from 1000 ms and in microseconds below 1 ms) ----

/// An integer has no "-0".
fn whole(v: f32) -> i64 {
    f64::from(v).round() as i64
}

pub fn three_digits(v: f64) -> String {
    let a = v.abs();
    if a >= 99.95 {
        format!("{}", v.round() as i64)
    } else if a < 9.995 {
        format!("{v:.2}")
    } else {
        format!("{v:.1}")
    }
}

fn lufs(v: f32) -> String {
    format!("{} LUFS", whole(v))
}
fn db(v: f32) -> String {
    format!("{} dB", whole(v))
}
fn percent(v: f32) -> String {
    format!("{} %", whole(v))
}
fn ratio(v: f32) -> String {
    format!("{}:1", whole(v))
}
pub fn ms(v: f32) -> String {
    let us = (f64::from(v) * 1000.0).round() as i64;
    if us < 1000 {
        format!("{us} \u{b5}s")
    } else if v < 999.5 {
        format!("{} ms", three_digits(f64::from(v)))
    } else {
        format!("{} s", three_digits(f64::from(v) * 0.001))
    }
}

/// The number a text starts with ("-12 dB" is -12, "4:1" is 4); `None` when it starts with none.
fn leading_number(t: &str) -> Option<f32> {
    let t = t.trim();
    let end = t
        .char_indices()
        .find(|&(i, c)| !(c.is_ascii_digit() || c == '.' || ((c == '-' || c == '+') && i == 0)))
        .map_or(t.len(), |(i, _)| i);
    t[..end].parse::<f32>().ok().filter(|v| v.is_finite())
}

fn number(t: &str) -> Option<f32> {
    leading_number(t)
}

/// Times: "2.5 s", "500 us" or "500 µs", plain numbers in ms.
fn ms_parse(t: &str) -> Option<f32> {
    let v = leading_number(t)?;
    let l = t.trim().to_lowercase();
    Some(if l.ends_with("us") || l.ends_with("\u{b5}s") {
        v * 0.001
    } else if l.ends_with('s') && !l.ends_with("ms") {
        v * 1000.0
    } else {
        v
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn text_follows_the_juce_build() {
        assert_eq!(PARAMS[THRESHOLD].format(-18.0), "-18 LUFS");
        assert_eq!(PARAMS[OUTPUT].format(-0.3), "0 dB");
        assert_eq!(PARAMS[SLOW_RATIO].format(2.0), "2:1");
        assert_eq!(PARAMS[SLOW_ATTACK].format(800.0), "800 ms");
        assert_eq!(PARAMS[SLOW_RELEASE].format(2500.0), "2.50 s");
        assert_eq!(PARAMS[FAST_ATTACK].format(0.5), "500 \u{b5}s");
        assert_eq!(PARAMS[FAST_ATTACK].format(10.0), "10.0 ms");
        assert_eq!(PARAMS[FAST_ATTACK].format(3.7), "3.70 ms");
        assert_eq!(PARAMS[MIX].format(80.0), "80 %");
        assert_eq!(PARAMS[SLOW_ATTACK].parse("1.2 s"), Some(1200.0));
        assert_eq!(PARAMS[FAST_ATTACK].parse("600 us"), Some(0.6));
        assert_eq!(PARAMS[SLOW_RATIO].parse("4:1"), Some(4.0));
        assert_eq!(PARAMS[THRESHOLD].parse("-24 LUFS"), Some(-24.0));
        assert_eq!(PARAMS[THRESHOLD].parse("loud"), None);
    }

    #[test]
    fn whole_step_controls_snap() {
        assert_eq!(PARAMS[THRESHOLD].clamp(-17.6), -18.0);
        assert_eq!(PARAMS[FAST_RATIO].clamp(3.4), 3.0);
        assert_eq!(PARAMS[INPUT].clamp(6.5), 7.0);
    }

    #[test]
    fn skews_put_the_centre_at_half_travel() {
        for (i, centre) in [(SLOW_RATIO, 2.5), (SLOW_ATTACK, 500.0), (SLOW_RELEASE, 1500.0), (FAST_RATIO, 4.0), (FAST_ATTACK, 6.0), (FAST_RELEASE, 100.0)] {
            let mut p = PARAMS[i].clone();
            p.steps = 0; // the centre of a whole-step range is not a step
            let t = p.to_normalized(centre);
            assert!((t - 0.5).abs() < 1e-5, "{}: {t}", p.id);
        }
    }
}
