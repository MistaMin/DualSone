//! The core's checks, ported from the JUCE build's tests/CoreTests.cpp (in git at caf0370): same signals,
//! settings and limits; the noise is this file's own generator. Two that need the core's private types (the
//! K-filter coefficients and the running means) are unit tests in src/dsp/core.rs. Not ported: the JUCE
//! host-bypass crossfade, because bypass now belongs to the SDK's shells. Long renders run only in release
//! builds (`cargo test --release`).

use dualsone::dsp::core::{DualLoudnessCore, Mode, SLOW_KNEE_DB, Settings, Trace, gain_computer};
use dualsone::dsp::meter::LevelMeter;
use dualsone::dsp::readout::ReadoutWindow;

const FS: f64 = 48000.0;
const PI: f64 = std::f64::consts::PI;
const MODES: [Mode; 4] = [Mode::Parallel, Mode::Series, Mode::FastLed, Mode::Mix];

fn secs(s: f64) -> usize {
    (s * FS) as usize
}

#[derive(Clone)]
struct Signal {
    l: Vec<f32>,
    r: Vec<f32>,
}

impl Signal {
    fn silent(n: usize) -> Self {
        Self { l: vec![0.0; n], r: vec![0.0; n] }
    }
    fn len(&self) -> usize {
        self.l.len()
    }
    fn scale(&mut self, range: std::ops::Range<usize>, k: f32) {
        for i in range {
            self.l[i] *= k;
            self.r[i] *= k;
        }
    }
}

fn sine(n: usize, freq: f64, dbfs: f64) -> Signal {
    let a = 10f64.powf(dbfs / 20.0);
    let v: Vec<f32> = (0..n).map(|i| (a * (2.0 * PI * freq * i as f64 / FS).sin()) as f32).collect();
    Signal { l: v.clone(), r: v }
}

/// Deterministic Gaussian generator (splitmix64, Box-Muller).
struct Rng(u64);

impl Rng {
    fn uniform(&mut self) -> f64 {
        self.0 = self.0.wrapping_add(0x9E37_79B9_7F4A_7C15);
        let mut z = self.0;
        z = (z ^ (z >> 30)).wrapping_mul(0xBF58_476D_1CE4_E5B9);
        z = (z ^ (z >> 27)).wrapping_mul(0x94D0_49BB_1331_11EB);
        z ^= z >> 31;
        ((z >> 11) as f64 + 0.5) / (1u64 << 53) as f64
    }
    fn gauss(&mut self) -> f64 {
        (-2.0 * self.uniform().ln()).sqrt() * (2.0 * PI * self.uniform()).cos()
    }
}

fn noise(n: usize, dbfs: f64, seed: u64) -> Signal {
    let sd = 10f64.powf(dbfs / 20.0);
    let mut rng = Rng(seed);
    let mut s = Signal::silent(n);
    for i in 0..n {
        s.l[i] = (sd * rng.gauss()) as f32;
        s.r[i] = (sd * rng.gauss()) as f32;
    }
    s
}

fn add_burst(s: &mut Signal, start: usize, len: usize, freq: f64, dbfs: f64) {
    let a = 10f64.powf(dbfs / 20.0);
    for i in start..(start + len).min(s.len()) {
        let v = (a * (2.0 * PI * freq * (i - start) as f64 / FS).sin()) as f32;
        s.l[i] += v;
        s.r[i] += v;
    }
}

/// Deterministic stereo programme: a 110 Hz tone with noise bursts every half second, at `gain`.
fn signal(seconds: f64, gain: f32) -> Signal {
    let n = (seconds * FS) as usize;
    let mut seed = 7u32;
    let mut s = Signal::silent(n);
    for t in 0..n {
        seed = seed.wrapping_mul(1664525).wrapping_add(1013904223);
        let noise = (seed >> 9) as f32 / (1u32 << 23) as f32 * 2.0 - 1.0;
        let env = if t % 24000 < 2400 { 1.0 - (t % 24000) as f32 / 2400.0 } else { 0.0 };
        let tone = (t as f32 * 2.0 * std::f32::consts::PI * 110.0 / FS as f32).sin();
        s.l[t] = gain * (0.4 * tone + 0.6 * env * noise);
        s.r[t] = gain * (0.35 * tone + 0.5 * env * noise);
    }
    s
}

/// Output and per-sample traces of one render.
struct Run {
    l: Vec<f32>,
    r: Vec<f32>,
    gs: Vec<f32>,
    gf: Vec<f32>,
    l_slow: Vec<f32>,
    tf: Vec<f32>,
    latency: usize,
}

/// Both engines off and unity everything; tests turn on what they need.
fn quiet() -> Settings {
    Settings { slow_on: false, fast_on: false, ..Settings::default() }
}

fn run_with(input: &Signal, s: Settings, block: usize, mut before_block: impl FnMut(&mut DualLoudnessCore, usize)) -> Run {
    let mut core = DualLoudnessCore::default();
    core.set_settings(&s);
    core.prepare(FS, 2);
    let n = input.len();
    let mut r = Run { l: input.l.clone(), r: input.r.clone(), gs: vec![0.0; n], gf: vec![0.0; n], l_slow: vec![0.0; n], tf: vec![0.0; n], latency: core.latency_samples() };
    let mut start = 0;
    while start < n {
        before_block(&mut core, start);
        let end = (start + block).min(n);
        let mut ch: [&mut [f32]; 2] = [&mut r.l[start..end], &mut r.r[start..end]];
        let mut t = Trace {
            slow_gain_db: Some(&mut r.gs[start..end]),
            fast_gain_db: Some(&mut r.gf[start..end]),
            slow_loudness: Some(&mut r.l_slow[start..end]),
            fast_target_db: Some(&mut r.tf[start..end]),
            ..Trace::default()
        };
        core.process(&mut ch, end - start, Some(&mut t));
        start = end;
    }
    r
}

fn run(input: &Signal, s: Settings) -> Run {
    run_with(input, s, 256, |_, _| {})
}

fn delayed_exactly(input: &Signal, r: &Run) -> bool {
    let d = r.latency;
    (d..input.len()).all(|i| r.l[i].to_bits() == input.l[i - d].to_bits() && r.r[i].to_bits() == input.r[i - d].to_bits())
}

fn mean(v: &[f32], a: usize, b: usize) -> f64 {
    v[a..b].iter().map(|&x| f64::from(x)).sum::<f64>() / (b - a) as f64
}

#[derive(Default)]
struct Dip {
    first: usize,
    last: usize,
    min_at: usize,
    depth: f32,
}

fn find_dip(g: &[f32], below: f32) -> Dip {
    let mut d = Dip::default();
    let mut found = false;
    for (i, &v) in g.iter().enumerate() {
        if v < below {
            if !found {
                d.first = i;
            }
            d.last = i;
            found = true;
        }
        if v < d.depth {
            d.depth = v;
            d.min_at = i;
        }
    }
    d
}

fn dip(g: &[f32]) -> Dip {
    find_dip(g, -0.01)
}

/// A loud 2 ms 1 kHz burst on a quiet bed: only the fast engine should react.
fn burst_settings(attack_ms: f32, release_ms: f32, lookahead: f32, k_weighted: bool) -> Settings {
    Settings { k_weighted, fast_on: true, threshold_db: -60.0, fast_crest_db: 6.0, fast_ratio: 8.0, fast_attack_ms: attack_ms, fast_release_ms: release_ms, lookahead, ..quiet() }
}

const BURST_AT: usize = 20000;
const BURST_CENTRE: f64 = BURST_AT as f64 + 47.5;

fn burst_signal() -> Signal {
    let mut s = sine(48000, 220.0, -50.0);
    add_burst(&mut s, BURST_AT, 96, 1000.0, -6.0);
    s
}

