//! DualSone: a two-engine loudness compressor (a BS.1770 loudness leveller and a symmetric lookahead
//! crest engine) with a phase-clean audio path: delay times gain.
//!
//! The plugin layer around the core: parameters, state, meters for the editor, and every format's
//! identity pinned to the JUCE releases (1.0.0 to 1.1.1), so their sessions open in this build.

pub mod dsp {
    pub mod core;
    pub mod history;
    pub mod meter;
    pub mod readout;
}
pub mod params;
pub mod shared;
pub mod state;
pub mod ui;

use std::sync::Arc;

use openplugin::core::foreign_state::ForeignStateKind;
use openplugin::core::spsc::{self, Producer};
use openplugin::core::{AaxIds, AuIds, Vst3Ids};
use openplugin::prelude::*;

use dsp::core::{DelayLine, DualLoudnessCore, Trace};
use dsp::history::{HistoryBuilder, HistoryPoint};
use dsp::meter::LevelMeter;
use dsp::readout::ReadoutWindow;
pub use params::PARAMS;
use params::COUNT;
use shared::{Levels, Shared};

pub static INFO: PluginInfo = PluginInfo::new("com.opengrid.dualsone", "DualSone", "OpenGrid", env!("CARGO_PKG_VERSION"), Category::Dynamics, &PARAMS).with_editor(true);

static LAYOUTS: [IoConfig; 2] = [
    IoConfig { input: SpeakerLayout::Stereo, output: SpeakerLayout::Stereo, sidechain: None },
    IoConfig { input: SpeakerLayout::Mono, output: SpeakerLayout::Mono, sidechain: None },
];

/// Audio is processed in chunks of this size, so the scratch is allocated once and any block size works.
const CHUNK: usize = 2048;
const HISTORY_POINTS: usize = 8192;

struct Scratch {
    slow: Vec<f32>,
    fast: Vec<f32>,
    in_gain: Vec<f32>,
    /// the input after Input gain, as the detectors heard it
    input: [Vec<f32>; 2],
    mono_in: Vec<f32>,
}

impl Default for Scratch {
    fn default() -> Self {
        let v = || vec![0.0; CHUNK];
        Self { slow: v(), fast: v(), in_gain: v(), input: [v(), v()], mono_in: v() }
    }
}

pub struct DualSone {
    values: [f32; COUNT],
    settings_changed: bool,
    prepared: bool,
    core: DualLoudnessCore,
    input_meter: LevelMeter,
    output_meter: LevelMeter,
    /// LOUDNESS (2 s energy mean) and CREST (2 s max) readouts
    readout: ReadoutWindow,
    history_builder: HistoryBuilder,
    history: Producer<HistoryPoint>,
    /// the mono input delayed by the latency, for the input spectrum
    mono_delay: DelayLine<f32>,
    scratch: Scratch,
    channels: usize,
    shared: Arc<Shared>,
}

impl Default for DualSone {
    fn default() -> Self {
        let (history, reader) = spsc::channel(HISTORY_POINTS);
        Self {
            values: std::array::from_fn(|i| PARAMS[i].default),
            settings_changed: true,
            prepared: false,
            core: DualLoudnessCore::default(),
            input_meter: LevelMeter::default(),
            output_meter: LevelMeter::default(),
            readout: ReadoutWindow::default(),
            history_builder: HistoryBuilder::default(),
            history,
            mono_delay: DelayLine::default(),
            scratch: Scratch::default(),
            channels: 2,
            shared: Arc::new(Shared::new(reader)),
        }
    }
}

impl DualSone {
    pub fn values(&self) -> &[f32; COUNT] {
        &self.values
    }

    fn defaults() -> [f32; COUNT] {
        std::array::from_fn(|i| PARAMS[i].default)
    }

    fn apply_settings(&mut self) {
        if self.settings_changed {
            self.core.set_settings(&params::settings(&self.values));
            self.settings_changed = false;
        }
    }

    fn apply_loaded(&mut self, loaded: state::Loaded) {
        self.values = loaded.values;
        self.settings_changed = true;
        // older sessions have no look: the editor keeps its own
        self.shared.session_skin.store(loaded.skin, std::sync::atomic::Ordering::Relaxed);
    }

