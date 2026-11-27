//! What the engine shows the editor: written by the audio thread, read by the editor, without locks on
//! the audio side. Floats live in atomics as bits; the history comes through the SDK's SPSC queue; the
//! spectra through GoodLookin DRI's sample rings (the FFT runs on the editor thread, only while shown).

use std::sync::Mutex;
use std::sync::atomic::{AtomicI32, AtomicU32, Ordering::Relaxed};

use openplugin::core::spsc::Consumer;
use openplugin::dri::goodlookindri::spectrum::SampleRing;

use crate::dsp::history::HistoryPoint;

pub struct F(AtomicU32);

impl F {
    pub fn new(v: f32) -> Self {
        Self(AtomicU32::new(v.to_bits()))
    }
    pub fn get(&self) -> f32 {
        f32::from_bits(self.0.load(Relaxed))
    }
    pub fn set(&self, v: f32) {
        self.0.store(v.to_bits(), Relaxed);
    }
}

/// Input or output levels per channel (ArcVu ballistics): VU reading, peak lamp, held PEAK number, dB.
pub struct Levels {
    pub vu: [F; 2],
    pub peak: [F; 2],
    pub value: [F; 2],
}

impl Default for Levels {
    fn default() -> Self {
        let q = || [F::new(-200.0), F::new(-200.0)];
        Self { vu: q(), peak: q(), value: q() }
    }
}

pub struct Shared {
    pub slow_gr: F,
    pub fast_gr: F,
    /// LOUDNESS (2 s energy mean) and CREST (2 s max)
    pub loudness: F,
    pub crest: F,
    /// the autogain applied now (0 dB when off)
    pub auto_gain_db: F,
    pub input: Levels,
    pub output: Levels,
    pub sample_rate: F,
    pub latency_samples: AtomicU32,
    /// The look saved with the session (theme index, -1 when none is known yet). The editor reads and
    /// writes only this; `save_state` and `load_state` move it to and from the session.
    pub session_skin: AtomicI32,
    /// Level and gain-reduction history (one point per 5 ms). Only the editor takes the lock.
    pub history: Mutex<Consumer<HistoryPoint>>,
    /// Mono audio for the 3D waterfall: the input delayed by the latency, and the output, so a slice of
    /// each describes the same moment.
    pub spectrum_in: SampleRing,
    pub spectrum_out: SampleRing,
}

impl Shared {
    pub fn new(history: Consumer<HistoryPoint>) -> Self {
        Self {
            slow_gr: F::new(0.0),
            fast_gr: F::new(0.0),
            loudness: F::new(-200.0),
            crest: F::new(-100.0),
            auto_gain_db: F::new(0.0),
            input: Levels::default(),
            output: Levels::default(),
            sample_rate: F::new(48000.0),
            latency_samples: AtomicU32::new(0),
            session_skin: AtomicI32::new(-1),
            history: Mutex::new(history),
            spectrum_in: SampleRing::new(),
            spectrum_out: SampleRing::new(),
        }
    }
}
