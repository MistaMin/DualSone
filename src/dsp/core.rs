//! Dual-engine loudness compressor with a phase-clean audio path (port of the JUCE build's
//! `DualLoudnessCore.h`, same arithmetic in the same precision and order, so it nulls against it).
//!
//! Audio path:  out[n] = x[n - latency] * input[n - latency] * (mix * g[n] + (1 - mix)) * output * autogain
//!   Delta:      out[n] = x[n - latency] * input[n - latency] * (1 - (mix * g[n] + (1 - mix)))
//!   With Autogain on the input factor is left out: Input is drive at constant loudness.
//! Input is heard by the detectors at once and reaches the audio, like the gain reduction, `latency` samples
//! later, so every gain lands on the audio it was computed for.
//! Nothing in the audio path is a filter: the only thing the plugin does to phase is a pure delay.
//!
//! ```text
//!   x --K-weighting (or flat)--> x^2 summed over channels (BS.1770 link)
//!        |                                   |
//!        | 5 ms centred mean (fast)          | 200 ms / 400 ms / 3 s mean (slow)
//!        v                                   v
//!      Lfast                               Lslow ----> slow gain computer -> attack/release one-pole -> gS
//!        |                                   |          (frozen in pauses by a BS.1770-style relative gate)
//!        +---- over = Lfast - max(ref + crest, threshold) <--+  ref = max(2 s hold of Lslow, longTerm)
//!                    |
//!              fast gain computer -> sliding min (H + W - 1 + 20 ms) -> release one-pole -> box (M) -> box (M) -> delay -> gF
//! ```
//!
//! Lslow's window ends two fast windows in the past, so a transient is judged against what came before it.
//! The fast path is the symmetric lookahead envelope: min-hold over H + W - 1 samples (W = fast window)
//! followed by two box averages of M = (H + 1) / 2 samples, so the leading edge of a transient is treated
//! like its body. H is the Attack control; Lookahead < 100 % delays the gain curve against the audio.
//!
//! Modes: Parallel, Series (the slow engine hears the signal after the fast gain), Fast-led (the fast
//! engine compresses all level above threshold + crest and the slow engine hears what it left) and Mix
//! (the average of Parallel and Fast-led). All lanes always run; a mode is a blend of their gains.
//! Latency is constant: the gain path takes up the difference with its own delay line.
//!
//! Host bypass is the format shell's (the delayed input, crossfaded), so the core has none.

#[inline]
pub fn db_to_gain(db: f32) -> f32 {
    10.0f32.powf(db * 0.05)
}

/// BS.1770 loudness of a channel-summed mean square (LUFS when the input was K-weighted).
#[inline]
pub fn loudness_of(mean_square: f64) -> f32 {
    -0.691f32 + 10.0f32 * ((mean_square + 1.0e-20).log10() as f32)
}

/// Soft-knee downward gain computer, all in dB; returns gain <= 0.
#[inline]
pub fn gain_computer(level: f32, threshold: f32, ratio: f32, knee: f32) -> f32 {
    let over = level - threshold;
    let slope = 1.0 / ratio - 1.0;
    if 2.0 * over <= -knee {
        return 0.0;
    }
    if 2.0 * over.abs() < knee {
        return slope * (over + 0.5 * knee) * (over + 0.5 * knee) / (2.0 * knee);
    }
    slope * over
}

#[inline]
fn one_pole_coeff(seconds: f64, fs: f64) -> f64 {
    if seconds <= 0.0 { 0.0 } else { (-1.0 / (seconds * fs)).exp() }
}

/// `std::lround`: nearest, halves away from zero.
#[inline]
fn lround(v: f64) -> i32 {
    v.round() as i32
}

fn odd_at_least_1(n: i32) -> i32 {
    (n | 1).max(1)
}

#[derive(Clone, Copy, Default)]
struct Biquad {
    b0: f64,
    b1: f64,
    b2: f64,
    a1: f64,
    a2: f64,
    z1: f64,
    z2: f64,
}

impl Biquad {
    #[inline]
    fn process(&mut self, x: f64) -> f64 {
        let y = self.b0 * x + self.z1;
        self.z1 = self.b1 * x - self.a1 * y + self.z2;
        self.z2 = self.b2 * x - self.a2 * y;
        y
    }
    fn reset(&mut self) {
        self.z1 = 0.0;
        self.z2 = 0.0;
    }
}

/// BS.1770 K-weighting (pre-filter shelf + RLB high-pass), derived from the analog prototype so it
/// is correct at any sample rate; at 48 kHz it reproduces the coefficients published in BS.1770.
#[derive(Clone, Copy, Default)]
struct KWeighting {
    shelf: Biquad,
    high_pass: Biquad,
}

impl KWeighting {
    fn prepare(&mut self, fs: f64) {
        let pi = std::f64::consts::PI;
        {
            let (f0, gain_db, q) = (1681.974450955533, 3.999843853973347, 0.7071752369554196);
            let k = (pi * f0 / fs).tan();
            let vh = 10.0f64.powf(gain_db / 20.0);
            let vb = vh.powf(0.4996667741545416);
            let a0 = 1.0 + k / q + k * k;
            self.shelf.b0 = (vh + vb * k / q + k * k) / a0;
            self.shelf.b1 = 2.0 * (k * k - vh) / a0;
            self.shelf.b2 = (vh - vb * k / q + k * k) / a0;
            self.shelf.a1 = 2.0 * (k * k - 1.0) / a0;
            self.shelf.a2 = (1.0 - k / q + k * k) / a0;
        }
        {
            let (f0, q) = (38.13547087602444, 0.5003270373238773);
            let k = (pi * f0 / fs).tan();
            let a0 = 1.0 + k / q + k * k;
            self.high_pass.b0 = 1.0;
            self.high_pass.b1 = -2.0;
            self.high_pass.b2 = 1.0;
            self.high_pass.a1 = 2.0 * (k * k - 1.0) / a0;
            self.high_pass.a2 = (1.0 - k / q + k * k) / a0;
        }
        self.reset();
    }
    #[inline]
    fn process(&mut self, x: f64) -> f64 {
        let s = self.shelf.process(x);
        self.high_pass.process(s)
    }
    fn reset(&mut self) {
        self.shelf.reset();
        self.high_pass.reset();
    }
}

/// Running mean over the last `len` samples. Length changes step one sample at a time in O(1),
/// so the window can glide without losing its history. A second accumulator rebuilt every `len`
/// samples replaces the running sum, so rounding drift never builds up.
#[derive(Default)]
struct MovingMean {
    buf: Vec<f64>,
    pos: usize,
    len: usize,
    fresh_count: usize,
    sum: f64,
    fresh: f64,
}