/// THD+N (dB) of the last second: least squares on [sin, cos, u sin, u cos] at `f`, so a slow amplitude trend
/// (the leveller settling) is not counted as distortion.
fn thd_n(y: &[f32], f: f64) -> f64 {
    let b = y.len();
    let a = b - FS as usize;
    let basis = |i: usize| {
        let ph = 2.0 * PI * f * i as f64 / FS;
        let u = 2.0 * (i - a) as f64 / (b - a) as f64 - 1.0;
        [ph.sin(), ph.cos(), u * ph.sin(), u * ph.cos()]
    };
    let (mut m, mut v) = ([[0.0f64; 4]; 4], [0.0f64; 4]);
    for (i, &yi) in y.iter().enumerate().skip(a) {
        let e = basis(i);
        for r in 0..4 {
            v[r] += e[r] * f64::from(yi);
            for c in 0..4 {
                m[r][c] += e[r] * e[c];
            }
        }
    }
    for c in 0..4 {
        for r in c + 1..4 {
            let (k, pivot) = (m[r][c] / m[c][c], m[c]);
            for (x, p) in m[r].iter_mut().zip(pivot).skip(c) {
                *x -= k * p;
            }
            v[r] -= k * v[c];
        }
    }
    let mut x = [0.0f64; 4];
    for r in (0..4).rev() {
        let t = v[r] - (r + 1..4).map(|q| m[r][q] * x[q]).sum::<f64>();
        x[r] = t / m[r][r];
    }
    let (mut res, mut fund) = (0.0, 0.0);
    for (i, &yi) in y.iter().enumerate().skip(a) {
        let e = basis(i);
        let fit: f64 = (0..4).map(|k| x[k] * e[k]).sum();
        res += (f64::from(yi) - fit).powi(2);
        fund += fit * fit;
    }
    10.0 * (res / fund + 1e-30).log10()
}

/// BS.1770 K-weighting at 48 kHz with the standard's published coefficients, kept apart from the core's filter
/// so loudness is checked against the standard.
#[derive(Default)]
struct KFilter {
    z: [[f64; 2]; 2],
}

impl KFilter {
    const STAGES: [[f64; 5]; 2] = [
        [1.53512485958697, -2.69169618940638, 1.19839281085285, -1.69065929318241, 0.73248077421585],
        [1.0, -2.0, 1.0, -1.99004745483398, 0.99007225036621],
    ];
    fn process(&mut self, mut x: f64) -> f64 {
        for (c, z) in Self::STAGES.iter().zip(self.z.iter_mut()) {
            let y = c[0] * x + z[0];
            z[0] = c[1] * x - c[3] * y + z[1];
            z[1] = c[2] * x - c[4] * y;
            x = y;
        }
        x
    }
}

/// BS.1770-4 integrated loudness of samples [a, b): 400 ms blocks, 75 % overlap, -70 LUFS and -10 LU gates.
fn integrated_lufs(l: &[f32], r: &[f32], a: usize, b: usize) -> f64 {
    let (mut kl, mut kr) = (KFilter::default(), KFilter::default());
    let e: Vec<f64> = (a..b)
        .map(|i| {
            let (x, y) = (kl.process(f64::from(l[i])), kr.process(f64::from(r[i])));
            x * x + y * y
        })
        .collect();
    let block = (0.4 * FS) as usize;
    let blocks: Vec<f64> = (secs(0.5)..) // skip the filters' first 0.5 s
        .step_by(block / 4)
        .take_while(|s| s + block <= e.len())
        .map(|s| e[s..s + block].iter().sum::<f64>() / block as f64)
        .collect();
    let lufs = |ms: f64| -0.691 + 10.0 * (ms + 1e-30).log10();
    let gated = |gate: f64| {
        let v: Vec<f64> = blocks.iter().copied().filter(|&m| lufs(m) > gate).collect();
        if v.is_empty() { 0.0 } else { v.iter().sum::<f64>() / v.len() as f64 }
    };
    lufs(gated(lufs(gated(-70.0)) - 10.0))
}

fn lufs_of(r: &Run, a: usize, b: usize) -> f64 {
    integrated_lufs(&r.l, &r.r, a, b)
}

fn lufs_in(s: &Signal, a: usize, b: usize) -> f64 {
    integrated_lufs(&s.l, &s.r, a, b)
}

// ---------------------------------------------------------------- the JUCE build's sound

/// Output level per 250 ms of `signal(4 s)` through the JUCE 1.1.1 core (`Source/dsp/DualLoudnessCore.h` at caf0370,
/// blocks of 512), in dB: defaults; Mix + Autogain + Input +6 at -24; RMS, Fast off, 3 s window, 4:1 at -30;
/// Series, attack 0.5 ms, lookahead 0, 20:1, crest 0, release 5 ms, mix 60 %, output -3; Fast-led Delta at -30.
const JUCE_LEVELS: [[f64; 16]; 5] = [
    [-12.678, -13.247, -13.493, -14.409, -14.333, -15.029, -14.811, -15.360, -15.037, -15.541, -15.448, -15.664, -15.633, -15.745, -15.626, -15.778],
    [-19.041, -17.081, -11.856, -11.354, -11.881, -11.281, -11.894, -11.164, -11.794, -11.064, -11.744, -10.991, -11.796, -10.883, -11.646, -10.817],
    [-14.113, -17.232, -19.511, -21.947, -22.950, -24.442, -24.804, -25.768, -25.759, -26.475, -26.309, -26.850, -26.533, -27.046, -26.672, -27.152],
    [-15.288, -15.305, -15.395, -16.008, -15.875, -16.369, -16.169, -16.555, -16.326, -16.879, -17.014, -16.903, -16.986, -16.875, -16.949, -16.852],
    [-14.222, -14.352, -13.161, -14.273, -13.171, -14.277, -13.160, -14.272, -13.136, -14.271, -13.232, -14.282, -13.102, -14.269, -13.120, -14.273],
];

#[test]
fn the_compression_matches_the_juce_build_within_a_hundredth_of_a_db() {
    let d = Settings::default();
    let cases = [
        d,
        Settings { mode: Mode::Mix, auto_gain: true, input_db: 6.0, threshold_db: -24.0, ..d },
        Settings { k_weighted: false, fast_on: false, slow_window_seconds: 3.0, slow_ratio: 4.0, threshold_db: -30.0, ..d },
        Settings { mode: Mode::Series, fast_attack_ms: 0.5, lookahead: 0.0, fast_ratio: 20.0, fast_crest_db: 0.0, fast_release_ms: 5.0, mix: 0.6, output_db: -3.0, ..d },
        Settings { mode: Mode::FastLed, delta: true, threshold_db: -30.0, ..d },
    ];
    let input = signal(4.0, 1.0);
    let seg = secs(0.25);
    for (k, (s, want)) in cases.iter().zip(JUCE_LEVELS).enumerate() {
        let r = run_with(&input, *s, 512, |_, _| {});
        for (j, w) in want.iter().enumerate() {
            let e: f64 = (j * seg..(j + 1) * seg).map(|i| 0.5 * (f64::from(r.l[i]).powi(2) + f64::from(r.r[i]).powi(2))).sum();
            let got = 10.0 * (e / seg as f64 + 1e-30).log10();
            assert!((got - w).abs() < 0.01, "case {k}, {} ms: {got:.3} dB, the JUCE build {w:.3} dB", j * 250);
        }
    }
}

// ---------------------------------------------------------------- detector

#[test]
fn ebu_3341_minus_23_dbfs_1_khz_stereo_reads_minus_23_lufs() {
    let input = sine(secs(4.0), 1000.0, -23.0);
    let momentary = *run(&input, quiet()).l_slow.last().unwrap();
    let short_term = *run(&input, Settings { slow_window_seconds: 3.0, ..quiet() }).l_slow.last().unwrap();
    assert!((momentary + 23.0).abs() < 0.1 && (short_term + 23.0).abs() < 0.1, "momentary {momentary:.3}, short-term {short_term:.3}");
}

// ---------------------------------------------------------------- audio path

