//! Input and output level metering with ArcVu's ballistics (ArcVu dsp/src/lib.rs, MIT, same author):
//! - the VU reading is a second-order mechanical model (natural frequency 14 rad/s, damping 0.82) driven by
//!   the rectified signal scaled so a sine reads its RMS, as in IEC 60268-17;
//! - the peak lamp holds the sample peak for 3 s, then falls with a 1.6 s time constant;
//! - the PEAK number holds the highest sample peak for 5 s.
//!
//! State is double precision (at high sample rates a float model loses its small per-sample steps).

const NATURAL_FREQUENCY: f64 = 14.0;
const DAMPING: f64 = 0.82;
const SINE_TO_RMS: f64 = std::f64::consts::PI / (2.0 * std::f64::consts::SQRT_2);
const PEAK_HOLD_SECONDS: f64 = 3.0;
const PEAK_RELEASE_SECONDS: f64 = 1.6;
const VALUE_HOLD_SECONDS: f64 = 5.0;

#[derive(Clone, Copy)]
struct Channel {
    x: f64,
    v: f64,
    peak: f64,
    hold: f64,
    value: f64,
    value_hold: f64,
}

impl Default for Channel {
    fn default() -> Self {
        Self { x: 1.0e-9, v: 0.0, peak: 0.0, hold: 0.0, value: 0.0, value_hold: 0.0 }
    }
}

pub struct LevelMeter {
    channels: [Channel; 2],
    dt: f64,
    release: f64,
}

impl Default for LevelMeter {
    fn default() -> Self {
        Self { channels: [Channel::default(); 2], dt: 1.0 / 48000.0, release: 1.0 }
    }
}

impl LevelMeter {
    pub fn prepare(&mut self, sample_rate: f64) {
        self.dt = 1.0 / sample_rate;
        self.release = (-self.dt / PEAK_RELEASE_SECONDS).exp();
        self.reset();
    }

    pub fn reset(&mut self) {
        self.channels = [Channel::default(); 2];
    }

    pub fn process(&mut self, audio: &[&[f32]], frames: usize) {
        let (dt, release) = (self.dt, self.release);
        for (s, ch) in self.channels.iter_mut().zip(audio) {
            for &sample in &ch[..frames.min(ch.len())] {
                let sample = f64::from(sample);
                let mag = if sample.is_finite() { sample.abs() } else { 0.0 };
                let accel = NATURAL_FREQUENCY * NATURAL_FREQUENCY * (mag * SINE_TO_RMS - s.x) - 2.0 * DAMPING * NATURAL_FREQUENCY * s.v;
                s.v += accel * dt;
                s.x = (s.x + s.v * dt).max(1.0e-9);

                if mag >= s.peak {
                    s.peak = mag;
                    s.hold = PEAK_HOLD_SECONDS;
                } else if s.hold > 0.0 {
                    s.hold = (s.hold - dt).max(0.0);
                } else {
                    s.peak = (s.peak * release).max(mag);
                }

                if mag >= s.value {
                    s.value = mag;
                    s.value_hold = VALUE_HOLD_SECONDS;
                } else if s.value_hold > 0.0 {
                    s.value_hold = (s.value_hold - dt).max(0.0);
                } else {
                    s.value = mag;
                }
            }
        }
    }

    pub fn vu_db(&self, c: usize) -> f32 {
        to_db(self.channels[c.min(1)].x)
    }
    pub fn peak_db(&self, c: usize) -> f32 {
        to_db(self.channels[c.min(1)].peak)
    }
    pub fn value_db(&self, c: usize) -> f32 {
        to_db(self.channels[c.min(1)].value)
    }
}

pub fn to_db(v: f64) -> f32 {
    if v > 1.0e-10 { (20.0 * v.log10()) as f32 } else { -200.0 }
}