impl MovingMean {
    fn prepare(&mut self, max_length: usize) {
        self.buf = vec![0.0; max_length + 1];
        self.len = self.len.clamp(1, max_length.max(1));
        self.reset();
    }
    fn reset(&mut self) {
        self.buf.fill(0.0);
        self.pos = 0;
        self.sum = 0.0;
        self.fresh = 0.0;
        self.fresh_count = 0;
    }
    fn max_length(&self) -> usize {
        self.buf.len().saturating_sub(1).max(1)
    }
    fn set_length(&mut self, new_length: usize) {
        let new_length = new_length.clamp(1, self.max_length());
        if new_length == self.len {
            return; // keeps the fresh accumulator, so the drift rebuild completes
        }
        while self.len < new_length {
            self.len += 1;
            self.sum += self.at(self.len);
        }
        while self.len > new_length {
            self.sum -= self.at(self.len);
            self.len -= 1;
        }
        self.fresh = 0.0;
        self.fresh_count = 0;
    }
    #[inline]
    fn push(&mut self, x: f64) -> f64 {
        let size = self.buf.len();
        self.buf[self.pos] = x;
        let out = (self.pos + size - self.len) % size;
        self.sum += x - self.buf[out];
        self.pos = if self.pos + 1 == size { 0 } else { self.pos + 1 };
        self.fresh += x;
        self.fresh_count += 1;
        if self.fresh_count == self.len {
            self.sum = self.fresh;
            self.fresh = 0.0;
            self.fresh_count = 0;
        }
        self.sum / self.len as f64
    }
    /// The sample pushed `k` pushes ago (k = 1 is the newest).
    fn at(&self, k: usize) -> f64 {
        let size = self.buf.len();
        self.buf[(self.pos + size - k) % size]
    }
}

const SLOW_COUNT: usize = 3;

/// Running means of one signal over the three Slow Window lengths at once, sharing one history:
/// switching the window is a choice of sum, O(1) and exact. Each sum is rebuilt from a fresh
/// accumulator every `len` samples, so rounding drift never builds up.
#[derive(Default)]
struct SlowMeans {
    buf: Vec<f64>,
    len: [usize; SLOW_COUNT],
    fresh_count: [usize; SLOW_COUNT],
    pos: usize,
    sel: usize,
    sum: [f64; SLOW_COUNT],
    fresh: [f64; SLOW_COUNT],
}

impl SlowMeans {
    fn prepare(&mut self, lengths: [usize; SLOW_COUNT]) {
        self.len = lengths.map(|l| l.max(1));
        self.buf = vec![0.0; self.len.iter().copied().max().unwrap_or(1) + 1];
        self.reset();
    }
    fn reset(&mut self) {
        self.buf.fill(0.0);
        self.pos = 0;
        self.sum = [0.0; SLOW_COUNT];
        self.fresh = [0.0; SLOW_COUNT];
        self.fresh_count = [0; SLOW_COUNT];
    }
    fn select(&mut self, index: usize) {
        self.sel = index.min(SLOW_COUNT - 1);
    }
    fn length(&self) -> usize {
        self.len[self.sel]
    }
    fn max_length(&self) -> usize {
        self.buf.len().saturating_sub(1).max(1)
    }
    #[inline]
    fn push(&mut self, x: f64) -> f64 {
        let size = self.buf.len();
        self.buf[self.pos] = x;
        for k in 0..SLOW_COUNT {
            let out = (self.pos + size - self.len[k]) % size;
            self.sum[k] += x - self.buf[out];
            self.fresh[k] += x;
            self.fresh_count[k] += 1;
            if self.fresh_count[k] == self.len[k] {
                self.sum[k] = self.fresh[k];
                self.fresh[k] = 0.0;
                self.fresh_count[k] = 0;
            }
        }
        self.pos = if self.pos + 1 == size { 0 } else { self.pos + 1 };
        self.sum[self.sel] / self.len[self.sel] as f64
    }
}

/// Minimum over the last `len` samples (monotonic deque in a fixed ring, O(1) amortised).
/// For a maximum, push negated values.
#[derive(Default)]
struct SlidingMin {
    times: Vec<i64>,
    values: Vec<f32>,
    cap: usize,
    head: usize,
    count: usize,
    len: usize,
    now: i64,
}

impl SlidingMin {
    fn prepare(&mut self, max_length: usize) {
        self.cap = max_length + 1;
        self.times = vec![0; self.cap];
        self.values = vec![0.0; self.cap];
        self.len = self.len.clamp(1, max_length.max(1));
        self.reset();
    }
    fn reset(&mut self) {
        self.head = 0;
        self.count = 0;
        self.now = 0;
    }
    fn set_length(&mut self, new_length: usize) {
        self.len = new_length.clamp(1, self.cap.saturating_sub(1).max(1));
    }
    #[inline]
    fn push(&mut self, v: f32) -> f32 {
        self.now += 1;
        while self.count > 0 && self.values[(self.head + self.count - 1) % self.cap] >= v {
            self.count -= 1;
        }
        let slot = (self.head + self.count) % self.cap;
        self.times[slot] = self.now;
        self.values[slot] = v;
        self.count += 1;
        while self.times[self.head] <= self.now - self.len as i64 {
            self.head = if self.head + 1 == self.cap { 0 } else { self.head + 1 };
            self.count -= 1;
        }
        self.values[self.head]
    }
}

#[derive(Default)]
pub(crate) struct DelayLine<T: Copy + Default> {
    buf: Vec<T>,
    pos: usize,
}

impl<T: Copy + Default> DelayLine<T> {
    pub(crate) fn prepare(&mut self, max_delay: usize) {
        self.buf = vec![T::default(); max_delay + 1];
        self.pos = 0;
    }
    pub(crate) fn reset(&mut self) {
        self.buf.fill(T::default());
        self.pos = 0;
    }
    fn fill(&mut self, v: T) {
        self.buf.fill(v);
    }
    /// Writes x and returns the sample written `delay` pushes ago (delay 0 returns x).
    #[inline]
    pub(crate) fn push(&mut self, x: T, delay: usize) -> T {
        let size = self.buf.len();
        if size == 0 {
            return x;
        }
        self.buf[self.pos] = x;
        let r = (self.pos + size - delay.min(size - 1)) % size;
        self.pos = if self.pos + 1 == size { 0 } else { self.pos + 1 };
        self.buf[r]
    }
}