#[test]
fn an_impulse_comes_out_unchanged_delayed_by_the_reported_latency() {
    let mut input = Signal::silent(4096);
    input.l[100] = 1.0;
    input.r[100] = -0.5;
    let r = run(&input, quiet());
    assert_eq!(r.latency, 1441 + 241 - 2 + 480, "30 ms attack + 5 ms window - 2 + half the 20 ms ripple hold");
    assert!(delayed_exactly(&input, &r) && (0..r.latency).all(|i| r.l[i] == 0.0 && r.r[i] == 0.0));
}

#[test]
fn latency_is_45_ms_at_every_rate() {
    for (rate, want) in [(44100.0, 1983), (48000.0, 2160), (96000.0, 4320), (192000.0, 8640)] {
        let mut c = DualLoudnessCore::default();
        c.prepare(rate, 2);
        assert_eq!(c.latency_samples(), want, "{rate} Hz");
    }
}

#[test]
fn below_threshold_every_mode_is_a_bit_exact_delayed_input() {
    let input = noise(secs(2.0), -60.0, 1);
    for mode in MODES {
        let r = run(&input, Settings { mode, threshold_db: -10.0, fast_crest_db: 24.0, ..Settings::default() });
        assert!(delayed_exactly(&input, &r), "{mode:?}");
    }
}

#[test]
fn mix_0_while_compressing_is_the_exact_delayed_dry_signal() {
    let input = noise(secs(2.0), -6.0, 1);
    let r = run(&input, Settings { threshold_db: -40.0, fast_crest_db: 0.0, mix: 0.0, ..Settings::default() });
    assert!(delayed_exactly(&input, &r));
    assert!(dip(&r.gs).depth < -3.0, "it was compressing: {}", dip(&r.gs).depth);
}

#[test]
fn output_does_not_depend_on_the_block_size() {
    let mut input = noise(secs(3.0), -12.0, 1);
    add_burst(&mut input, 70000, 500, 2000.0, -1.0);
    let busy = Settings { threshold_db: -35.0, mode: Mode::Mix, auto_gain: true, input_db: 6.0, ..Settings::default() };
    for s in [Settings::default(), busy] {
        let a = run_with(&input, s, 64, |_, _| {});
        for block in [1024, 333] {
            let b = run_with(&input, s, block, |_, _| {});
            assert!(a.l == b.l && a.r == b.r, "block {block}");
        }
    }
}

#[test]
fn a_render_after_reset_is_bit_identical_to_a_fresh_cores() {
    let mut input = noise(secs(3.0), -20.0, 1);
    for i in 0..input.len() {
        if i % 12000 < 800 {
            input.scale(i..i + 1, 3.0);
        }
    }
    let s = Settings { threshold_db: -30.0, fast_crest_db: 3.0, ..Settings::default() };
    let render = |warm: usize| {
        let mut core = DualLoudnessCore::default();
        core.set_settings(&s);
        core.prepare(FS, 2);
        let (mut wl, mut wr) = (vec![0.1f32; warm], vec![0.1f32; warm]);
        core.process(&mut [&mut wl[..], &mut wr[..]], warm, None);
        core.reset();
        let (mut l, mut r) = (input.l.clone(), input.r.clone());
        let n = l.len();
        core.process(&mut [&mut l[..], &mut r[..]], n, None);
        l
    };
    // 4813: not a multiple of the 32-sample reference schedule
    assert!(render(0) == render(4813));
}

// ---------------------------------------------------------------- fast engine envelope

#[test]
fn the_fast_envelope_is_time_symmetric_and_centred_on_the_delayed_burst() {
    let r = run(&burst_signal(), burst_settings(10.0, 0.0, 1.0, false));
    let d = dip(&r.gf);
    let asym = (0..=(d.last - d.first) / 2).map(|k| (r.gf[d.first + k] - r.gf[d.last - k]).abs()).fold(0.0f32, f32::max);
    assert!(asym < 0.01, "max asymmetry {asym:.4} dB, depth {:.1} dB", d.depth);
    let centre = 0.5 * (d.first + d.last) as f64;
    assert!((centre - (BURST_CENTRE + r.latency as f64)).abs() <= 1.0, "dip centre {centre}, delayed burst centre {}", BURST_CENTRE + r.latency as f64);
}

/// Never late: with full lookahead, every audio sample inside a detection window plays with at least that
/// window's gain reduction (detection k covers audio k - W + 1 .. k).
#[test]
fn full_lookahead_every_sample_of_a_loud_window_gets_its_reduction_in_time() {
    let w = 241; // the 5 ms window, odd
    let burst = burst_signal();
    let mut worst = f32::MIN;
    for mode in MODES {
        for release in [0.0, 100.0] {
            for attack in [0.5, 10.0, 30.0] {
                let r = run(&burst, Settings { mode, ..burst_settings(attack, release, 1.0, false) });
                for k in w..r.gf.len() - r.latency {
                    if r.tf[k] > -1e-3 {
                        continue;
                    }
                    for m in k + 1 - w..=k {
                        worst = worst.max(r.gf[m + r.latency] - r.tf[k]);
                    }
                }
            }
        }
    }
    assert!(worst <= 1e-4, "worst gain above target {worst:e} dB");
}

#[test]
fn fast_attack_sets_the_ramp_time_and_not_the_latency() {
    let ramp_of = |attack: f32| {
        let r = run(&burst_signal(), burst_settings(attack, 0.0, 1.0, false));
        let d = dip(&r.gf);
        let mut full = d.first;
        while r.gf[full] > d.depth + 0.01 {
            full += 1;
        }
        ((full - d.first) as f64 / FS * 1000.0, r.latency)
    };
    // the ramp is the attack plus the detector's own rise: compare the difference, within 10 % of 18 ms
    let (a, b) = (ramp_of(2.0), ramp_of(20.0));
    assert!(((b.0 - a.0) - 18.0).abs() < 1.8 && a.1 == b.1, "ramp {:.2} ms at 2 ms, {:.2} ms at 20 ms", a.0, b.0);
}

#[test]
fn lookahead_0_lets_the_transient_through_before_the_gain_falls() {
    let burst = burst_signal();
    let a = run(&burst, burst_settings(10.0, 0.0, 1.0, false));
    let b = run(&burst, burst_settings(10.0, 0.0, 0.0, false));
    let shift = dip(&b.gf).first as f64 - dip(&a.gf).first as f64;
    let h = (481 + 241 - 2 + 480) as f64; // a 10 ms ramp + the window - 2 + half the ripple hold
    let at_onset = b.gf[BURST_AT + b.latency];
    assert!((shift - h).abs() <= 1.0 && at_onset > -0.05, "shift {shift} (expected {h}), gain at the onset {at_onset:.3} dB");
}

#[test]
fn fast_release_sets_the_recovery_time() {
    let recovery = |release: f32| {
        let r = run(&burst_signal(), burst_settings(2.0, release, 1.0, false));
        let d = dip(&r.gf);
        let mut i = d.min_at;
        while i < r.gf.len() && r.gf[i] < d.depth * 0.1 {
            i += 1;
        }
        (i - d.min_at) as f64 / FS * 1000.0
    };
    let (a, b) = (recovery(20.0), recovery(200.0));
    assert!(b > 5.0 * a, "90 % recovery {a:.1} ms at 20 ms, {b:.1} ms at 200 ms");
}

fn largest_step(g: &[f32]) -> f64 {
    g.windows(2).map(|w| f64::from((w[1] - w[0]).abs())).fold(0.0, f64::max)
}

#[test]
fn attack_and_lookahead_automation_does_not_jump_the_gain() {
    let mut input = noise(secs(2.0), -10.0, 1);
    for k in 0..40 {
        add_burst(&mut input, 2000 + k * 2300, 200, 1500.0, -1.0);
    }
    let s = burst_settings(2.0, 50.0, 1.0, false);
    let r = run_with(&input, s, 256, |core, start| {
        // flip every block, the worst case
        let attack = if (start / 256) % 2 == 0 { 2.0 } else { 30.0 };
        let lookahead = if (start / 512) % 2 == 0 { 1.0 } else { 0.0 };
        core.set_settings(&Settings { fast_attack_ms: attack, lookahead, ..s });
    });
    let (moved, steady) = (largest_step(&r.gf), largest_step(&run(&input, s).gf));
    assert!(moved < 2.0 * steady + 0.05, "max step {moved:.3} dB/sample (static settings {steady:.3})");
}

