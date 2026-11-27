//! The LOUDNESS and CREST readouts, measured over the last 2 s on the audio thread so the numbers are
//! readable instead of following every 400 ms window.
//!   Loudness: energy mean of the slow loudness over 2 s, skipping silence (BS.1770 absolute gate, -70 LUFS).
//!   Crest:    the highest crest of the last 2 s: it holds the hits instead of averaging them with the gaps.
//! Fixed storage, no allocation; any block size.

const WINDOW_SECONDS: f64 = 2.0;
const NUM_BINS: usize = 40; // 50 ms each
const GATE_LUFS: f32 = -70.0;

#[derive(Clone, Copy)]
struct Bin {
    energy: f64,
    heard: f64,
    crest: f32,
    samples: usize,
}

impl Default for Bin {
    fn default() -> Self {
        Self { energy: 0.0, heard: 0.0, crest: -100.0, samples: 0 }
    }
}

pub struct ReadoutWindow {
    bins: [Bin; NUM_BINS],
    current: usize,
    bin_samples: usize,
}

impl Default for ReadoutWindow {
    fn default() -> Self {
        Self { bins: [Bin::default(); NUM_BINS], current: 0, bin_samples: 2400 }
    }
}

impl ReadoutWindow {
    pub fn prepare(&mut self, sample_rate: f64) {
        self.bin_samples = ((sample_rate * WINDOW_SECONDS / NUM_BINS as f64).round() as usize).max(1);
        self.reset();
    }

    pub fn reset(&mut self) {
        self.bins = [Bin::default(); NUM_BINS];
        self.current = 0;
    }

    /// One chunk of `samples` samples: the slow loudness (LUFS) and the crest (dB) the core measured for it.
    pub fn add(&mut self, loudness_lufs: f32, crest_db: f32, mut samples: usize) {
        while samples > 0 {
            let bin_samples = self.bin_samples;
            let b = &mut self.bins[self.current];
            let take = samples.min(bin_samples - b.samples);
            if loudness_lufs.is_finite() && loudness_lufs > GATE_LUFS {
                b.energy += 10.0f64.powf(0.1 * f64::from(loudness_lufs)) * take as f64;
                b.heard += take as f64;
            }
            if crest_db.is_finite() {
                b.crest = b.crest.max(crest_db);
            }
            b.samples += take;
            samples -= take;
            if b.samples >= bin_samples {
                self.current = (self.current + 1) % NUM_BINS;
                self.bins[self.current] = Bin::default();
            }
        }
    }

    /// -200 when nothing above the gate was heard in the window.
    pub fn loudness(&self) -> f32 {
        let (energy, heard) = self.bins.iter().fold((0.0, 0.0), |(e, h), b| (e + b.energy, h + b.heard));
        if heard > 0.0 && energy > 0.0 { (10.0 * (energy / heard).log10()) as f32 } else { -200.0 }
    }

    pub fn crest(&self) -> f32 {
        self.bins.iter().fold(-100.0f32, |c, b| c.max(b.crest))
    }
}