/// How the engines relate. Three gain lanes always run, and each mode is a blend of their gains (in dB).
#[derive(Clone, Copy, Debug, PartialEq, Eq, Default)]
pub enum Mode {
    #[default]
    Parallel,
    Series,
    FastLed,
    Mix,
}

impl Mode {
    pub fn from_index(i: i32) -> Self {
        match i {
            1 => Mode::Series,
            2 => Mode::FastLed,
            3 => Mode::Mix,
            _ => Mode::Parallel,
        }
    }
    /// (parallel, series, fast-led) weights.
    fn weights(self) -> (f32, f32, f32) {
        match self {
            Mode::Series => (0.0, 1.0, 0.0),
            Mode::FastLed => (0.0, 0.0, 1.0),
            Mode::Mix => (0.5, 0.0, 0.5),
            Mode::Parallel => (1.0, 0.0, 0.0),
        }
    }
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Settings {
    /// false: flat RMS detector
    pub k_weighted: bool,
    pub slow_on: bool,
    /// LUFS (or dB RMS): slow engine threshold and fast engine floor
    pub threshold_db: f32,
    pub slow_ratio: f32,
    pub slow_attack_ms: f32,
    pub slow_release_ms: f32,
    /// 0.4 momentary (BS.1770), 3 short-term, 0.2 fast loudness
    pub slow_window_seconds: f32,
    pub fast_on: bool,
    /// fast threshold, in dB above the loudness reference
    pub fast_crest_db: f32,
    pub fast_ratio: f32,
    /// symmetric ramp time
    pub fast_attack_ms: f32,
    pub fast_release_ms: f32,
    /// 1: full depth at the peak, 0: gain starts falling at the peak
    pub lookahead: f32,
    pub mode: Mode,
    pub mix: f32,
    pub output_db: f32,
    /// input gain: the detectors hear it at once, the audio when it plays
    pub input_db: f32,
    /// Autogain: makes the output as loud as the input (before Input gain), measured in LU on
    /// K-weighted energy. Output stays a trim after it.
    pub auto_gain: bool,
    /// Delta: plays what the compression takes away (dry minus compressed, before Output and Autogain).
    pub delta: bool,
}

impl Default for Settings {
    fn default() -> Self {
        Self {
            k_weighted: true,
            slow_on: true,
            threshold_db: -18.0,
            slow_ratio: 2.0,
            slow_attack_ms: 800.0,
            slow_release_ms: 2500.0,
            slow_window_seconds: 0.4,
            fast_on: true,
            fast_crest_db: 6.0,
            fast_ratio: 3.0,
            fast_attack_ms: 10.0,
            fast_release_ms: 100.0,
            lookahead: 1.0,
            mode: Mode::Parallel,
            mix: 1.0,
            output_db: 0.0,
            input_db: 0.0,
            auto_gain: false,
            delta: false,
        }
    }
}

/// Optional per-sample traces for the plugin's meters and the tests (any slice may be absent).
#[derive(Default)]
pub struct Trace<'a> {
    pub slow_gain_db: Option<&'a mut [f32]>,
    pub fast_gain_db: Option<&'a mut [f32]>,
    pub slow_loudness: Option<&'a mut [f32]>,
    pub fast_loudness: Option<&'a mut [f32]>,
    pub reference: Option<&'a mut [f32]>,
    /// fast gain computer output, before hold and smoothing
    pub fast_target_db: Option<&'a mut [f32]>,
    /// linear Input gain the detectors heard (the INPUT meter shows input x this)
    pub input_gain: Option<&'a mut [f32]>,
}

#[inline]
fn put(slot: &mut Option<&mut [f32]>, n: usize, v: f32) {
    if let Some(s) = slot.as_deref_mut()
        && let Some(x) = s.get_mut(n)
    {
        *x = v;
    }
}

/// Fast gain path: min-hold, release, two boxes and the alignment delay.
#[derive(Default)]
struct FastLane {
    hold: SlidingMin,
    box1: MovingMean,
    box2: MovingMean,
    delay: DelayLine<f32>,
    /// double: at long releases and high rates each step is below float resolution
    held: f64,
    last_hold: f32,
}

impl FastLane {
    fn prepare(&mut self, max_hold: usize, max_box: usize, max_delay: usize) {
        self.hold.prepare(max_hold);
        self.box1.prepare(max_box);
        self.box2.prepare(max_box);
        self.delay.prepare(max_delay);
    }
    fn reset(&mut self) {
        self.hold.reset();
        self.box1.reset();
        self.box2.reset();
        self.delay.reset();
        self.held = 0.0;
        self.last_hold = 0.0;
    }
    fn set_lengths(&mut self, hold_length: usize, box_length: usize) {
        self.hold.set_length(hold_length);
        self.box1.set_length(box_length);
        self.box2.set_length(box_length);
    }
    #[inline]
    fn push(&mut self, target: f32, release_coeff: f64, delay_samples: usize) -> f32 {
        let m = self.hold.push(target);
        let falling = (m - self.last_hold).min(0.0);
        self.last_hold = m;
        if f64::from(m) <= self.held {
            self.held = f64::from(m);
        } else {
            self.held = f64::from(m) + release_coeff * (self.held - f64::from(m));
            // A new dip arriving while the gain is still releasing would meet it at a corner, which
            // splatters. Within JOIN_WIDTH_DB the gain follows a growing share of the dip's slope and
            // meets it with the same slope. It only adds reduction, never removes it.
            let closeness = (1.0 - (f64::from(m) - self.held) / JOIN_WIDTH_DB).max(0.0);
            self.held = f64::from(m).min(self.held + closeness * closeness * f64::from(falling));
        }
        let b = self.box1.push(self.held);
        let b = self.box2.push(b);
        self.delay.push(b as f32, delay_samples)
    }
}