// ---------------------------------------------------------------- slow engine

/// Quiet noise that rises 30 dB at 2 s; the time from there to half the final slow reduction, in ms, and that reduction.
fn slow_step(s: Settings) -> (f64, f32) {
    let mut input = noise(secs(12.0), -40.0, 1);
    let n = input.len();
    input.scale(secs(2.0)..n, 30.0);
    let r = run(&input, s);
    let last = *r.gs.last().unwrap();
    let mut i = secs(2.0);
    while r.gs[i] > 0.5 * last {
        i += 1;
    }
    ((i - secs(2.0)) as f64 / FS * 1000.0, last)
}

#[test]
fn the_200_ms_window_reacts_before_400_ms_and_400_ms_before_3_s() {
    let reach = |window: f32| slow_step(Settings { slow_on: true, threshold_db: -30.0, slow_attack_ms: 50.0, slow_window_seconds: window, ..quiet() }).0;
    let (w200, w400, w3) = (reach(0.2), reach(0.4), reach(3.0));
    assert!(w200 < w400 - 10.0 && w400 < w3 - 50.0, "50 % of the reduction after {w200:.0} / {w400:.0} / {w3:.0} ms");
}

#[test]
fn switching_the_slow_window_400_ms_to_3_s_mid_stream_keeps_a_steady_loudness() {
    let input = noise(secs(12.0), -30.0, 1);
    let mut s = Settings { slow_window_seconds: 0.4, ..quiet() };
    let r = run_with(&input, s, 256, |core, start| {
        if start >= secs(8.0) && s.slow_window_seconds < 3.0 {
            s.slow_window_seconds = 3.0;
            core.set_settings(&s);
        }
    });
    let before = r.l_slow[secs(8.0) - 1];
    let worst = r.l_slow[secs(8.0)..].iter().map(|v| (v - before).abs()).fold(0.0f32, f32::max);
    assert!(worst < 1.0, "largest move {worst:.2} LU");
}

#[test]
fn slow_attack_sets_how_fast_the_leveller_pulls_down() {
    let half = |attack: f32| slow_step(Settings { slow_on: true, threshold_db: -30.0, slow_attack_ms: attack, ..quiet() });
    let (a, b) = (half(100.0), half(2000.0));
    assert!(b.0 > 3.0 * a.0 && a.1 < -3.0, "50 % at {:.0} ms (100 ms), {:.0} ms (2 s); reduction {:.1} dB", a.0, b.0, a.1);
}

#[test]
fn the_leveller_holds_through_a_pause_then_releases() {
    let mut input = noise(secs(16.0), -6.0, 1);
    let n = input.len();
    input.scale(secs(6.0)..secs(10.0), 0.0);
    input.scale(secs(10.0)..n, 0.1);
    let r = run(&input, Settings { slow_on: true, threshold_db: -30.0, slow_release_ms: 500.0, ..quiet() });
    let (before, in_pause, after) = (r.gs[secs(6.0) - 1], r.gs[secs(10.0) - 1], *r.gs.last().unwrap());
    assert!((in_pause - before).abs() < 0.1 && after > before + 5.0, "{before:.2} before, {in_pause:.2} end of the pause, {after:.2} after");
}

// ---------------------------------------------------------------- engine independence

#[test]
#[cfg_attr(debug_assertions, ignore = "long render: runs in cargo test --release")]
fn a_level_step_moves_only_the_slow_engine() {
    let mut input = noise(secs(16.0), -24.0, 1);
    let n = input.len();
    input.scale(secs(8.0)..n, 2.0);
    let r = run(&input, Settings { threshold_db: -30.0, fast_crest_db: 6.0, ..Settings::default() });
    let slow = mean(&r.gs, secs(14.0), secs(16.0)) - mean(&r.gs, secs(6.0), secs(8.0));
    let fast = mean(&r.gf, secs(14.0), secs(16.0)) - mean(&r.gf, secs(6.0), secs(8.0));
    assert!(slow.abs() > 2.0 && fast.abs() < 0.25, "slow {slow:.2} dB, fast {fast:.2} dB");
}

#[test]
fn more_crest_at_equal_loudness_moves_only_the_fast_engine() {
    let steady = sine(secs(8.0), 1000.0, -20.0);
    let mut clicks = Signal::silent(secs(8.0));
    for i in (0..clicks.len()).step_by(4800) {
        add_burst(&mut clicks, i, 48, 1000.0, 0.0);
    }
    // match the loudness through the detector itself
    let gain_up = 10f32.powf((*run(&steady, quiet()).l_slow.last().unwrap() - *run(&clicks, quiet()).l_slow.last().unwrap()) / 20.0);
    let n = clicks.len();
    clicks.scale(0..n, gain_up);
    let t = Settings { threshold_db: -30.0, fast_crest_db: 6.0, ..Settings::default() };
    let (a, b) = (run(&steady, t), run(&clicks, t));
    let slow_diff = mean(&b.gs, secs(4.0), secs(8.0)) - mean(&a.gs, secs(4.0), secs(8.0));
    let (fast_a, fast_b) = (dip(&a.gf[secs(2.0)..]).depth, dip(&b.gf[secs(2.0)..]).depth);
    assert!(slow_diff.abs() < 1.0 && fast_b < -3.0 && fast_a > -0.5, "slow diff {slow_diff:.2} dB, fast steady {fast_a:.2} / clicks {fast_b:.2} dB");
}

/// The K-filter only shifts detection by its group delay; measured at half depth, because its high-pass rings
/// after the burst's hard edges and stretches the faint tail of the dip without moving the gain.
#[test]
fn the_k_weighted_detector_keeps_the_envelope_within_half_a_ms_of_the_burst() {
    let r = run(&burst_signal(), burst_settings(10.0, 0.0, 1.0, true));
    let d = dip(&r.gf);
    let half = find_dip(&r.gf, 0.5 * d.depth);
    let offset = (0.5 * (half.first + half.last) as f64 - (BURST_CENTRE + r.latency as f64)) / FS * 1000.0;
    assert!(offset.abs() < 0.5 && d.depth < -3.0, "offset {offset:.3} ms, depth {:.1} dB", d.depth);
}

#[test]
fn the_entry_after_silence_is_not_over_compressed_by_the_fast_engine() {
    let mut input = Signal::silent(secs(3.0));
    let tone = sine(secs(2.0), 440.0, -14.0);
    input.l[secs(1.0)..].copy_from_slice(&tone.l);
    input.r[secs(1.0)..].copy_from_slice(&tone.r);
    let worst = dip(&run(&input, Settings { slow_on: false, ..Settings::default() }).gf).depth;
    assert!(worst > -1.0, "worst fast reduction {worst:.2} dB");
}

#[test]
fn transients_under_the_threshold_are_not_compressed_however_quiet_the_passage() {
    let mut input = noise(secs(3.0), -60.0, 1);
    add_burst(&mut input, secs(2.0), 240, 1000.0, -30.0);
    let s = Settings { slow_on: false, ..Settings::default() };
    let above = dip(&run(&input, s).gf).depth;
    let below = dip(&run(&input, Settings { threshold_db: -50.0, ..s }).gf).depth;
    assert!(above > -0.5 && below < -6.0, "fast reduction {above:.2} dB (threshold -18), {below:.2} dB (threshold -50)");
}

