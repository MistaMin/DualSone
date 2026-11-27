//! Level and gain-reduction history for the waterfall view: one point per 5 ms of audio, sent from the
//! audio thread through the SDK's wait-free SPSC queue. The input is delayed by the plugin's latency inside
//! this stream, so input, output and gain reduction in one point all describe the same moment of audio.

use openplugin::core::spsc::Producer;

use super::meter::to_db;

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HistoryPoint {
    /// dBFS, the input that is playing now
    pub in_peak: f32,
    pub in_rms: f32,
    /// dBFS
    pub out_peak: f32,
    pub out_rms: f32,
    /// dB (<= 0), deepest in the interval
    pub slow_gr: f32,
    pub fast_gr: f32,
}

impl Default for HistoryPoint {
    fn default() -> Self {
        Self { in_peak: -200.0, in_rms: -200.0, out_peak: -200.0, out_rms: -200.0, slow_gr: 0.0, fast_gr: 0.0 }
    }
}

const POINT_SECONDS: f64 = 0.005;

/// Builds points from per-sample input/output magnitudes and the core's per-sample gain traces.
pub struct HistoryBuilder {
    stride: usize,
    count: usize,
    delay_pos: usize,
    /// (peak, rms) of the input points still to play
    input_delay: Vec<(f32, f32)>,
    in_peak: f32,
    out_peak: f32,
    slow: f32,
    fast: f32,
    in_sq: f64,
    out_sq: f64,
}

impl Default for HistoryBuilder {
    fn default() -> Self {
        Self { stride: 240, count: 0, delay_pos: 0, input_delay: vec![(-200.0, -200.0)], in_peak: 0.0, out_peak: 0.0, slow: 0.0, fast: 0.0, in_sq: 0.0, out_sq: 0.0 }
    }
}

impl HistoryBuilder {
    pub fn prepare(&mut self, sample_rate: f64, latency_samples: usize) {
        self.stride = ((POINT_SECONDS * sample_rate).round() as usize).max(1);
        let delay_points = (latency_samples as f64 / self.stride as f64).round() as usize;
        self.input_delay = vec![(-200.0, -200.0); delay_points + 1];
        self.delay_pos = 0;
        self.reset();
    }

    pub fn reset(&mut self) {
        self.count = 0;
        self.in_peak = 0.0;
        self.out_peak = 0.0;
        self.in_sq = 0.0;
        self.out_sq = 0.0;
        self.slow = 0.0;
        self.fast = 0.0;
        self.input_delay.fill((-200.0, -200.0));
    }

    /// Per sample: largest |input| and |output| over the channels, their summed squares, the gains in dB.
    /// A point the editor has no room for is dropped.
    #[allow(clippy::too_many_arguments)]
    pub fn add(&mut self, in_mag: f32, in_squares: f64, out_mag: f32, out_squares: f64, slow_gr: f32, fast_gr: f32, channels: usize, ring: &mut Producer<HistoryPoint>) {
        let ch = channels.max(1) as f64;
        self.in_peak = self.in_peak.max(in_mag);
        self.out_peak = self.out_peak.max(out_mag);
        self.in_sq += in_squares / ch;
        self.out_sq += out_squares / ch;
        self.slow = self.slow.min(slow_gr);
        self.fast = self.fast.min(fast_gr);
        self.count += 1;
        if self.count < self.stride {
            return;
        }

        // the input that is playing now entered `input_delay.len() - 1` points ago
        let stride = self.stride as f64;
        self.input_delay[self.delay_pos] = (to_db(f64::from(self.in_peak)), to_db((self.in_sq / stride).sqrt()));
        self.delay_pos = (self.delay_pos + 1) % self.input_delay.len();
        let (in_peak, in_rms) = self.input_delay[self.delay_pos];

        let _ = ring.push(HistoryPoint {
            in_peak,
            in_rms,
            out_peak: to_db(f64::from(self.out_peak)),
            out_rms: to_db((self.out_sq / stride).sqrt()),
            slow_gr: self.slow,
            fast_gr: self.fast,
        });
        self.count = 0;
        self.in_peak = 0.0;
        self.out_peak = 0.0;
        self.in_sq = 0.0;
        self.out_sq = 0.0;
        self.slow = 0.0;
        self.fast = 0.0;
    }
}