const MAX_ATTACK_SECONDS: f64 = 0.030;
const FAST_WINDOW_SECONDS: f64 = 0.005;
/// The 5 ms window ripples at twice the frequency of low notes; holding the gain's minimum for 20 ms
/// more covers that ripple down to 20 Hz, so a steady bass note gets a steady gain (no distortion).
const RIPPLE_HOLD_SECONDS: f64 = 0.020;
/// how far ahead of a releasing gain an incoming dip starts to bend it
const JOIN_WIDTH_DB: f64 = 6.0;
pub const SLOW_KNEE_DB: f32 = 10.0;
const FAST_KNEE_DB: f32 = 6.0;
/// BS.1770 absolute gate
const ABSOLUTE_GATE: f32 = -70.0;
/// BS.1770 relative gate, LU: below this the leveller holds
const RELATIVE_GATE: f32 = 10.0;
/// EBU 3342 range gate, LU: below this a sample is not loudness
const ACTIVITY_GATE: f32 = 20.0;
const LONG_TERM_SECONDS: f64 = 4.0;
const REF_HOLD_SECONDS: f64 = 2.0;
// Autogain averages the compression's gain in dB, weighted by the K-weighted energy of the audio it acts on
// and gated like the leveller (silence and pauses are not measured, so it holds instead of swelling). It
// favours recent audio (mean age a fifth of the time heard so far) up to a 10 s memory. A change to any
// setting that alters the compression cuts the memory to 0.5 s; an Input move holds it at 0.1 s while the
// leveller settles to the new drive (three times the longer of its attack and release). Nothing is applied
// until 0.4 s of active programme has been heard.
const AUTO_GAIN_SECONDS: f64 = 10.0;
const AUTO_GAIN_RELEARN_SECONDS: f64 = 0.5;
const AUTO_GAIN_INPUT_SECONDS: f64 = 0.1;
const AUTO_GAIN_MIN_SECONDS: f64 = 0.4;
/// averaging weight 4 / samples heard: weights ramp up as t^3, mean age t / 5
const AUTO_GAIN_RAMP: i32 = 4;
const AUTO_GAIN_MAX_DB: f32 = 24.0;
/// seconds: the Slow Window choices
pub const SLOW_WINDOWS: [f32; SLOW_COUNT] = [0.2, 0.4, 3.0];

pub struct DualLoudnessCore {
    settings: Settings,
    fs: f64,
    prepared: bool,
    h_max: i32,
    fast_window: i32,
    ripple_hold: i32,
    latency: i32,
    h: i32,
    h_target: i32,
    gain_delay_samples: i32,
    glide_counter: u32,

    kw: Vec<KWeighting>,
    audio_delay: Vec<DelayLine<f32>>,
    fast_mean: MovingMean,
    slow_mean: SlowMeans,
    series_mean: SlowMeans,
    led_mean: SlowMeans,
    ref_hold: SlidingMin,
    /// crest: Parallel and Series; level: Fast-led
    crest_lane: FastLane,
    level_lane: FastLane,
    ref_delay: DelayLine<f64>,
    active_delay: DelayLine<f64>,
    in_delay: DelayLine<f64>,
    post_delay: DelayLine<f64>,
    post_k_delay: DelayLine<f64>,
    post_active: DelayLine<f64>,

    slow_attack_coeff: f64,
    slow_release_coeff: f64,
    fast_release_coeff: f64,
    long_term_coeff: f64,
    smooth_coeff: f64,
    mode_coeff: f64,
    // Recursive state is double: with long time constants at high sample rates a float state's step
    // falls below its resolution and the gain stalls short of its target.
    w_par: f64,
    w_ser: f64,
    w_led: f64,
    /// slowly adapting programme loudness, the reference for the gates
    long_term: f64,
    long_term_known: bool,
    /// loudest slow loudness of the last 2 s, before Input
    ref_held: f32,
    entry_count: i32,
    /// samples since the slow window last took in an active sample (saturates at its longest length)
    since_active: i32,
    g_s: f64,
    g_series: f64,
    g_led: f64,
    mix_smoothed: f64,
    out_smoothed: f64,
    in_smoothed: f64,
    /// in_smoothed in dB
    in_db: f64,

    // autogain: running means of K-weighted energy and of energy x compression gain (dB) over active audio
    ag_in: f64,
    ag_gain_db: f64,
    ag_smoothed: f64,
    ag_blend: f64,
    delta_smoothed: f64,
    ag_count: i32,
    auto_gain_window: i32,
    auto_gain_relearn: i32,
    auto_gain_min: i32,
    auto_gain_input: i32,
    /// heard samples left with the short memory after an Input move
    ag_input_hold: i32,

    /// Values of the last processed block.
    pub meter_slow_gr: f32,
    pub meter_fast_gr: f32,
    pub meter_loudness: f32,
    pub meter_crest: f32,
    /// the autogain applied now (0 dB when off)
    pub meter_auto_gain_db: f32,
}

impl Default for DualLoudnessCore {
    fn default() -> Self {
        Self {
            settings: Settings::default(),
            fs: 48000.0,
            prepared: false,
            h_max: 1,
            fast_window: 1,
            ripple_hold: 0,
            latency: 0,
            h: 1,
            h_target: 1,
            gain_delay_samples: 0,
            glide_counter: 0,
            kw: Vec::new(),
            audio_delay: Vec::new(),
            fast_mean: MovingMean::default(),
            slow_mean: SlowMeans::default(),
            series_mean: SlowMeans::default(),
            led_mean: SlowMeans::default(),
            ref_hold: SlidingMin::default(),
            crest_lane: FastLane::default(),
            level_lane: FastLane::default(),
            ref_delay: DelayLine::default(),
            active_delay: DelayLine::default(),
            in_delay: DelayLine::default(),
            post_delay: DelayLine::default(),
            post_k_delay: DelayLine::default(),
            post_active: DelayLine::default(),
            slow_attack_coeff: 0.0,
            slow_release_coeff: 0.0,
            fast_release_coeff: 0.0,
            long_term_coeff: 0.0,
            smooth_coeff: 0.0,
            mode_coeff: 0.0,
            w_par: 1.0,
            w_ser: 0.0,
            w_led: 0.0,
            long_term: -200.0,
            long_term_known: false,
            ref_held: -200.0,
            entry_count: 0,
            since_active: 0,
            g_s: 0.0,
            g_series: 0.0,
            g_led: 0.0,
            mix_smoothed: 1.0,
            out_smoothed: 1.0,
            in_smoothed: 1.0,
            in_db: 0.0,
            ag_in: 0.0,
            ag_gain_db: 0.0,
            ag_smoothed: 1.0,
            ag_blend: 0.0,
            delta_smoothed: 0.0,
            ag_count: 0,
            auto_gain_window: 1,
            auto_gain_relearn: 1,
            auto_gain_min: 1,
            auto_gain_input: 1,
            ag_input_hold: 0,
            meter_slow_gr: 0.0,
            meter_fast_gr: 0.0,
            meter_loudness: -100.0,
            meter_crest: -100.0,
            meter_auto_gain_db: 0.0,
        }
    }
}