/// A hit's fast reduction does not depend on how long the gap before it was (up to the 2 s reference hold).
#[test]
fn sparse_hits_are_not_squashed_harder_than_dense_ones() {
    let hits = |every: f64| {
        let mut input = noise(secs(12.0), -40.0, 1);
        let mut t = 1.0;
        while t < 12.0 {
            add_burst(&mut input, secs(t), 480, 80.0, -3.0);
            t += every;
        }
        dip(&run(&input, Settings { slow_on: false, threshold_db: -40.0, ..Settings::default() }).gf[secs(6.0)..]).depth
    };
    let (dense, sparse) = (hits(0.4), hits(1.5));
    assert!((sparse - dense).abs() < 1.5, "every 0.4 s {dense:.2} dB, every 1.5 s {sparse:.2} dB");
}

// ---------------------------------------------------------------- modes

/// Mean slow and fast reduction from 8 s to the end.
fn engine_work(input: &Signal, s: Settings) -> (f64, f64) {
    let r = run(input, s);
    (mean(&r.gs, secs(8.0), input.len()), mean(&r.gf, secs(8.0), input.len()))
}

#[test]
#[cfg_attr(debug_assertions, ignore = "long render: runs in cargo test --release")]
fn series_the_slow_engine_depends_on_the_fast_engines_work() {
    let mut input = noise(secs(12.0), -24.0, 1);
    for t in (0..input.len()).step_by(4800) {
        add_burst(&mut input, t, 960, 120.0, -2.0);
    }
    let at = |mode, fast_on| engine_work(&input, Settings { mode, fast_on, threshold_db: -30.0, fast_crest_db: 2.0, fast_ratio: 6.0, ..Settings::default() });
    let (par, ser) = (at(Mode::Parallel, true), at(Mode::Series, true));
    let (par_off, ser_off) = (at(Mode::Parallel, false), at(Mode::Series, false));
    assert!(
        ser.0 > par.0 + 0.5 && (ser.1 - par.1).abs() < 0.01 && (ser_off.0 - par_off.0).abs() < 0.1,
        "slow parallel {:.2}, series {:.2} dB; fast off {:.2} vs {:.2} dB",
        par.0,
        ser.0,
        par_off.0,
        ser_off.0
    );
}

#[test]
#[cfg_attr(debug_assertions, ignore = "long render: runs in cargo test --release")]
fn fast_led_gives_the_fast_engine_most_of_the_work_and_mix_sits_between() {
    let input = noise(secs(12.0), -12.0, 1);
    let at = |mode| engine_work(&input, Settings { mode, threshold_db: -30.0, ..Settings::default() });
    let (par, led, mix) = (at(Mode::Parallel), at(Mode::FastLed), at(Mode::Mix));
    let (share_led, share_par) = (led.1 / (led.0 + led.1), par.1 / (par.0 + par.1));
    assert!(share_led > 0.5 && share_par < 0.05, "fast share parallel {:.0} %, fast-led {:.0} %", 100.0 * share_par, 100.0 * share_led);
    let between = |v: f64, a: f64, b: f64| v > a.min(b) && v < a.max(b);
    assert!(between(mix.0, par.0, led.0) && between(mix.1, par.1, led.1), "slow {:.2} < {:.2} < {:.2} dB", led.0, mix.0, par.0);
}

fn largest_total_step(r: &Run) -> f64 {
    (1..r.l.len()).map(|i| f64::from(((r.gs[i] + r.gf[i]) - (r.gs[i - 1] + r.gf[i - 1])).abs())).fold(0.0, f64::max)
}

#[test]
#[cfg_attr(debug_assertions, ignore = "long render: runs in cargo test --release")]
fn switching_modes_while_compressing_does_not_jump_the_gain() {
    let mut input = noise(secs(6.0), -12.0, 1);
    for t in (0..input.len()).step_by(3000) {
        add_burst(&mut input, t, 300, 900.0, -1.0);
    }
    let s = Settings { threshold_db: -30.0, ..Settings::default() };
    let still = MODES.iter().map(|&mode| largest_total_step(&run(&input, Settings { mode, ..s }))).fold(0.0, f64::max);
    let r = run_with(&input, s, 256, |core, start| core.set_settings(&Settings { mode: MODES[(start / 2048) % 4], ..s })); // a new mode every 43 ms
    let moved = largest_total_step(&r);
    assert!(moved < 1.5 * still + 0.01, "max step {moved:.3} dB/sample (static modes {still:.3})");
}

// ---------------------------------------------------------------- artifacts: any signal

/// A steady tone under 5-18 dB of reduction comes out undistorted: every mode, both detectors, the fastest and the
/// default attack and release, 20 Hz to 15 kHz (the ripple hold keeps bass notes clean).
#[test]
#[cfg_attr(debug_assertions, ignore = "long render: runs in cargo test --release")]
fn steady_tones_under_compression_are_not_distorted() {
    let mut worst = (f64::MIN, String::new());
    for mode in MODES {
        for k_weighted in [true, false] {
            for attack in [0.5f32, 10.0] {
                for f in [20.0, 30.0, 50.0, 100.0, 1000.0, 5000.0, 15000.0] {
                    let input = sine(secs(12.0), f, -6.0); // the leveller has settled for the last second
                    let s = Settings {
                        mode,
                        k_weighted,
                        threshold_db: -30.0,
                        fast_crest_db: if matches!(mode, Mode::Parallel | Mode::Series) { 0.0 } else { 6.0 },
                        fast_ratio: 4.0,
                        fast_attack_ms: attack,
                        fast_release_ms: if attack < 1.0 { 5.0 } else { 100.0 },
                        ..Settings::default()
                    };
                    let d = thd_n(&run(&input, s).l, f);
                    if d > worst.0 {
                        worst = (d, format!("{f} Hz, attack {attack} ms, {mode:?}, K {k_weighted}"));
                    }
                }
            }
        }
    }
    assert!(worst.0 < -100.0, "worst THD+N {:.1} dB ({})", worst.0, worst.1);
}

/// A hit during a release joins it smoothly: with a 100 ms release the gain's content above 200 Hz is no higher
/// than with 20 ms (where the gain has recovered before the next hit). Without the join it was 15 dB higher.
#[test]
#[cfg_attr(debug_assertions, ignore = "long render: runs in cargo test --release")]
fn a_hit_during_a_release_joins_it_smoothly() {
    let hf_share = |g_db: &[f32]| {
        // energy above 200 Hz of the linear gain: subtract a 200 Hz Blackman-windowed sinc low-pass (2001 taps)
        let (taps, half) = (2001usize, 1000usize);
        let mut h: Vec<f64> = (0..taps)
            .map(|i| {
                let x = i as f64 - half as f64;
                let w = 0.42 - 0.5 * (2.0 * PI * i as f64 / (taps - 1) as f64).cos() + 0.08 * (4.0 * PI * i as f64 / (taps - 1) as f64).cos();
                w * if x == 0.0 { 2.0 * 200.0 / FS } else { (2.0 * PI * 200.0 / FS * x).sin() / (PI * x) }
            })
            .collect();
        let sum: f64 = h.iter().sum();
        h.iter_mut().for_each(|v| *v /= sum);
        let g: Vec<f64> = g_db.iter().map(|&d| 10f64.powf(f64::from(d) / 20.0)).collect();
        let (mut high, mut total) = (0.0, 0.0);
        for n in secs(2.0)..secs(4.0) {
            let lp: f64 = h.iter().zip(&g[n - half..n + half + 1]).map(|(a, b)| a * b).sum();
            high += (g[n] - lp).powi(2);
            total += g[n] * g[n];
        }
        10.0 * (high / total).log10()
    };
    let mut input = Signal::silent(secs(5.0));
    for i in 0..input.len() {
        let ph = (i % 12000) as f64;
        let env = 0.1 + if ph < 1440.0 { 0.694 * 0.5 * (1.0 - (2.0 * PI * ph / 1440.0).cos()) } else { 0.0 };
        let v = (env * (2.0 * PI * 1000.0 * i as f64 / FS).sin()) as f32;
        input.l[i] = v;
        input.r[i] = v;
    }
    let with_release = |release| {
        let s = Settings { mode: Mode::FastLed, slow_on: false, threshold_db: -30.0, fast_crest_db: 0.0, fast_ratio: 6.0, fast_attack_ms: 2.0, fast_release_ms: release, ..Settings::default() };
        hf_share(&run(&input, s).gf)
    };
    let (short, long) = (with_release(20.0), with_release(100.0));
    assert!(long < short + 3.0, "gain energy above 200 Hz: release 20 ms {short:.1} dB, 100 ms {long:.1} dB");
}