    /// Meters to the atomics the editor reads.
    fn publish(&self, channels: usize, block_slow: f32, block_fast: f32) {
        let levels = |m: &LevelMeter, out: &Levels| {
            for c in 0..2 {
                let src = c.min(channels.max(1) - 1); // mono shows on both rows
                out.vu[c].set(m.vu_db(src));
                out.peak[c].set(m.peak_db(src));
                out.value[c].set(m.value_db(src));
            }
        };
        levels(&self.input_meter, &self.shared.input);
        levels(&self.output_meter, &self.shared.output);
        self.shared.slow_gr.set(block_slow);
        self.shared.fast_gr.set(block_fast);
        self.shared.loudness.set(self.readout.loudness());
        self.shared.crest.set(self.readout.crest());
        self.shared.auto_gain_db.set(self.core.meter_auto_gain_db);
    }
}

impl Plugin for DualSone {
    fn info(&self) -> &'static PluginInfo {
        &INFO
    }

    fn prepare(&mut self, sample_rate: f32, _max_block: usize, channels: usize) {
        self.channels = channels.clamp(1, 2);
        self.settings_changed = true;
        self.apply_settings();
        let fs = f64::from(sample_rate);
        self.core.prepare(fs, self.channels);
        self.input_meter.prepare(fs);
        self.output_meter.prepare(fs);
        self.readout.prepare(fs);
        let latency = self.core.latency_samples();
        self.history_builder.prepare(fs, latency);
        self.mono_delay.prepare(latency);
        self.shared.sample_rate.set(sample_rate);
        self.shared.latency_samples.store(latency as u32, std::sync::atomic::Ordering::Relaxed);
        self.prepared = true;
        self.reset(); // the display state and published meters start from scratch with the core
    }

    fn reset(&mut self) {
        self.core.reset();
        self.input_meter.reset();
        self.output_meter.reset();
        self.history_builder.reset();
        self.readout.reset();
        self.mono_delay.reset();
        self.publish(self.channels, 0.0, 0.0);
    }

    fn set_param(&mut self, id: &str, value: f32) -> bool {
        match PARAMS.iter().position(|p| p.id == id) {
            Some(i) => self.set_param_index(i, value),
            None => false,
        }
    }

    fn set_param_index(&mut self, index: usize, value: f32) -> bool {
        let Some(p) = PARAMS.get(index) else { return false };
        let v = p.clamp(value);
        if v.to_bits() != self.values[index].to_bits() {
            self.values[index] = v;
            self.settings_changed = true;
        }
        true
    }

    fn param(&self, id: &str) -> Option<f32> {
        PARAMS.iter().position(|p| p.id == id).map(|i| self.values[i])
    }

    fn process(&mut self, io: &mut [&mut [f32]], frames: usize) {
        // Mono or stereo (the layouts); anything past that is silenced, never read.
        let n_ch = io.len().min(self.channels);
        for ch in io.iter_mut().skip(n_ch) {
            ch[..frames].fill(0.0);
        }
        if n_ch == 0 || frames == 0 || !self.prepared {
            return; // nothing heard: the meters keep their last reading
        }
        self.apply_settings();
        let latency = self.core.latency_samples();
        let mut block_slow = 0.0f32;
        let mut block_fast = 0.0f32;

        let (first, rest) = io.split_at_mut(1);
        let mut start = 0;
        while start < frames {
            let n = CHUNK.min(frames - start);
            let end = start + n;
            let s = &mut self.scratch;
            let [in_l, in_r] = &mut s.input;
            in_l[..n].copy_from_slice(&first[0][start..end]);
            if n_ch > 1 {
                in_r[..n].copy_from_slice(&rest[0][start..end]);
            }

            {
                let mut trace = Trace { slow_gain_db: Some(&mut s.slow[..n]), fast_gain_db: Some(&mut s.fast[..n]), input_gain: Some(&mut s.in_gain[..n]), ..Trace::default() };
                if n_ch > 1 {
                    let mut ch: [&mut [f32]; 2] = [&mut first[0][start..end], &mut rest[0][start..end]];
                    self.core.process(&mut ch, n, Some(&mut trace));
                } else {
                    let mut ch: [&mut [f32]; 1] = [&mut first[0][start..end]];
                    self.core.process(&mut ch, n, Some(&mut trace));
                }
            }

            // The input after Input gain, as the detectors heard it, for the INPUT meter, the waterfall and the spectrum.
            for c in s.input.iter_mut().take(n_ch) {
                for (x, g) in c[..n].iter_mut().zip(&s.in_gain[..n]) {
                    *x *= *g;
                }
            }
            let out_l: &[f32] = &first[0][start..end];
            let out_r: &[f32] = if n_ch > 1 { &rest[0][start..end] } else { out_l };
            let ins: [&[f32]; 2] = [&s.input[0][..n], &s.input[1][..n]];
            let outs: [&[f32]; 2] = [out_l, out_r];
            self.input_meter.process(&ins[..n_ch], n);
            self.output_meter.process(&outs[..n_ch], n);
            for i in 0..n {
                let (mut mag, mut out_mag, mut mono) = (0.0f32, 0.0f32, 0.0f32);
                let (mut sq, mut out_sq) = (0.0f64, 0.0f64);
                for c in 0..n_ch {
                    let x = ins[c][i];
                    let y = outs[c][i];
                    mag = mag.max(x.abs());
                    sq += f64::from(x) * f64::from(x);
                    mono += x;
                    out_mag = out_mag.max(y.abs());
                    out_sq += f64::from(y) * f64::from(y);
                }
                s.mono_in[i] = self.mono_delay.push(mono / n_ch as f32, latency);
                self.history_builder.add(mag, sq, out_mag, out_sq, s.slow[i], s.fast[i], n_ch, &mut self.history);
            }
            self.shared.spectrum_in.push(&[&s.mono_in[..n]]);
            self.shared.spectrum_out.push(&outs[..n_ch]);
            block_slow = block_slow.min(self.core.meter_slow_gr);
            block_fast = block_fast.min(self.core.meter_fast_gr);
            self.readout.add(self.core.meter_loudness, self.core.meter_crest, n);
            start = end;
        }
        self.publish(n_ch, block_slow, block_fast);
    }

    fn latency(&self) -> usize {
        self.core.latency_samples()
    }

    fn supported_layouts(&self) -> &'static [IoConfig] {
        &LAYOUTS
    }

    fn note_ports(&self) -> NotePorts {
        NotePorts { input: false, output: false }
    }

    fn editor_state(&self) -> Option<EditorState> {
        Some(self.shared.clone())
    }

    // ---- identity: the JUCE releases' ids (scanned from the 1.1.1 bundles; AAX from JUCE's formula) ----

    fn clap_id(&self) -> Option<&'static str> {
        Some("com.opengrid.dualsone")
    }

    fn vst3_ids(&self) -> Option<Vst3Ids> {
        Vst3Ids::from_hex("ABCDEF019182FAEB4F70477244736E65", "ABCDEF011234ABCD4F70477244736E65")
    }

    fn au_ids(&self) -> Option<AuIds> {
        Some(AuIds { subtype: *b"Dsne", manufacturer: *b"OpGr" })
    }

    fn aax_ids(&self) -> Option<AaxIds> {
        // JUCE: 'jcaa' with the third and fourth letters moved on by the input and output layout (mono 1, stereo 2)
        Some(AaxIds { manufacturer: *b"OpGr", product: *b"Dsne", mono: *b"jcbb", stereo: *b"jccc" })
    }

    fn lv2_uri(&self) -> Option<&'static str> {
        Some("urn:opengrid:dualsone")
    }

    // ---- state: the JUCE build's own format (state.rs) ----

    fn save_state(&mut self) -> Option<Vec<u8>> {
        Some(state::encode(&self.values, self.shared.session_skin.load(std::sync::atomic::Ordering::Relaxed)))
    }

    fn load_state(&mut self, data: &[u8]) -> bool {
        match state::decode(data, &Self::defaults()) {
            Some(loaded) => {
                self.apply_loaded(loaded);
                true
            }
            None => false,
        }
    }

    fn foreign_state_kinds(&self) -> &'static [ForeignStateKind] {
        &[ForeignStateKind::Vst3Component, ForeignStateKind::AuClassInfo, ForeignStateKind::AaxChunk]
    }

    fn load_foreign_state(&mut self, kind: ForeignStateKind, data: &[u8]) -> bool {
        match state::decode_foreign(kind, data, &Self::defaults()) {
            Some(loaded) => {
                self.apply_loaded(loaded);
                true
            }
            None => false,
        }
    }
}

openplugin::targets::export_clap!(DualSone, editor = ui::create);
openplugin::targets::export_lv2!(DualSone, editor = ui::create);
openplugin::targets::export_shell!(DualSone, editor = ui::create);