impl DualLoudnessCore {
    pub fn prepare(&mut self, sample_rate: f64, max_channels: usize) {
        let fs = sample_rate;
        self.fs = fs;
        self.h_max = odd_at_least_1(lround(MAX_ATTACK_SECONDS * fs));
        self.fast_window = odd_at_least_1(lround(FAST_WINDOW_SECONDS * fs));
        self.ripple_hold = 2 * lround(RIPPLE_HOLD_SECONDS * fs / 2.0); // even, split evenly either side
        self.latency = self.h_max + self.fast_window - 2 + self.ripple_hold / 2;
        let latency = self.latency as usize;

        self.kw = vec![KWeighting::default(); max_channels.max(1)];
        for k in &mut self.kw {
            k.prepare(fs);
        }
        self.audio_delay = (0..max_channels.max(1)).map(|_| DelayLine::default()).collect();
        for d in &mut self.audio_delay {
            d.prepare(latency);
        }

        let fw = self.fast_window as usize;
        self.fast_mean.prepare(fw);
        self.fast_mean.set_length(fw);
        let hold = lround(REF_HOLD_SECONDS * fs / 32.0).max(1) as usize;
        self.ref_hold.prepare(hold);
        self.ref_hold.set_length(hold);
        self.ref_delay.prepare(2 * fw);
        self.active_delay.prepare(2 * fw);
        let windows = SLOW_WINDOWS.map(|w| lround(f64::from(w) * fs).max(1) as usize);
        self.slow_mean.prepare(windows);
        self.series_mean.prepare(windows);
        self.led_mean.prepare(windows);
        self.in_delay.prepare(latency);
        self.post_delay.prepare(latency);
        self.post_k_delay.prepare(latency);
        self.post_active.prepare(latency);
        self.auto_gain_window = lround(AUTO_GAIN_SECONDS * fs).max(1);
        self.auto_gain_relearn = lround(f64::from(AUTO_GAIN_RAMP) * AUTO_GAIN_RELEARN_SECONDS * fs).max(1);
        self.auto_gain_min = lround(AUTO_GAIN_MIN_SECONDS * fs).max(1);
        // never below "heard enough"
        self.auto_gain_input = self.auto_gain_min.max(lround(f64::from(AUTO_GAIN_RAMP) * AUTO_GAIN_INPUT_SECONDS * fs));
        let max_hold = (self.h_max + self.fast_window - 1 + self.ripple_hold) as usize;
        let max_box = ((self.h_max + 1) / 2) as usize;
        self.crest_lane.prepare(max_hold, max_box, latency);
        self.level_lane.prepare(max_hold, max_box, latency);

        self.smooth_coeff = one_pole_coeff(0.02, fs);
        self.mode_coeff = one_pole_coeff(0.05, fs);
        self.prepared = true;
        let s = self.settings;
        self.set_settings(&s);
        self.reset();
    }

    pub fn reset(&mut self) {
        for k in &mut self.kw {
            k.reset();
        }
        for d in &mut self.audio_delay {
            d.reset();
        }
        self.fast_mean.reset();
        self.ref_delay.reset();
        self.active_delay.reset();
        self.ref_hold.reset();
        self.ref_held = -200.0;
        self.series_mean.reset();
        self.led_mean.reset();
        self.post_delay.reset();
        self.post_k_delay.reset();
        self.post_active.reset();
        self.ag_gain_db = 0.0;
        self.ag_in = 0.0;
        self.ag_count = 0;
        self.ag_input_hold = 0;
        let (p, s, l) = self.settings.mode.weights();
        self.w_par = f64::from(p);
        self.w_ser = f64::from(s);
        self.w_led = f64::from(l);
        self.slow_mean.reset();
        self.since_active = self.slow_mean.max_length() as i32;
        self.crest_lane.reset();
        self.level_lane.reset();

        self.h = self.h_target;
        self.apply_attack_length();
        self.gain_delay_samples = self.target_gain_delay();
        self.glide_counter = 0; // the 8/16/32-sample schedules restart, so a render after reset() repeats exactly
        self.g_s = 0.0;
        self.g_series = 0.0;
        self.g_led = 0.0;
        self.long_term = -200.0;
        self.long_term_known = false;
        self.entry_count = 0;
        self.mix_smoothed = f64::from(self.settings.mix);
        self.out_smoothed = f64::from(db_to_gain(self.settings.output_db));
        self.in_smoothed = f64::from(db_to_gain(self.settings.input_db));
        self.in_db = 20.0 * self.in_smoothed.log10();
        self.in_delay.fill(self.in_smoothed);
        self.ag_smoothed = self.auto_gain_target();
        self.ag_blend = if self.settings.auto_gain { 1.0 } else { 0.0 };
        self.delta_smoothed = if self.settings.delta { 1.0 } else { 0.0 };
        self.meter_auto_gain_db = (20.0 * self.applied_auto_gain_for(self.in_smoothed).log10()) as f32;
        self.meter_slow_gr = 0.0;
        self.meter_fast_gr = 0.0;
        self.meter_loudness = -100.0;
        self.meter_crest = -100.0;
    }

    pub fn settings(&self) -> &Settings {
        &self.settings
    }

    pub fn set_settings(&mut self, s: &Settings) {
        // A change that alters the compression: let autogain re-weight recent audio so it follows within seconds.
        if !same_compression(&self.settings, s) {
            self.ag_count = self.ag_count.min(self.auto_gain_relearn);
        }
        if (s.input_db - self.settings.input_db).abs() > 0.0 {
            self.ag_input_hold = lround(3.0 * f64::from(s.slow_attack_ms.max(s.slow_release_ms)) * 0.001 * self.fs);
        }
        self.settings = *s;
        if !self.prepared {
            return;
        }
        // the nearest Slow Window choice (the parameter offers only these)
        let window = if s.slow_window_seconds < 0.3 {
            0
        } else if s.slow_window_seconds < 1.7 {
            1
        } else {
            2
        };
        self.slow_mean.select(window);
        self.series_mean.select(window);
        self.led_mean.select(window);
        self.slow_attack_coeff = one_pole_coeff(f64::from(s.slow_attack_ms) * 0.001, self.fs);
        self.slow_release_coeff = one_pole_coeff(f64::from(s.slow_release_ms) * 0.001, self.fs);
        self.fast_release_coeff = one_pole_coeff(f64::from(s.fast_release_ms) * 0.001, self.fs);
        self.h_target = odd_at_least_1(lround(f64::from(s.fast_attack_ms) * 0.001 * self.fs)).clamp(1, self.h_max);
        self.long_term_coeff = one_pole_coeff(LONG_TERM_SECONDS, self.fs);
    }