/// Long time constants at high rates: the leveller reaches its target (recursive state in double; with float
/// state it stalled 0.4-0.9 dB short at 192 kHz).
#[test]
#[cfg_attr(debug_assertions, ignore = "long render: runs in cargo test --release")]
fn at_192_khz_with_2_s_attack_and_4_s_release_the_leveller_reaches_its_target() {
    let rate = 192000.0;
    let s = Settings { fast_on: false, threshold_db: -40.0, slow_ratio: 4.0, slow_attack_ms: 2000.0, slow_release_ms: 4000.0, slow_window_seconds: 3.0, ..Settings::default() };
    let mut worst = 0.0f64;
    for loud_first in [false, true] {
        let n = (rate * 36.0) as usize;
        let mut rng = Rng(1);
        let (mut l, mut r) = (vec![0.0f32; n], vec![0.0f32; n]);
        for i in 0..n {
            let k = if loud_first && i < (rate * 4.0) as usize { 4.0 } else { 1.0 }; // loud first, then release
            l[i] = (0.1 * rng.gauss() * k) as f32;
            r[i] = (0.1 * rng.gauss() * k) as f32;
        }
        let (mut gs, mut ls) = (vec![0.0f32; n], vec![0.0f32; n]);
        let mut core = DualLoudnessCore::default();
        core.set_settings(&s);
        core.prepare(rate, 2);
        for st in (0..n).step_by(512) {
            let e = (st + 512).min(n);
            let mut t = Trace { slow_gain_db: Some(&mut gs[st..e]), slow_loudness: Some(&mut ls[st..e]), ..Trace::default() };
            core.process(&mut [&mut l[st..e], &mut r[st..e]], e - st, Some(&mut t));
        }
        let e: f64 = (n - rate as usize..n).map(|i| f64::from(gs[i] - gain_computer(ls[i], s.threshold_db, s.slow_ratio, SLOW_KNEE_DB))).sum();
        worst = worst.max((e / rate).abs());
    }
    assert!(worst < 0.03, "worst error {worst:.3} dB");
}

#[test]
fn a_nan_or_inf_sample_does_not_poison_the_compressor() {
    let clean = noise(secs(4.0), -12.0, 1);
    let mut input = clean.clone();
    input.l[48000] = f32::NAN;
    input.r[48001] = f32::INFINITY;
    let s = Settings { threshold_db: -30.0, ..Settings::default() };
    let (r, reference) = (run(&input, s), run(&clean, s));
    let finite = (48002 + r.latency..r.l.len()).all(|i| r.l[i].is_finite() && r.r[i].is_finite() && r.gs[i].is_finite() && r.gf[i].is_finite());
    let gr_diff = (mean(&r.gs, secs(3.0), r.gs.len()) - mean(&reference.gs, secs(3.0), reference.gs.len())).abs();
    assert!(finite && gr_diff < 0.5, "slow reduction differs from a clean run by {gr_diff:.2} dB");
}

#[test]
fn the_stereo_link_is_symmetric_under_a_channel_swap() {
    let mut input = noise(secs(2.0), -40.0, 1);
    for i in 30000..30200 {
        input.l[i] += 0.8 * (2.0 * PI * 1000.0 * i as f64 / FS).sin() as f32;
    }
    let swapped = Signal { l: input.r.clone(), r: input.l.clone() };
    let s = Settings::default();
    let (a, b) = (run(&input, s), run(&swapped, s));
    assert!(a.gf == b.gf && a.gs == b.gs && a.l == b.r && a.r == b.l);
}

// ---------------------------------------------------------------- meter ballistics (ArcVu VU, IEC 60268-17)

struct MeterTrace {
    vu: Vec<f64>,
    peak: Vec<f64>,
    value: Vec<f64>,
}

/// Left channel `x`, right silent, read after every sample.
fn meter(rate: f64, x: impl Fn(usize) -> f64, seconds: f64) -> MeterTrace {
    let mut m = LevelMeter::default();
    m.prepare(rate);
    let n = (seconds * rate) as usize;
    let mut t = MeterTrace { vu: Vec::with_capacity(n), peak: Vec::with_capacity(n), value: Vec::with_capacity(n) };
    for i in 0..n {
        m.process(&[&[x(i) as f32], &[0.0]], 1);
        t.vu.push(10f64.powf(f64::from(m.vu_db(0)) / 20.0));
        t.peak.push(f64::from(m.peak_db(0)));
        t.value.push(f64::from(m.value_db(0)));
    }
    t
}

const AMP: f64 = 0.501_187_233_627_272_2; // -6 dBFS

#[test]
fn vu_calibration_a_sine_reads_its_rms_at_every_frequency_and_rate() {
    let rms = AMP / 2f64.sqrt();
    let mut worst = 0.0f64;
    for rate in [44100.0, 48000.0, 96000.0] {
        for f in [100.0, 1000.0, 10000.0] {
            let t = meter(rate, |i| AMP * (2.0 * PI * f * i as f64 / rate).sin(), 3.0);
            let a = (2.0 * rate) as usize;
            let m = t.vu[a..].iter().sum::<f64>() / (t.vu.len() - a) as f64;
            worst = worst.max((20.0 * (m / rms).log10()).abs());
        }
    }
    assert!(worst < 0.2, "worst error {worst:.3} dB");
}

/// (rise to 99 % in ms, overshoot in %, fall to 1 % in ms) of a 2 s 1 kHz step.
fn step_times(rate: f64) -> (f64, f64, f64) {
    let on = 2.0;
    let t = meter(rate, |i| if (i as f64) < on * rate { AMP * (2.0 * PI * 1000.0 * i as f64 / rate).sin() } else { 0.0 }, 4.0);
    let (a, b) = ((1.5 * rate) as usize, (on * rate) as usize);
    let fin = t.vu[a..b].iter().sum::<f64>() / (b - a) as f64;
    let i99 = t.vu.iter().position(|&v| v >= 0.99 * fin).unwrap_or(t.vu.len());
    let mx = t.vu[..b].iter().copied().fold(0.0, f64::max);
    let j = b + t.vu[b..].iter().position(|&v| v <= 0.01 * fin).unwrap_or(t.vu.len() - b);
    (1000.0 * i99 as f64 / rate, 100.0 * (mx / fin - 1.0), 1000.0 * (j as f64 / rate - on))
}

#[test]
fn vu_rise_overshoot_and_fall_follow_the_instrument_at_any_rate() {
    let (rise, over, fall) = step_times(48000.0);
    assert!(rise > 270.0 && rise < 330.0, "rise to 99 %: {rise:.1} ms (300 ms +/- 10 %)");
    assert!((0.5..=1.5).contains(&over), "overshoot {over:.2} % (the instrument's 1-1.5 %, ArcVu about 1 %)");
    assert!(fall > 270.0 && fall < 330.0, "fall to 1 %: {fall:.1} ms (300 ms +/- 10 %)");
    let (rise2, over2, fall2) = step_times(96000.0);
    assert!((rise - rise2).abs() < 1.0 && (fall - fall2).abs() < 1.0 && (over - over2).abs() < 0.05, "48 kHz {rise:.1} / {fall:.1} ms, 96 kHz {rise2:.1} / {fall2:.1} ms");
}