    pub fn latency_samples(&self) -> usize {
        self.latency.max(0) as usize
    }

    pub fn fast_window_samples(&self) -> usize {
        self.fast_window.max(1) as usize
    }

    /// In place, on the audio before Input gain. Channels beyond the prepared count are left untouched.
    pub fn process(&mut self, channels: &mut [&mut [f32]], num_samples: usize, mut trace: Option<&mut Trace>) {
        if num_samples == 0 || !self.prepared {
            return; // an empty block leaves the meters as they were
        }
        let num_channels = channels.len().min(self.kw.len());
        let s = self.settings;
        let latency = self.latency as usize;
        let out_target = db_to_gain(s.output_db);
        let mut block_slow_gr = 0.0f32;
        let mut block_fast_gr = 0.0f32;
        let mut block_crest = -100.0f32;
        let mut last_loudness = self.meter_loudness;
        let in_target = f64::from(db_to_gain(s.input_db));
        let mut applied_auto_gain = 1.0f64;
        let (wt_par, wt_ser, wt_led) = s.mode.weights();
        let fast_window = self.fast_window as usize;

        for n in 0..num_samples {
            // Attack and lookahead glide (gain-path delay one sample per 8, attack length two per 16)
            // so knob moves never jump the gain.
            self.glide_counter = self.glide_counter.wrapping_add(1);
            if self.glide_counter & 7 == 0 {
                if self.glide_counter & 15 == 0 && self.h != self.h_target {
                    self.h += if self.h < self.h_target { 2 } else { -2 };
                    self.apply_attack_length();
                }
                self.gain_delay_samples += (self.target_gain_delay() - self.gain_delay_samples).clamp(-1, 1);
            }

            // Mode weights glide (~50 ms), a crossfade between the lanes' gains.
            self.w_par = f64::from(wt_par) + self.mode_coeff * (self.w_par - f64::from(wt_par));
            self.w_ser = f64::from(wt_ser) + self.mode_coeff * (self.w_ser - f64::from(wt_ser));
            self.w_led = f64::from(wt_led) + self.mode_coeff * (self.w_led - f64::from(wt_led));

            // ---- detector (linked: BS.1770 channel sum), after the Input gain (~20 ms glide) ----
            // The K-filter always runs: autogain measures K-weighted loudness whichever detector is chosen.
            let in_before = self.in_smoothed;
            self.in_smoothed = self.glide(self.in_smoothed, in_target);
            if (self.in_smoothed - in_before).abs() > 0.0 {
                // An Input move is not a change in the programme: the long-term loudness the gates and the
                // fast reference compare against moves with it.
                let db = 20.0 * self.in_smoothed.log10();
                self.long_term += db - self.in_db;
                self.in_db = db;
            }
            let mut ms = 0.0f64;
            let mut ms_k = 0.0f64;
            for (ch, kw) in channels.iter().zip(self.kw.iter_mut()).take(num_channels) {
                let x = f64::from((f64::from(ch[n]) * self.in_smoothed) as f32);
                let mut w_k = kw.process(x);
                if !w_k.is_finite() {
                    // A NaN or infinity from the host must not poison the detector's filters and sums.
                    kw.reset();
                    w_k = 0.0;
                }
                let w = if s.k_weighted { w_k } else if x.is_finite() { x } else { 0.0 };
                ms += w * w;
                ms_k += w_k * w_k;
            }

            let fast_ms = self.fast_mean.push(ms).max(0.0);
            let l_fast = loudness_of(fast_ms);

            // A sample is active when its fast level is within 20 LU of the programme's long-term loudness.
            let gate = if self.long_term_known {
                ABSOLUTE_GATE.max(self.long_term as f32 - ACTIVITY_GATE)
            } else {
                ABSOLUTE_GATE
            };
            let active = l_fast > gate;

            // The slow window ends two fast windows back, so a transient is judged against the loudness
            // before it and never raises its own reference.
            let past_ms = self.ref_delay.push(ms, 2 * fast_window);
            let past_active = self.active_delay.push(if active { 1.0 } else { 0.0 }, 2 * fast_window);
            let slow_ms = self.slow_mean.push(past_ms).max(0.0);
            let slow_max = self.slow_mean.max_length() as i32;
            let slow_len = self.slow_mean.length() as i32;
            self.since_active = if past_active > 0.0 { 0 } else { (self.since_active + 1).min(slow_max) };
            let any_active = self.since_active < slow_len; // an active sample within the window

            // After the window has been silent average only from the first active sample on, so the empty
            // part of the window does not dilute it. Counted up to the longest window.
            self.entry_count = if any_active { (self.entry_count + 1).min(slow_max) } else { 0 };
            let heard = self.entry_count.min(slow_len);
            let l_slow = if any_active {
                loudness_of(slow_ms * f64::from(slow_len) / f64::from(heard))
            } else {
                -200.0
            };
            let have_context = self.entry_count >= self.fast_window; // at least one fast window heard
            let l_plain = loudness_of(slow_ms);

            // Long-term programme loudness: tracks lSlow until a full window has been heard, then follows
            // the plain window loudness slowly (so a quieter section is adopted within seconds).
            if !self.long_term_known {
                self.long_term = f64::from(if any_active { l_slow } else { -200.0 });
                self.long_term_known = heard == slow_len;
            } else if l_plain > ABSOLUTE_GATE {
                self.long_term = f64::from(l_plain) + self.long_term_coeff * (self.long_term - f64::from(l_plain));
            }

            // ---- fast engine: crest control, symmetric lookahead envelope ----
            // Reference: the slow loudness, floored at the programme's long-term loudness. The reference
            // holds the loudest slow reading of the last two seconds (updated every 32 samples), kept
            // before Input so it moves with Input like the long-term loudness.
            if self.glide_counter & 31 == 0 {
                self.ref_held = if have_context {
                    -self.ref_hold.push(-(l_slow - self.in_db as f32))
                } else {
                    -200.0
                };
            }
            if !have_context {
                self.ref_hold.reset();
            }
            let mut reference = if have_context {
                (self.ref_held + self.in_db as f32).max(l_slow)
            } else if self.long_term_known {
                -200.0
            } else {
                l_fast
            };
            if self.long_term_known {
                reference = reference.max(self.long_term as f32);
            }
            // The threshold also floors the fast engine. The fast-led lane compresses all level above
            // threshold + crest instead of only what stands out from the loudness.
            let t_crest = if s.fast_on {
                gain_computer(l_fast - (reference + s.fast_crest_db).max(s.threshold_db), 0.0, s.fast_ratio, FAST_KNEE_DB)
            } else {
                0.0
            };
            let t_level = if s.fast_on {
                gain_computer(l_fast - (s.threshold_db + s.fast_crest_db), 0.0, s.fast_ratio, FAST_KNEE_DB)
            } else {
                0.0
            };
            let delay = self.gain_delay_samples.max(0) as usize;
            let g_crest = self.crest_lane.push(t_crest, self.fast_release_coeff, delay);
            let g_level = self.level_lane.push(t_level, self.fast_release_coeff, delay);

            // ---- slow engine: leveller ----
            // Series and fast-led lanes hear the audio playing now (which entered the detector `latency`
            // samples ago) after their fast gain.
            let now_ms = self.post_delay.push(ms, latency);
            let l_series = after_fast(&mut self.series_mean, now_ms * 10.0f64.powf(0.1 * f64::from(g_crest)), any_active, self.entry_count);
            let l_led = after_fast(&mut self.led_mean, now_ms * 10.0f64.powf(0.1 * f64::from(g_level)), any_active, self.entry_count);
            let lv = Leveller {
                have_context,
                long_term_known: self.long_term_known,
                long_term: self.long_term,
                active,
                slow_on: s.slow_on,
                threshold_db: s.threshold_db,
                slow_ratio: s.slow_ratio,
                attack: self.slow_attack_coeff,
                release: self.slow_release_coeff,
                smooth: self.smooth_coeff,
            };
            lv.level(&mut self.g_s, l_slow);
            lv.level(&mut self.g_series, l_series);
            lv.level(&mut self.g_led, l_led);

            let slow_gr = (self.w_par * self.g_s + self.w_ser * self.g_series + self.w_led * self.g_led) as f32;
            let g_f = ((self.w_par + self.w_ser) * f64::from(g_crest) + self.w_led * f64::from(g_level)) as f32;
            let t_f = ((self.w_par + self.w_ser) * f64::from(t_crest) + self.w_led * f64::from(t_level)) as f32;

            // ---- audio path: delay x gain ----
            self.mix_smoothed = f64::from(s.mix) + self.smooth_coeff * (self.mix_smoothed - f64::from(s.mix));
            self.out_smoothed = f64::from(out_target) + self.smooth_coeff * (self.out_smoothed - f64::from(out_target));
            let g = db_to_gain(slow_gr + g_f);
            let kc = self.mix_smoothed * f64::from(g) + (1.0 - self.mix_smoothed); // the compression's gain, Mix included

            // ---- autogain: loudness-weighted mean of kc in dB, over the gated audio playing now ----
            // Weighted by the energy before Input, so audio heard at another Input setting counts as loud as
            // the source was, not as loud as it was driven.
            let now_k = self.post_k_delay.push(ms_k / (self.in_smoothed * self.in_smoothed), latency);
            let now_active = self.post_active.push(if active { 1.0 } else { 0.0 }, latency) > 0.5;
            if now_active {
                self.ag_count = (self.ag_count + 1).min(AUTO_GAIN_RAMP * self.auto_gain_window);
                if self.ag_input_hold > 0 {
                    self.ag_input_hold -= 1; // counted in heard audio, so a pause does not use it up
                    self.ag_count = self.ag_count.min(self.auto_gain_input);
                }
                let a = (f64::from(AUTO_GAIN_RAMP) / f64::from(self.ag_count)).min(1.0);
                self.ag_in += a * (now_k - self.ag_in);
                let gain_db = if kc == 1.0 { 0.0 } else { now_k * 20.0 * kc.max(1.0e-6).log10() };
                self.ag_gain_db += a * (gain_db - self.ag_gain_db);
            }
            // glides like Output (~20 ms) and lands exactly, so autogain off (or nothing to make up) is bit-exact
            self.ag_smoothed = self.glide(self.ag_smoothed, self.auto_gain_target());

            // ---- delta: dry minus compressed, crossfaded in the gain, so the audio path stays delay x gain ----
            self.delta_smoothed = self.glide(self.delta_smoothed, if s.delta { 1.0 } else { 0.0 });
            // Input reaches the audio it was heard on (g_in); with Autogain on it is left out (constant loudness).
            let g_in = self.in_delay.push(self.in_smoothed, latency);
            self.ag_blend = self.glide(self.ag_blend, if s.auto_gain { 1.0 } else { 0.0 });
            applied_auto_gain = self.applied_auto_gain_for(g_in);
            let mut k_out = kc * self.out_smoothed * applied_auto_gain * g_in;
            if self.delta_smoothed > 0.0 {
                k_out += self.delta_smoothed * ((1.0 - kc) * self.input_factor(g_in) - k_out);
            }
            let k = k_out as f32;

            for (c, ch) in channels.iter_mut().enumerate().take(num_channels) {
                ch[n] = k * self.audio_delay[c].push(ch[n], latency);
            }

            block_slow_gr = block_slow_gr.min(slow_gr);
            block_fast_gr = block_fast_gr.min(g_f);
            // Crest needs a slow loudness to stand out from: none until a fast window of audio has been heard.
            if have_context {
                block_crest = block_crest.max(l_fast - l_slow);
            }
            last_loudness = l_slow;

            if let Some(t) = trace.as_deref_mut() {
                put(&mut t.slow_gain_db, n, slow_gr);
                put(&mut t.fast_gain_db, n, g_f);
                put(&mut t.slow_loudness, n, l_slow);
                put(&mut t.fast_loudness, n, l_fast);
                put(&mut t.reference, n, reference);
                put(&mut t.fast_target_db, n, t_f);
                put(&mut t.input_gain, n, self.in_smoothed as f32);
            }
        }

        self.meter_slow_gr = block_slow_gr;
        self.meter_fast_gr = block_fast_gr;
        self.meter_loudness = last_loudness;
        self.meter_crest = block_crest;
        self.meter_auto_gain_db = (20.0 * applied_auto_gain.log10()) as f32;
    }