#[test]
fn peak_lamp_and_peak_number_hold_then_fall_and_read_over_full_scale() {
    let rate = 48000.0;
    let t = meter(rate, |i| if i == 4800 { 0.5 } else if i == 9600 { 2.0 } else { 0.0 }, 12.0);
    let at = |v: &[f64], sec: f64| v[(sec * rate) as usize];
    let (held, fallen) = (at(&t.peak, 0.2 + 2.95), at(&t.peak, 0.2 + 3.0 + 1.6));
    assert!((held - 6.0206).abs() < 0.01 && (fallen - (6.0206 - 8.6859)).abs() < 0.1, "lamp held {held:.2} dB, 1.6 s after the hold {fallen:.2} dB");
    let (kept, dropped) = (at(&t.value, 0.2 + 4.95), at(&t.value, 0.2 + 5.05));
    assert!((kept - 6.0206).abs() < 0.01 && dropped < -150.0, "PEAK {kept:.2} dB at 4.95 s, {dropped:.1} dB at 5.05 s");
    let over = at(&t.peak, 0.21);
    assert!(over > 6.0 && over.is_finite(), "+6 dBFS reads {over:.2} dB");
}

#[test]
fn silence_reads_the_floor_and_channels_are_metered_apart() {
    let mut m = LevelMeter::default();
    m.prepare(48000.0);
    let l: Vec<f32> = (0..48000).map(|i| (AMP * (2.0 * PI * 1000.0 * i as f64 / 48000.0).sin()) as f32).collect();
    m.process(&[&l, &vec![0.0; 48000]], 48000);
    assert!(m.vu_db(1) <= -150.0 && m.peak_db(1) <= -150.0 && m.vu_db(1).is_finite() && m.vu_db(0) > -10.0, "L {:.1} dB, R {:.0} dB", m.vu_db(0), m.vu_db(1));
}

// ---------------------------------------------------------------- autogain and delta

/// Noise with 4 s loud and quiet sections.
fn programme(seconds: f64) -> Signal {
    let mut s = noise(secs(seconds), -12.0, 7);
    for i in 0..s.len() {
        if (i / secs(4.0)) % 2 == 1 {
            s.scale(i..i + 1, 0.3);
        }
    }
    s
}

fn compressing(mode: Mode) -> Settings {
    Settings { mode, threshold_db: -30.0, slow_ratio: 4.0, fast_crest_db: 3.0, ..Settings::default() }
}

#[test]
#[cfg_attr(debug_assertions, ignore = "long render: runs in cargo test --release")]
fn autogain_makes_steady_compressed_output_as_loud_as_the_input_in_every_mode() {
    let steady = noise(secs(20.0), -12.0, 7);
    let (from, to) = (secs(6.0), steady.len());
    let (mut worst_lu, mut worst_off) = (0.0f64, 0.0f64);
    for mode in MODES {
        let s = compressing(mode);
        let off = run(&steady, s);
        let on = run(&steady, Settings { auto_gain: true, ..s });
        let lat = on.latency;
        let lin = lufs_in(&steady, from - lat, to - lat);
        worst_lu = worst_lu.max((lufs_of(&on, from, to) - lin).abs());
        worst_off = worst_off.max(lin - lufs_of(&off, from, to));
    }
    assert!(worst_lu < 0.5 && worst_off > 10.0, "within {worst_lu:.2} LU (without autogain up to {worst_off:.1} dB quieter)");
}

#[test]
#[cfg_attr(debug_assertions, ignore = "long render: runs in cargo test --release")]
fn autogain_keeps_the_levellers_contrast_and_matches_integrated_loudness() {
    let input = programme(32.0);
    let (from, to) = (secs(8.0), input.len());
    let (mut worst_contrast, mut worst_lu) = (0.0f64, 0.0f64);
    for mode in MODES {
        let s = compressing(mode);
        let off = run(&input, s);
        let on = run(&input, Settings { auto_gain: true, ..s });
        let lat = on.latency;
        // sections 16-20 s (loud) and 20-24 s (quiet), skipping each one's first second
        let contrast = |r: &Run| lufs_of(r, secs(17.0) + lat, secs(20.0) + lat) - lufs_of(r, secs(21.0) + lat, secs(24.0) + lat);
        worst_contrast = worst_contrast.max((contrast(&on) - contrast(&off)).abs());
        worst_lu = worst_lu.max((lufs_of(&on, from, to) - lufs_in(&input, from - lat, to - lat)).abs());
    }
    assert!(worst_contrast < 1.0 && worst_lu < 1.0, "contrast moved {worst_contrast:.2} dB, integrated within {worst_lu:.2} LU");
}

#[test]
#[cfg_attr(debug_assertions, ignore = "long render: runs in cargo test --release")]
fn autogain_with_input_plus_12_matches_the_loudness_before_input() {
    let input = programme(32.0);
    let (from, to) = (secs(8.0), input.len());
    let r = run(&input, Settings { auto_gain: true, input_db: 12.0, ..compressing(Mode::Parallel) });
    let d = lufs_of(&r, from, to) - lufs_in(&input, from - r.latency, to - r.latency);
    assert!(d.abs() < 0.5, "{d:.2} LU");
}

#[test]
fn autogain_on_with_nothing_compressed_is_still_bit_exact() {
    let input = noise(secs(3.0), -20.0, 3);
    assert!(delayed_exactly(&input, &run(&input, Settings { auto_gain: true, ..quiet() })));
}

#[test]
#[cfg_attr(debug_assertions, ignore = "long render: runs in cargo test --release")]
fn autogain_holds_through_a_5_s_pause() {
    let mut input = noise(secs(20.0), -12.0, 9);
    input.scale(secs(10.0)..secs(15.0), 0.0);
    let mut ag = Vec::new();
    let _ = run_with(&input, Settings { auto_gain: true, ..compressing(Mode::Parallel) }, 480, |core, _| ag.push(core.meter_auto_gain_db));
    // `ag[k]` is the reading after block k - 1
    let at = |t: f64| ag[(t * FS / 480.0) as usize + 1];
    let (before, in_gap, after) = (at(9.9), at(14.9), at(16.0));
    assert!(before > 3.0 && (in_gap - before).abs() < 0.1 && (after - before).abs() < 0.5, "{before:.2} dB before, {in_gap:.2} in the gap, {after:.2} after");
}

/// A threshold move is followed within seconds although the average otherwise spans 10 s: 6 s after it (the
/// leveller still letting go) the make-up is within 1 dB of the reduction applied then.
#[test]
#[cfg_attr(debug_assertions, ignore = "long render: runs in cargo test --release")]
fn autogain_follows_a_threshold_change_within_seconds() {
    let input = noise(secs(30.0), -12.0, 11);
    let s = Settings { auto_gain: true, ..compressing(Mode::Parallel) };
    let (mut before, mut after) = (0.0f32, 0.0f32);
    let r = run_with(&input, s, 480, |core, start| {
        if start == secs(20.0) {
            before = core.meter_auto_gain_db;
            core.set_settings(&Settings { threshold_db: -20.0, ..s });
        }
        if start == secs(26.0) {
            after = core.meter_auto_gain_db;
        }
    });
    let reduction = |t: f64| -((secs(t - 0.5)..secs(t)).map(|i| f64::from(r.gs[i] + r.gf[i])).sum::<f64>()) / secs(0.5) as f64;
    let (was, now) = (reduction(20.0), reduction(26.0));
    assert!(
        (f64::from(before) - was).abs() < 1.0 && was - now > 2.0 && (f64::from(after) - now).abs() < 1.0,
        "reduction {was:.2} -> {now:.2} dB, make-up {before:.2} -> {after:.2} dB"
    );
}

/// An Input move with Autogain on: the leveller is not frozen by it, and from 3 s on the output stays within
/// 1 LU of the input's loudness (before Input), within 0.5 LU at 10 s, both ways.
#[test]
#[cfg_attr(debug_assertions, ignore = "long render: runs in cargo test --release")]
fn autogain_follows_an_input_move() {
    let steady = noise(secs(30.0), -12.0, 13);
    let (mut worst_late, mut worst_end, mut curves) = (0.0f64, 0.0f64, String::new());
    for (from_db, to_db) in [(24.0, 0.0), (18.0, 0.0), (0.0, 24.0)] {
        let s = Settings { auto_gain: true, input_db: from_db, ..compressing(Mode::Parallel) };
        let r = run_with(&steady, s, 480, |core, start| {
            if start == secs(15.0) {
                core.set_settings(&Settings { input_db: to_db, ..s });
            }
        });
        // output minus input loudness over the second before t
        let excess = |t: f64| lufs_of(&r, secs(t - 1.0) + r.latency, secs(t) + r.latency) - lufs_in(&steady, secs(t - 1.0), secs(t));
        curves += &format!("{from_db:+}->{to_db:+} dB:");
        for after in [1.0, 2.0, 3.0, 4.0, 6.0, 8.0, 10.0] {
            let e = excess(15.0 + after);
            curves += &format!(" {e:+.1}");
            if after >= 3.0 {
                worst_late = worst_late.max(e.abs());
            }
        }
        curves += " LU; ";
        worst_end = worst_end.max(excess(25.0).abs());
    }
    assert!(worst_late < 1.0 && worst_end < 0.5, "{curves}");
}

/// Delta is what the compression takes away: compressed + delta nulls against the delayed input, it is silent
/// when nothing is compressed, and Output and Autogain stay out of it.
#[test]
#[cfg_attr(debug_assertions, ignore = "long render: runs in cargo test --release")]
fn delta_is_exactly_what_the_compression_removes() {
    let input = programme(32.0);
    let s = Settings { mix: 0.7, ..compressing(Mode::Parallel) };
    let wet = run(&input, s);
    let delta = run(&input, Settings { delta: true, ..s });
    let trimmed = run(&input, Settings { delta: true, output_db: 6.0, auto_gain: true, ..s });
    let lat = wet.latency;
    let (mut null, mut trim, mut peak) = (0.0f32, 0.0f32, 0.0f32);
    for i in lat + secs(1.0)..input.len() {
        null = null.max((wet.l[i] + delta.l[i] - input.l[i - lat]).abs());
        trim = trim.max((trimmed.l[i] - delta.l[i]).abs());
        peak = peak.max(delta.l[i].abs());
    }
    let silent = run(&noise(secs(1.0), -20.0, 5), Settings { delta: true, ..quiet() });
    let silent_peak = silent.l.iter().fold(0.0f32, |m, v| m.max(v.abs()));
    assert!(null < 1.0e-6 && peak > 0.05 && trim < 1.0e-6 && silent_peak == 0.0, "null {null:e}, peak {peak:.3}, trim leak {trim:e}, silent {silent_peak:e}");

    // Input +10 dB with Autogain on: Delta gives the Input gain back (exactly -10 dB against Autogain off)
    let d = Settings { input_db: 10.0, delta: true, ..compressing(Mode::Series) };
    let driven = run(&input, d);
    let driven_ag = run(&input, Settings { auto_gain: true, ..d });
    let back = 10f32.powf(-10.0 / 20.0);
    let (mut err, mut driven_peak) = (0.0f32, 0.0f32);
    for i in lat + secs(1.0)..input.len() {
        err = err.max((driven_ag.l[i] - driven.l[i] * back).abs());
        driven_peak = driven_peak.max(driven.l[i].abs());
    }
    assert!(err < 1.0e-6 && driven_peak > 0.05, "error {err:e} against delta x -10 dB (peak {driven_peak:.3})");
}

#[test]
fn switching_autogain_and_delta_mid_stream_glides_without_a_click() {
    let s = compressing(Mode::Parallel);
    let tone = sine(secs(6.0), 100.0, -12.0);
    let r = run_with(&tone, s, 256, |core, start| {
        core.set_settings(&Settings { auto_gain: start >= secs(2.0), delta: start >= secs(4.0) && start < secs(5.0), ..s });
    });
    // a 100 Hz sine at -12 dBFS moves at most 0.0033 per sample before make-up
    let step = (secs(1.0)..r.l.len()).map(|i| (r.l[i] - r.l[i - 1]).abs()).fold(0.0f32, f32::max);
    assert!(step < 0.012, "largest sample step {step:.4}");
}

// ---------------------------------------------------------------- readouts

/// lFast - lSlow is a crest only once the slow detector has heard a fast window (before, lSlow is the -200 floor
/// and the difference read ~190 dB). Silence, noise with a hit every second, a pause, again; through the readout
/// as the plugin feeds it.
#[test]
#[cfg_attr(debug_assertions, ignore = "long render: runs in cargo test --release")]
fn crest_after_silence_reads_nothing_before_the_detector_has_context() {
    let (mut worst, mut hit) = (f32::MIN, f32::MAX);
    for rate in [44100.0, 96000.0] {
        for window in [0.2f32, 0.4, 3.0] {
            for block in [32usize, 512] {
                let s = Settings { slow_window_seconds: window, ..Settings::default() };
                let mut core = DualLoudnessCore::default();
                core.set_settings(&s);
                core.prepare(rate, 2);
                let mut readout = ReadoutWindow::default();
                readout.prepare(rate);
                let mut rng = Rng(3);
                let (mut l, mut r) = (vec![0.0f32; block], vec![0.0f32; block]);
                let (mut max_crest, mut hit_crest) = (f32::MIN, f32::MIN);
                for start in (0..(8.0 * rate) as usize).step_by(block) {
                    for i in 0..block {
                        let t = (start + i) as f64 / rate;
                        let sound = (1.0..4.0).contains(&t) || t >= 6.0;
                        let is_hit = t.fract() > 0.5 && t.fract() < 0.505;
                        let v = if sound { (0.05 * rng.gauss()) as f32 * if is_hit { 10.0 } else { 1.0 } } else { 0.0 };
                        l[i] = v;
                        r[i] = v;
                    }
                    core.set_settings(&s); // every block, as the plugin does
                    core.process(&mut [&mut l[..], &mut r[..]], block, None);
                    readout.add(core.meter_loudness, core.meter_crest, block);
                    max_crest = max_crest.max(readout.crest());
                    let at = start as f64 / rate;
                    if at > 3.0 && at < 3.6 {
                        hit_crest = hit_crest.max(readout.crest());
                    }
                }
                worst = worst.max(max_crest);
                hit = hit.min(hit_crest);
            }
        }
    }
    assert!(worst < 40.0 && hit > 10.0, "largest crest {worst:.1} dB (190 before the fix), smallest hit {hit:.1} dB");
}

/// 2 s window: loudness alternating -10 / -30 LUFS every 100 ms reads their energy mean steadily; silence is
/// skipped; a crest spike holds for 2 s, then lets go.
#[test]
fn readouts_are_a_steady_2_s_energy_mean_and_hold_a_hit_for_2_s() {
    let block = 480; // 10 ms
    let mut w = ReadoutWindow::default();
    w.prepare(FS);
    let (mut lo, mut hi) = (f32::MAX, f32::MIN);
    for b in 0..600 {
        w.add(if (b / 10) % 2 == 0 { -10.0 } else { -30.0 }, 3.0, block);
        if b >= 200 {
            lo = lo.min(w.loudness());
            hi = hi.max(w.loudness());
        }
    }
    let expected = (10.0 * (0.5 * (0.1 + 0.001f64)).log10()) as f32; // -12.97
    for _ in 0..100 {
        w.add(-200.0, -100.0, block); // 1 s of silence: still the music's loudness
    }
    let after_gap = w.loudness();
    w.add(-14.0, 12.0, block); // one hit
    let mut held = true;
    for _ in 0..190 {
        w.add(-14.0, 2.0, block);
        held &= w.crest() >= 12.0;
    }
    for _ in 0..30 {
        w.add(-14.0, 2.0, block);
    }
    let released = w.crest();
    assert!(
        hi - lo < 0.6 && (hi - expected).abs() < 0.6 && (after_gap - expected).abs() < 0.6 && held && (released - 2.0).abs() < 1.0e-6,
        "loudness {lo:.2}..{hi:.2} LUFS, after the gap {after_gap:.2}, crest after 2.2 s {released:.1} dB"
    );
}