    /// One step of the ~20 ms gain glide, landing exactly on the target.
    #[inline]
    fn glide(&self, state: f64, target: f64) -> f64 {
        let state = target + self.smooth_coeff * (state - target);
        if (state - target).abs() < 1.0e-9 { target } else { state }
    }

    /// Linear make-up for the loudness-weighted compression gain (Input is left out separately).
    /// With less than 0.4 s of active audio heard, or nothing compressed, it is exactly 1.
    fn measured_auto_gain(&self) -> f64 {
        let mut compression_db = 0.0; // loudness-weighted mean gain of the compression (<= 0)
        if self.ag_count >= self.auto_gain_min && self.ag_in > 1.0e-20 {
            compression_db = self.ag_gain_db / self.ag_in;
        }
        if compression_db == 0.0 { 1.0 } else { 10.0f64.powf(-compression_db / 20.0) }
    }

    fn auto_gain_target(&self) -> f64 {
        if self.settings.auto_gain { self.measured_auto_gain() } else { 1.0 }
    }

    /// The Input gain the audio gets: g_in with Autogain off, 1 with it on, gliding between them.
    fn input_factor(&self, g_in: f64) -> f64 {
        g_in + self.ag_blend * (1.0 - g_in)
    }

    /// The make-up applied against the signal after Input (make-up minus Input), clamped to +/-24 dB;
    /// exactly 1 when off.
    fn applied_auto_gain_for(&self, g_in: f64) -> f64 {
        let max_gain = 10.0f64.powf(f64::from(AUTO_GAIN_MAX_DB) / 20.0);
        (self.ag_smoothed * self.input_factor(g_in) / g_in).clamp(1.0 / max_gain, max_gain)
    }

    fn apply_attack_length(&mut self) {
        let hold = (self.h + self.fast_window - 1 + self.ripple_hold).max(1) as usize;
        let boxl = ((self.h + 1) / 2).max(1) as usize;
        self.crest_lane.set_lengths(hold, boxl);
        self.level_lane.set_lengths(hold, boxl);
    }

    /// Detection k covers audio k - W + 1 .. k. With this delay, full depth covers all of that audio plus
    /// half the ripple hold on each side, whatever h is, so latency stays constant. Lookahead below 100 %
    /// moves the curve later.
    fn target_gain_delay(&self) -> i32 {
        let late = 1.0f32 - self.settings.lookahead.clamp(0.0, 1.0);
        (self.latency - self.h - self.fast_window + 2 - self.ripple_hold / 2)
            + (late * (self.h + self.fast_window - 2 + self.ripple_hold / 2) as f32).round() as i32
    }
}

/// The slow engine's one-pole leveller: holds while the window is silent or more than 10 LU under the
/// programme (BS.1770 relative gate), and never releases in a gap, so pauses and breaks do not pump.
struct Leveller {
    have_context: bool,
    long_term_known: bool,
    long_term: f64,
    active: bool,
    slow_on: bool,
    threshold_db: f32,
    slow_ratio: f32,
    attack: f64,
    release: f64,
    smooth: f64,
}

impl Leveller {
    #[inline]
    fn level(&self, gain: &mut f64, loudness: f32) {
        let gated = !self.have_context || (self.long_term_known && f64::from(loudness) < self.long_term - f64::from(RELATIVE_GATE));
        if !gated {
            let target = if self.slow_on {
                f64::from(gain_computer(loudness, self.threshold_db, self.slow_ratio, SLOW_KNEE_DB))
            } else {
                0.0
            };
            if target < *gain || self.active {
                let a = if target < *gain { self.attack } else { self.release };
                *gain = target + a * (*gain - target);
            }
        }
        if !self.slow_on {
            *gain *= self.smooth; // engine off: let go within ~20 ms
        }
    }
}

/// Entry-normalised loudness of a lane's post-fast signal (same window and gating as the input's).
#[inline]
fn after_fast(mean: &mut SlowMeans, ms: f64, any_active: bool, entry_count: i32) -> f32 {
    let m = mean.push(ms).max(0.0);
    let len = mean.length() as i32;
    if any_active { loudness_of(m * f64::from(len) / f64::from(entry_count.min(len))) } else { -200.0 }
}

/// Exact comparison of the settings that shape the compression (a parameter that did not move is bit-identical).
fn same_compression(a: &Settings, b: &Settings) -> bool {
    let fa = [
        a.threshold_db, a.slow_ratio, a.slow_attack_ms, a.slow_release_ms, a.slow_window_seconds, a.fast_crest_db,
        a.fast_ratio, a.fast_attack_ms, a.fast_release_ms, a.lookahead, a.mix, a.input_db,
    ];
    let fb = [
        b.threshold_db, b.slow_ratio, b.slow_attack_ms, b.slow_release_ms, b.slow_window_seconds, b.fast_crest_db,
        b.fast_ratio, b.fast_attack_ms, b.fast_release_ms, b.lookahead, b.mix, b.input_db,
    ];
    a.k_weighted == b.k_weighted
        && a.slow_on == b.slow_on
        && a.fast_on == b.fast_on
        && a.mode == b.mode
        && fa == fb
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn k_weighting_matches_the_bs1770_coefficients_at_48_khz() {
        let mut k = KWeighting::default();
        k.prepare(48000.0);
        let (s, h) = (k.shelf, k.high_pass);
        let got = [s.b0, s.b1, s.b2, s.a1, s.a2, h.a1, h.a2];
        let want = [1.53512485958697, -2.69169618940638, 1.19839281085285, -1.69065929318241, 0.73248077421585, -1.99004745483398, 0.99007225036621];
        for (g, w) in got.iter().zip(want) {
            assert!((g - w).abs() < 1e-9, "{got:?}");
        }
    }

    /// The running means rebuild their sums every window, so rounding left by an extreme passage does not stay;
    /// the plugin sets the length every block, and an unchanged length must not restart the rebuild.
    #[test]
    fn running_means_recover_exactly_from_an_extreme_passage() {
        fn residue(push: &mut dyn FnMut(f64) -> f64, keep_length: &mut dyn FnMut()) -> f64 {
            for i in 0..20000 {
                if i % 512 == 0 {
                    keep_length();
                }
                push(if i < 1000 { 1.0e16 } else { 1.0e-3 });
            }
            (0..3000).map(|_| (push(1.0e-3) - 1.0e-3).abs()).fold(0.0, f64::max)
        }
        let boxed = std::cell::RefCell::new(MovingMean::default());
        boxed.borrow_mut().prepare(3000);
        boxed.borrow_mut().set_length(3000);
        let box_err = residue(&mut |x| boxed.borrow_mut().push(x), &mut || boxed.borrow_mut().set_length(3000));
        let slow = std::cell::RefCell::new(SlowMeans::default());
        slow.borrow_mut().prepare([1500, 3000, 6000]);
        slow.borrow_mut().select(1);
        let slow_err = residue(&mut |x| slow.borrow_mut().push(x), &mut || slow.borrow_mut().select(1));
        assert!(box_err < 1.0e-12 && slow_err < 1.0e-12, "error after 1e16: {box_err:e}, {slow_err:e}");
    }
}
