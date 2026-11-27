//! The editor, laid out and drawn as the JUCE editor (1.1.1) in GoodLookin DRI: a header with the title,
//! the look switch, the WATERFALL button and the LOUDNESS / CREST / LATENCY readouts; three ArcVu lamp
//! wells (Input, Gain reduction, Output); and the Main, Slow and Fast sections with one control per
//! parameter (knobs from the design CSV, switches and key banks).
//!
//! What never moves (backdrop, plates, unlit lamps, captions) is the canvas's cached layer; values, lit
//! lamps, readouts and the waterfall are painted on top, and each tick repaints only what changed.
//! The waterfall opens over the wells and sections (the SDK's editor is one window).

mod font;
use font::{Style, styled};
pub mod theme;
pub mod waterfall;
pub mod well;

use std::sync::Arc;
use std::sync::atomic::Ordering::Relaxed;

use openplugin::core::editor::{AccessAction, AccessNode, AccessRange, AccessRole, DamageRect, Key, Modifiers, SizeRange, TextEdit};
use openplugin::core::{Editor, EditorHost, EditorState, Frame};
use openplugin::dri::goodlookindri::color::Color;
use openplugin::dri::goodlookindri::design::{Item, KnobMode, read_design};
use openplugin::dri::goodlookindri::draw;
use openplugin::dri::goodlookindri::scene::{Image, Rect, Scene};
use openplugin::dri::goodlookindri::spectrum::{Analyser, smooth_columns, to_columns};
use openplugin::dri::{Area, Control, ControlKind, ControlSet, DamageTracker, SceneCanvas};

use crate::params::{self, COUNT, PARAMS};
use crate::shared::Shared;
use theme::{Align, Group, Look, Skin, pt, rect};
use well::Well;

pub const WIDTH: u32 = 1000;
pub const HEIGHT: u32 = 636;

const DESIGN: &str = include_str!("../../Designs/DualLoudnessComp.csv");

struct Section {
    group: Group,
    title: &'static str,
    subtitle: &'static str,
    bounds: Rect,
}

const SECTIONS: [Section; 3] = [
    Section { group: Group::Main, title: "MAIN", subtitle: "THRESHOLD // MODE", bounds: Rect { x: 16.0, y: 288.0, w: 300.0, h: 336.0 } },
    Section { group: Group::Slow, title: "SLOW", subtitle: "LOUDNESS LEVELLER", bounds: Rect { x: 328.0, y: 288.0, w: 320.0, h: 336.0 } },
    Section { group: Group::Fast, title: "FAST", subtitle: "CREST // TRANSIENTS", bounds: Rect { x: 660.0, y: 288.0, w: 324.0, h: 336.0 } },
];

const CAPTIONS: [(&str, Rect); 4] = [
    ("DETECTOR", Rect { x: 28.0, y: 374.0, w: 96.0, h: 28.0 }),
    ("WINDOW", Rect { x: 340.0, y: 528.0, w: 86.0, h: 28.0 }),
    ("AUTOGAIN", Rect { x: 28.0, y: 577.0, w: 80.0, h: 18.0 }),
    ("DELTA", Rect { x: 186.0, y: 580.0, w: 50.0, h: 28.0 }),
];
const AUTO_GAIN_TEXT: Rect = Rect { x: 28.0, y: 593.0, w: 80.0, h: 14.0 };
const READOUTS: Rect = Rect { x: 534.0, y: 8.0, w: 450.0, h: 56.0 };
const SKIN_SWITCH: Rect = Rect { x: 300.0, y: 12.0, w: 228.0, h: 24.0 };
const WATERFALL_BUTTON: Rect = Rect { x: 300.0, y: 40.0, w: 228.0, h: 24.0 };
/// The waterfall covers the wells and the sections.
const WATERFALL: Rect = Rect { x: 16.0, y: 80.0, w: 968.0, h: 544.0 };
/// 24 tall (the JUCE build: 22): its labels are 0.42 of the inner height, and 8 pt is the smallest readable text
const VIEW_KEYS: Rect = Rect { x: WATERFALL.x + WATERFALL.w - 140.0, y: WATERFALL.y + 20.0, w: 112.0, h: 24.0 };

const IO_CAPTIONS: &[f32] = &[-40.0, -30.0, -20.0, -12.0, -6.0, 0.0, 4.0];
const GR_CAPTIONS: &[f32] = &[-24.0, -18.0, -12.0, -9.0, -6.0, -3.0, 0.0];

fn group_of(index: usize) -> Group {
    let id = PARAMS[index].id;
    if id.starts_with("slow") {
        Group::Slow
    } else if id.starts_with("fast") {
        Group::Fast
    } else {
        Group::Main
    }
}

fn origin(g: Group) -> (f32, f32) {
    let b = SECTIONS.iter().find(|s| s.group == g).map_or(SECTIONS[0].bounds, |s| s.bounds);
    (b.x, b.y)
}

/// Positions of the switches and key banks, relative to their section (knobs come from the design CSV).
fn control_bounds(id: &str) -> Rect {
    match id {
        "mode" => rect(8.0, 44.0, 284.0, 32.0),
        "detector" => rect(110.0, 86.0, 182.0, 28.0),
        "slowOn" => rect(232.0, 6.0, 80.0, 26.0),
        "slowWindow" => rect(98.0, 240.0, 214.0, 28.0),
        "fastOn" => rect(236.0, 6.0, 80.0, 26.0),
        "autoGain" => rect(72.0, 293.0, 70.0, 26.0),
        "delta" => rect(222.0, 293.0, 70.0, 26.0),
        _ => rect(0.0, 0.0, 0.0, 0.0),
    }
}

/// Key names for the choice parameters (the parameter table keeps the host-facing names).
fn key_names(id: &str) -> &'static [&'static str] {
    match id {
        "mode" => &["PARALLEL", "SERIES", "FAST-LED", "MIX"],
        "detector" => &["LUFS", "RMS"],
        "slowWindow" => &["200 MS", "400 MS", "3 S"],
        _ => &[],
    }
}

fn area_rect(r: Rect) -> Area {
    Area::rect(r.x, r.y, r.w, r.h)
}

fn damage(r: Rect) -> DamageRect {
    DamageRect::new(r.x, r.y, r.w, r.h).expanded(4.0)
}

fn inside(r: Rect, x: f32, y: f32) -> bool {
    x >= r.x && y >= r.y && x < r.right() && y < r.bottom()
}

// ---- the look chosen last on this machine, in the JUCE build's settings file, so both builds share it ----

static SETTINGS_DIR: std::sync::Mutex<Option<std::path::PathBuf>> = std::sync::Mutex::new(None);

/// Keep the machine default in `dir` instead of the user's settings folder (tests).
pub fn use_settings_dir(dir: std::path::PathBuf) {
    if let Ok(mut d) = SETTINGS_DIR.lock() {
        *d = Some(dir);
    }
}

fn settings_path() -> Option<std::path::PathBuf> {
    if let Some(dir) = SETTINGS_DIR.lock().ok().and_then(|d| d.clone()) {
        return Some(dir.join("DualSone.settings"));
    }
    let base = if cfg!(target_os = "macos") {
        std::path::PathBuf::from(std::env::var_os("HOME")?).join("Library/Application Support")
    } else if cfg!(windows) {
        std::path::PathBuf::from(std::env::var_os("APPDATA")?)
    } else {
        std::path::PathBuf::from(std::env::var_os("HOME")?).join(".config")
    };
    Some(base.join("OpenGrid").join("DualSone.settings"))
}

fn machine_skin() -> Option<Skin> {
    let text = std::fs::read(settings_path()?).ok()?;
    let root = openplugin::core::foreign_state::xml::parse(&text).ok()?;
    let v = root.children_named("VALUE").find(|v| v.attr("name") == Some("skin"))?;
    Some(Skin::from_index(v.attr("val")?.trim().parse().ok()?))
}

fn store_machine_skin(skin: Skin) {
    let Some(path) = settings_path() else { return };
    let text = format!("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n\n<PROPERTIES>\n  <VALUE name=\"skin\" val=\"{}\"/>\n</PROPERTIES>\n", skin as i32);
    if let Some(dir) = path.parent() {
        let _ = std::fs::create_dir_all(dir);
    }
    let _ = std::fs::write(path, text); // a read-only folder only loses the machine default
}

/// The gain-reduction readout: falls at once, recovers 24 dB per second; the peak lamp holds the deepest for 2 s.
#[derive(Default)]
struct GrDisplay {
    shown: f32,
    deep: f32,
    age: f32,
}

impl GrDisplay {
    fn update(&mut self, value: f32, dt: f32) {
        self.shown = if value < self.shown { value } else { value.min(self.shown + 24.0 * dt) };
        self.age += dt;
        if self.shown <= self.deep || self.age > 2.0 {
            self.deep = self.shown;
            self.age = 0.0;
        }
    }
}

pub struct DualSoneEditor {
    controls: ControlSet,
    values: [f32; COUNT],
    design: Vec<(usize, Item)>,
    shared: Option<Arc<Shared>>,
    skin: Skin,
    canvas: SceneCanvas,
    /// the canvas's cached layer was painted for this key and scale
    layer_for: Option<(u64, u32)>,
    /// everything that changes only with the look: rasterised once per look and scale
    backdrop: Option<(Skin, u32, Arc<Image>)>,
    damage: DamageTracker,
    wells: [Well; 3],
    shown_wells: [[i32; 6]; 3],
    slow: GrDisplay,
    fast: GrDisplay,
    loudness: f32,
    crest: f32,
    latency_ms: f32,
    auto_gain: f32,
    waterfall_open: bool,
    show_3d: bool,
    history: waterfall::History,
    spectral: waterfall::Spectral,
    analysers: [Analyser; 2],
    columns: [Vec<f32>; 2],
    raw: Vec<f32>,
    smooth_scratch: Vec<f32>,
    smooth_prefix: Vec<f64>,
    slice_slow: f32,
    slice_total: f32,
}

pub fn create(host: EditorHost) -> Option<Box<dyn Editor>> {
    Some(Box::new(DualSoneEditor::new(host)))
}

impl DualSoneEditor {
    pub fn new(host: EditorHost) -> Self {
        // The JUCE build drew GoodLookinUI's vector knobs: the classic tier, not the lit sprites.
        draw::set_knob_mode(KnobMode::Classic);
        let design: Vec<(usize, Item)> = read_design(DESIGN)
            .unwrap_or_default()
            .into_iter()
            .filter_map(|item| PARAMS.iter().position(|p| p.id == item.parameter).map(|i| (i, item)))
            .collect();

        let mut controls = ControlSet::new(host);
        for (i, p) in PARAMS.iter().enumerate() {
            let (ox, oy) = origin(group_of(i));
            let control = match p.unit {
                openplugin::core::Unit::Toggle => Control::toggle(area_rect(control_bounds(p.id).translated(ox, oy)), i, p),
                openplugin::core::Unit::Choice => Control::key_bank(area_rect(control_bounds(p.id).translated(ox, oy)), i, p, false),
                _ => {
                    // every float parameter has a row in Designs/DualLoudnessComp.csv (tests/editor.rs checks it)
                    let Some((_, item)) = design.iter().find(|(d, _)| *d == i) else { continue };
                    Control::knob(area_rect(rect(item.x + ox, item.y + oy, item.width, item.height)), i, p).drag_range(180.0)
                }
            };
            controls.add(control);
        }

        let wells = [
            Well::new("INPUT", -40.0, 4.0, false, "PEAK", IO_CAPTIONS, rect(16.0, 80.0, 312.0, 196.0), ["L", "R"]),
            Well::new("GAIN REDUCTION", -24.0, 0.0, true, "GR", GR_CAPTIONS, rect(344.0, 80.0, 312.0, 196.0), ["SLOW", "FAST"]),
            Well::new("OUTPUT", -40.0, 4.0, false, "PEAK", IO_CAPTIONS, rect(672.0, 80.0, 312.0, 196.0), ["L", "R"]),
        ];
        Self {
            controls,
            values: std::array::from_fn(|i| PARAMS[i].default),
            design,
            shared: None,
            skin: machine_skin().unwrap_or(Skin::Cyber),
            canvas: SceneCanvas::new(WIDTH as f32, HEIGHT as f32),
            layer_for: None,
            backdrop: None,
            damage: DamageTracker::new(),
            wells,
            shown_wells: [[-2; 6]; 3],
            slow: GrDisplay::default(),
            fast: GrDisplay::default(),
            loudness: -200.0,
            crest: -100.0,
            latency_ms: 0.0,
            auto_gain: 0.0,
            waterfall_open: false,
            show_3d: true,
            history: waterfall::History::default(),
            spectral: waterfall::Spectral::default(),
            analysers: [Analyser::default(), Analyser::default()],
            columns: [vec![0.0; waterfall::COLUMNS], vec![0.0; waterfall::COLUMNS]],
            raw: vec![0.0; waterfall::COLUMNS],
            smooth_scratch: vec![0.0; waterfall::COLUMNS],
            smooth_prefix: vec![0.0; waterfall::COLUMNS + 1],
            slice_slow: 0.0,
            slice_total: 0.0,
        }
    }

    fn look(&self) -> &'static Look {
        theme::look(self.skin)
    }

    fn on(&self, index: usize) -> bool {
        self.values[index] > 0.5
    }

    /// The LOUDNESS readout's unit: LUFS with the K-weighted detector, dB with the flat one (the same
    /// BS.1770 formula without K-weighting, so not LUFS, and not dBFS RMS either: channels are summed).
    pub fn loudness_unit(&self) -> &'static str {
        if self.on(params::DETECTOR) { "dB" } else { "LUFS" }
    }

    pub fn skin(&self) -> Skin {
        self.skin
    }

    /// The look: saved in the session; new instances start with the look last chosen on this machine.
    pub fn set_skin(&mut self, skin: Skin, remember_on_this_machine: bool) {
        self.skin = skin;
        if let Some(sh) = &self.shared {
            sh.session_skin.store(skin as i32, Relaxed);
        }
        if remember_on_this_machine {
            store_machine_skin(skin);
        }
        self.damage.add_all();
    }

    pub fn set_waterfall_open(&mut self, open: bool) {
        self.waterfall_open = open;
        self.damage.add_all();
    }

    pub fn waterfall_open(&self) -> bool {
        self.waterfall_open
    }

    /// The 3D spectral view (true) or the 2D level history.
    pub fn set_waterfall_3d(&mut self, three_d: bool) {
        self.show_3d = three_d;
        self.damage.add_all();
    }

    /// Repaint everything on the next frame (screenshots, tests).
    pub fn damage_all(&mut self) {
        self.damage.add_all();
    }

    /// True when new history arrived (the open waterfall has something new to draw).
    fn update_waterfall(&mut self, sh: &Shared) -> bool {
        // 2D history: always collect; note the deepest gain reduction for the next 3D slice
        let mut added = false;
        if let Ok(mut rx) = sh.history.lock() {
            while let Some(p) = rx.pop() {
                self.history.add(p);
                self.slice_slow = self.slice_slow.min(p.slow_gr);
                self.slice_total = self.slice_total.min(p.slow_gr + p.fast_gr);
                added = true;
            }
        }
        // 3D: one spectrum slice per tick while it is on screen
        if !(self.waterfall_open && self.show_3d) {
            self.slice_slow = 0.0; // no slice is being built: this gain reduction must not land in a later one
            self.slice_total = 0.0;
            return added;
        }
        if !added {
            return false;
        }
        let rate = f64::from(sh.sample_rate.get()).max(8000.0);
        if self.analysers[0].fft_size() == 0 || self.analysers[0].sample_rate() != rate {
            for a in &mut self.analysers {
                a.configure(4096, rate);
                a.set_tilt(4.5); // pink noise reads flat
            }
        }
        let octaves = (waterfall::F_MAX / waterfall::F_MIN).log2();
        for (k, ring) in [&sh.spectrum_in, &sh.spectrum_out].into_iter().enumerate() {
            let a = &mut self.analysers[k];
            a.reset();
            if !a.analyse(ring, 0) {
                return added;
            }
            to_columns(a.display_db(), rate, waterfall::COLUMNS, waterfall::F_MIN, waterfall::F_MAX, &mut self.raw);
            smooth_columns(&self.raw, &mut self.columns[k], octaves, 6, &mut self.smooth_scratch, &mut self.smooth_prefix);
        }
        self.spectral.add(&self.columns[0], &self.columns[1], self.slice_slow, self.slice_total);
        self.slice_slow = 0.0;
        self.slice_total = 0.0;
        added
    }

    // ---- painting ----

    fn paint_static(&self, s: &mut Scene) {
        let l = self.look();
        theme::backdrop(s, l, rect(0.0, 0.0, WIDTH as f32, HEIGHT as f32));
        theme::title(s, l, rect(20.0, 8.0, 960.0, 34.0));
        let regular_on_flat = if l.flat() { Style::REGULAR } else { Style::LOOK };
        styled(s, regular_on_flat, |s| theme::text(s, theme::subtitle(l), rect(20.0, 44.0, 260.0, 16.0), l.text_dim, 10.5, Align::Left));

        for sec in &SECTIONS {
            let r = sec.bounds;
            let acc = theme::accent(l, sec.group);
            if l.terminal() {
                theme::section_plate(s, l, r, acc, &format!("[ {} ]", sec.title));
                let sub = format!("// {}", sec.subtitle.to_lowercase().replace("// ", ""));
                styled(s, Style::REGULAR, |s| theme::text(s, &sub, rect(r.x + 18.0, r.y + 12.0, 200.0, 16.0), l.text_dim, 10.0, Align::Left));
                continue;
            }
            theme::section_plate(s, l, r, acc, "");
            if l.neon() {
                let t = rect(r.x + 16.0, r.y, r.w - 32.0, 36.0);
                theme::label(s, l, sec.title, rect(t.x, t.y, 70.0, t.h), acc, 17.0, Align::Left);
                theme::text(s, sec.subtitle, rect(t.x + 70.0, t.y, t.w - 70.0, t.h), l.text_dim, 9.5, Align::Left);
            } else {
                let t = rect(r.x + 26.0, r.y, r.w - 52.0, 38.0);
                let lower = sec.title.to_lowercase();
                styled(s, Style::UNTRACKED, |s| theme::text(s, &format!("{}{}", &sec.title[..1], &lower[1..]), rect(t.x, t.y, 60.0, t.h), l.text, 15.0, Align::Left));
                let sub = sec.subtitle.to_lowercase().replace("//", "/");
                let sub = format!("{}{}", &sec.subtitle[..1], &sub[1..]);
                styled(s, Style::REGULAR, |s| theme::text(s, &sub, rect(t.x + 60.0, t.y, t.w - 60.0, t.h), l.text_dim, 9.5, Align::Left));
            }
        }
        for (text, r) in CAPTIONS {
            let t = if l.terminal() { format!("{}:", text.to_lowercase()) } else { text.to_string() };
            styled(s, regular_on_flat, |s| theme::text(s, &t, r, l.text_dim, if l.flat() { 9.5 } else { 10.0 }, Align::Left));
        }
        // a thin rule between the AUTOGAIN and DELTA pairs, so each caption reads with its own switch
        s.fill_rect(rect(172.0, 581.0, 1.0, 26.0), l.text_dim.with_alpha(0.35), l.text_dim.with_alpha(0.35), true);

        // the readout boxes and their labels
        let colours = self.readout_colours(l);
        for (i, name) in ["LOUDNESS", "CREST", "LATENCY"].iter().enumerate() {
            let b = rect(READOUTS.x + 150.0 * i as f32, 10.0, 142.0, 52.0);
            match l.family {
                theme::Family::Neon => {
                    let path = openplugin::dri::goodlookindri::retro::chamfer(b, 8.0, false);
                    s.fill_poly(path.clone(), Color(0xff020407), Color(0xff020407));
                    openplugin::dri::goodlookindri::retro::glow_stroke(s, &path, colours[i].with_alpha(0.6), 1.0, 0.4, true, true);
                }
                theme::Family::Terminal => theme::terminal_frame(s, l, b, colours[i], ""),
                theme::Family::Flat => theme::card(s, l, b, 8.0),
            }
            let t = if l.terminal() { name.to_lowercase() } else { name.to_string() };
            theme::text(s, &t, rect(b.x + 10.0, b.y + 4.0, b.w - 20.0, 12.0), l.text_dim, 9.0, Align::Left);
        }

        for w in self.well_rows_for(l).iter() {
            w.paint_static(s, l);
        }
    }

    fn readout_colours(&self, l: &Look) -> [Color; 3] {
        [l.slow, l.fast, if l.flat() { l.text_dim } else { l.main }]
    }

    /// The wells with the look's row colours (the gain-reduction rows are the slow and fast colours).
    fn well_rows_for(&self, l: &Look) -> [Well; 3] {
        let mut w = self.wells;
        w[1].rows[0].colour = Some(l.slow);
        w[1].rows[1].colour = Some(l.fast);
        w
    }

    fn paint_live(&self, s: &mut Scene) {
        let l = self.look();
        self.paint_readouts(s, l);
        if !self.waterfall_open {
            // under the waterfall these are hidden: not painted
            for w in self.well_rows_for(l).iter() {
                w.paint_live(s, l);
            }
            // the make-up autogain is applying now, under its caption
            let ag = if self.auto_gain.abs() < 0.05 { 0.0 } else { self.auto_gain };
            let t = format!("{}{:.1} dB", if ag >= 0.05 { "+" } else { "" }, ag);
            theme::text(s, &t, AUTO_GAIN_TEXT, if self.on(params::AUTO_GAIN) { l.main } else { l.text_dim }, if l.terminal() { 10.0 } else { 9.5 }, Align::Left);
        }

        if self.waterfall_open {
            if self.show_3d {
                self.spectral.paint(s, l, WATERFALL, true);
            } else {
                self.history.paint(s, l, WATERFALL, self.values[params::THRESHOLD], true);
            }
        }
    }

    /// The cached layer: the backdrop image, the controls, the look switch and the waterfall button.
    /// Repainted when a control or the look changes, not every tick.
    fn paint_layer(&self, s: &mut Scene, backdrop: &Arc<Image>) {
        let l = self.look();
        s.image(backdrop, rect(0.0, 0.0, WIDTH as f32, HEIGHT as f32), 1.0);
        self.paint_controls(s, l);
        let names: Vec<&str> = theme::SKIN_NAMES.to_vec();
        key_bank(s, l, SKIN_SWITCH, &names, self.skin as i32, if l.flat() { l.main } else { l.slow });
        key_bank(s, l, WATERFALL_BUTTON, &["WATERFALL"], if self.waterfall_open { 0 } else { -1 }, if l.flat() { l.main } else { l.fast });
        if self.waterfall_open {
            // the waterfall's frame, axes and legend; its data is live. Everything below the header is covered
            // first, so no section's edge shows round the frame.
            theme::backdrop(s, l, rect(0.0, WATERFALL.y, WIDTH as f32, HEIGHT as f32 - WATERFALL.y));
            waterfall::frame(s, l, WATERFALL, if self.show_3d { "[ WATERFALL 3D ]" } else { "[ WATERFALL ]" });
            if self.show_3d {
                self.spectral.paint(s, l, WATERFALL, false);
            } else {
                self.history.paint(s, l, WATERFALL, self.values[params::THRESHOLD], false);
            }
            key_bank(s, l, VIEW_KEYS, &["3D", "2D"], if self.show_3d { 0 } else { 1 }, if l.flat() { l.main } else { l.slow });
        }
    }

    /// What the cached layer shows, hashed: the look, the values, and the controls' hover, press and focus.
    fn layer_key(&self) -> u64 {
        let ids = [self.controls.hovered(), self.controls.pressed(), self.controls.focused()].map(|c| c.map_or(u64::MAX, |id| id as u64));
        let parts = [self.skin as u64, u64::from(self.waterfall_open), u64::from(self.show_3d)].into_iter().chain(ids).chain(self.values.iter().map(|v| u64::from(v.to_bits())));
        parts.fold(0xcbf2_9ce4_8422_2325u64, |h, v| (h ^ v).wrapping_mul(0x0100_0000_01b3))
    }

    /// The backdrop, plates, captions and unlit lamps, rasterised once per look and scale (the SDK canvas
    /// caches one layer, and the controls on it change far more often than these).
    fn backdrop(&mut self, scale: f32) -> Arc<Image> {
        if let Some((skin, bits, img)) = &self.backdrop
            && *skin == self.skin
            && *bits == scale.to_bits()
        {
            return img.clone();
        }
        let (w, h) = ((WIDTH as f32 * scale).round() as usize, (HEIGHT as f32 * scale).round() as usize);
        draw::set_knob_scale(scale);
        openplugin::dri::goodlookindri::hardware::set_device_scale(scale);
        let mut scene = Scene::new();
        font::begin(self.look().terminal(), scale);
        self.paint_static(&mut scene);
        font::replace_text(&mut scene);
        let mut fb = goodlookindri_shell::Framebuffer::new(w, h);
        fb.clear(self.look().background);
        fb.replay(&scene, scale);
        let px: Vec<u32> = fb.pixels.iter().map(|p| p | 0xff00_0000).collect();
        let img = Arc::new(Image::new(w as u32, h as u32, px));
        self.backdrop = Some((self.skin, scale.to_bits(), img.clone()));
        img
    }

    fn paint_readouts(&self, s: &mut Scene, l: &Look) {
        let colours = self.readout_colours(l);
        let values = [self.loudness, self.crest, self.latency_ms];
        let units = [self.loudness_unit(), "dB", "ms"];
        for i in 0..3 {
            let b = rect(READOUTS.x + 150.0 * i as f32, 10.0, 142.0, 52.0);
            theme::text(s, units[i], rect(b.x + 10.0, b.bottom() - 18.0, b.w - 20.0, 14.0), l.text_dim, 9.0, Align::Right);
            let v = values[i];
            let text = if v < -99.0 { "--".to_string() } else { format!("{v:.1}") };
            let number = rect(b.x + 10.0, b.y + 16.0, b.w - 20.0 - 34.0, b.h - 16.0);
            match l.family {
                theme::Family::Neon => well::digital_value(s, pt(b.x + 10.0, b.y + 20.0), 22.0, v, 5, colours[i]),
                theme::Family::Terminal => theme::label(s, l, &text, number, colours[i], 22.0, Align::Left),
                theme::Family::Flat => styled(s, Style::UNTRACKED, |s| theme::text(s, &text, number, if v < -99.0 { l.text_dim } else { l.text }, 24.0, Align::Left)),
            }
        }
    }

    fn paint_controls(&self, s: &mut Scene, l: &Look) {
        let slow_on = self.on(params::SLOW_ON);
        let fast_on = self.on(params::FAST_ON);
        for c in self.controls.iter() {
            let (x, y, w, h) = c.area.bounds();
            let r = rect(x, y, w, h);
            let group = group_of(c.param);
            let acc = theme::accent(l, group);
            match c.kind {
                ControlKind::Knob => {
                    let active = match group {
                        Group::Slow => slow_on,
                        Group::Fast => fast_on,
                        Group::Main => true,
                    };
                    let Some((_, item)) = self.design.iter().find(|(d, _)| *d == c.param) else { continue };
                    knob(s, l, r, item, c.normalized(), &PARAMS[c.param].format(c.value()), acc, active);
                }
                ControlKind::Toggle => toggle(s, l, r, c.is_on(), c.pressed(), acc),
                ControlKind::KeyBank { .. } => key_bank(s, l, r, key_names(PARAMS[c.param].id), c.selected_key() as i32, acc),
                _ => {}
            }
            if c.focused() {
                s.stroke_round(r.expanded(2.0), 6.0, acc.with_alpha(0.8), 1.5);
            }
        }
    }

    fn handle_click(&mut self, x: f32, y: f32) -> bool {
        if inside(SKIN_SWITCH, x, y) {
            let i = ((x - SKIN_SWITCH.x) / SKIN_SWITCH.w * 4.0) as i32;
            self.set_skin(Skin::from_index(i), true);
            return true;
        }
        if inside(WATERFALL_BUTTON, x, y) {
            self.set_waterfall_open(!self.waterfall_open);
            return true;
        }
        if self.waterfall_open && inside(WATERFALL, x, y) {
            if inside(VIEW_KEYS, x, y) {
                self.show_3d = x < VIEW_KEYS.x + VIEW_KEYS.w * 0.5;
                self.damage.add_all();
            }
            return true; // the controls under the waterfall do not take clicks
        }
        false
    }

    fn sync(&mut self) {
        if !self.controls.take_changed().is_empty() {
            self.damage.add_all();
        }
    }
}

// ---- controls, drawn in the look (the JUCE editor's NeonKnob, NeonToggle and KeyBank) ----

#[allow(clippy::too_many_arguments)]
fn knob(s: &mut Scene, l: &Look, r: Rect, design: &Item, proportion: f32, value: &str, acc: Color, active: bool) {
    let label_area = rect(r.x, r.y, r.w, 16.0);
    let value_area = rect(r.x, r.bottom() - 18.0, r.w, 18.0);
    let body = rect(r.x, r.y + 16.0, r.w, r.h - 34.0);
    let side = body.w.min(body.h) - if l.neon() { 4.0 } else { 14.0 };
    let dial = rect(body.x + (body.w - side) * 0.5, body.y + (body.h - side) * 0.5, side, side);
    let c = acc.with_alpha(if active { 1.0 } else { 0.4 });

    match l.family {
        theme::Family::Neon => theme::label(s, l, &design.label, label_area, if active { c } else { l.text_dim }, design.font_size, Align::Centre),
        theme::Family::Terminal => theme::label(s, l, &design.label, label_area, if active { c } else { l.text_dim }, 10.0, Align::Centre),
        theme::Family::Flat => theme::label(s, l, &design.label, label_area, if active { l.text_dim } else { l.text_dim.with_alpha(0.5) }, 9.5, Align::Centre),
    }

    let mut item = design.clone();
    if !l.knob_style.is_empty() {
        item.style = l.knob_style.to_string();
    }
    item.colour = format!("#{:06X}", acc.0 & 0x00ff_ffff);
    draw::set_knob_floor(l.panel_bottom);
    draw::knob(s, dial, f64::from(proportion), &item, active, l.skin == Skin::Modern);
    if item.style == "flat_Arc" && proportion > 0.86 {
        // GoodLookin's Arc style paints its last 14 % of travel red, a warning a clean look does not want
        // (Mix at 100 % is not a fault): repaint that stretch in the accent, on the toolkit's own geometry.
        let pi = std::f32::consts::PI;
        let rad = dial.w.min(dial.h) * 0.5;
        let (lo, hi) = (-0.8 * pi, 0.8 * pi);
        let split = lo + (hi - lo) * 0.86;
        let a = (proportion * 1.6 - 0.8) * pi;
        let colour = if active { acc } else { Color(0xff697170).with_alpha(0.55) };
        s.stroke_arc(dial.center(), rad * 0.84, split - pi * 0.5, a - pi * 0.5, colour, rad * 0.17 + 0.6);
    }

    match l.family {
        theme::Family::Neon => {
            // value in a dark slot with a neon underline
            let w = value_area.w.min(84.0);
            let slot = rect(value_area.x + (value_area.w - w) * 0.5, value_area.y + 1.0, w, 16.0);
            s.fill_round(slot, 2.0, Color(0xff020407), Color(0xff020407), true);
            s.line(pt(slot.x + 3.0, slot.bottom()), pt(slot.right() - 3.0, slot.bottom()), c.with_alpha(0.6), 1.0);
            styled(s, Style::MONO, |s| theme::text(s, value, slot, if active { l.text } else { l.text_dim }, 10.5, Align::Centre));
        }
        theme::Family::Terminal => theme::label(s, l, value, value_area, if active { c } else { l.text_dim }, 11.0, Align::Centre),
        theme::Family::Flat => styled(s, Style::UNTRACKED, |s| theme::text(s, value, value_area, if active { l.text } else { l.text_dim }, 12.5, Align::Centre)),
    }
}

/// The gap between neon keys in a bank.
const NEON_GAP: f32 = 4.0;

/// A neon key as the JUCE build's GoodLookinUI drew it: a dark chamfered pad inside the key, a neon tube round it,
/// the label in the key's own size (JUCE `FontOptions (min (h * 0.42, 13), bold)`, here at least 8 pt).
fn neon_key(s: &mut Scene, r: Rect, text: &str, colour: Color, lit: bool, down: bool) {
    let face = r.translated(0.0, if down { 2.0 } else { 0.0 });
    let path = openplugin::dri::goodlookindri::retro::chamfer(face.reduced(2.0, 2.0), face.h * 0.3, false);
    s.fill_poly(path.clone(), Color(0xff03_0608), Color(0xff03_0608));
    if lit {
        s.fill_poly(path.clone(), colour.with_alpha(0.2), colour.with_alpha(0.2));
    }
    openplugin::dri::goodlookindri::retro::glow_stroke(s, &path, if lit { colour } else { colour.with_alpha(0.4) }, 1.3, if lit { 1.0 } else { 0.15 }, true, true);
    // JUCE's Colour::brighter (0.85): a share 0.85 / 1.85 of the way to white
    let ink = if lit { colour.mix(Color(0xffff_ffff), 0.85 / 1.85) } else { colour.with_alpha(0.6) };
    // JUCE's size, floored at 8 pt, the smallest readable (its 22-point ON/OFF keys came to 7.7)
    styled(s, Style::UNTRACKED, |s| theme::text(s, text, face, ink, (face.h * 0.42).clamp(8.0, 13.0), Align::Centre));
}

fn toggle(s: &mut Scene, l: &Look, r: Rect, on: bool, down: bool, acc: Color) {
    match l.family {
        theme::Family::Neon => neon_key(s, r.reduced(2.0, 2.0), if on { "ON" } else { "OFF" }, acc, on, down),
        theme::Family::Terminal => {
            // inverse video when on: [ ON ] on a phosphor block
            let b = r.reduced(4.0, 3.0);
            if on {
                let f = acc.with_alpha(if down { 0.7 } else { 1.0 });
                s.fill_rect(b, f, f, true);
            }
            s.stroke_round(b, 0.0, acc.with_alpha(if on { 1.0 } else { 0.5 }), 1.0);
            theme::label(s, l, if on { "[ ON ]" } else { "[ OFF ]" }, b, if on { l.background } else { acc.with_alpha(0.7) }, 11.0, Align::Centre);
        }
        theme::Family::Flat => {
            // pill switch: track in the accent when on, a white thumb
            let track = rect(r.right() - 40.0, r.y + (r.h - 22.0) * 0.5, 40.0, 22.0);
            let tc = if on { acc } else { l.track_off };
            s.fill_round(track, 11.0, tc, tc, true);
            let cx = if on { track.right() - 11.0 } else { track.x + 11.0 };
            let thumb = rect(cx - 9.0, track.y + 2.0, 18.0, 18.0);
            s.shadow_ellipse(thumb.translated(0.0, 1.0), 1.5, Color(0x33000000));
            s.fill_ellipse_solid(thumb, Color(0xffffffff));
            theme::text(s, if on { "ON" } else { "OFF" }, rect(r.x, r.y, r.w - 40.0 - 6.0, r.h), if on { l.text } else { l.text_dim }, 10.0, Align::Right);
        }
    }
}

/// A bank of keys: neon keys on cyber, a segmented control on the flat looks, [KEY] cells on matrix.
/// `selected` -1 lights none.
fn key_bank(s: &mut Scene, l: &Look, r: Rect, names: &[&str], selected: i32, acc: Color) {
    let b = r.reduced(2.0, 2.0);
    let n = names.len().max(1);
    let size = (b.h * 0.42).min(11.0);
    match l.family {
        theme::Family::Neon => {
            let w = (b.w - NEON_GAP * (n as f32 - 1.0)) / n as f32;
            for (i, name) in names.iter().enumerate() {
                neon_key(s, rect(b.x + i as f32 * (w + NEON_GAP), b.y, w, b.h), name, acc, i as i32 == selected, false);
            }
        }
        theme::Family::Terminal => {
            let w = b.w / n as f32;
            for (i, name) in names.iter().enumerate() {
                let cell = rect(b.x + i as f32 * w + 2.0, b.y + 1.0, w - 4.0, b.h - 2.0);
                let on = i as i32 == selected;
                let bg = if on { acc } else { l.background.with_alpha(0.92) }; // opaque cells: no rain behind the text
                s.fill_rect(cell, bg, bg, true);
                s.stroke_round(cell, 0.0, acc.with_alpha(if on { 1.0 } else { 0.35 }), 1.0);
                let t = if on { name.to_string() } else { name.to_lowercase() };
                theme::label(s, l, &t, cell, if on { l.background } else { acc.with_alpha(0.75) }, size, Align::Centre);
            }
        }
        theme::Family::Flat => {
            s.fill_round(b, 7.0, l.control_bg, l.control_bg, true);
            s.stroke_round(b.reduced(0.5, 0.5), 7.0, l.border, 1.0);
            let w = b.w / n as f32;
            for (i, name) in names.iter().enumerate() {
                let seg = rect(b.x + i as f32 * w + 2.0, b.y + 2.0, w - 4.0, b.h - 4.0);
                let on = i as i32 == selected;
                if on {
                    s.shadow_round(seg.translated(0.0, 1.0), 5.0, 2.0, Color(0x22000000));
                    s.fill_round(seg, 5.0, acc, acc, true);
                }
                theme::text(s, name, seg, if on { theme::on_accent(acc) } else { l.text_dim }, size, Align::Centre);
            }
        }
    }
}

impl Editor for DualSoneEditor {
    fn size(&self) -> (u32, u32) {
        (WIDTH, HEIGHT)
    }

    fn size_range(&self) -> SizeRange {
        SizeRange::fixed(WIDTH, HEIGHT)
    }

    fn bind(&mut self, state: Option<EditorState>) {
        self.shared = state.and_then(|s| s.downcast::<Shared>().ok());
        if let Some(sh) = self.shared.clone() {
            // the ring filled while no editor read it: that is old audio
            if let Ok(mut rx) = sh.history.lock() {
                while rx.pop().is_some() {}
            }
            // the look: the session's, else the one last chosen on this machine, which the session then keeps
            let none = -1;
            let session = sh.session_skin.load(Relaxed);
            if session >= 0 {
                self.skin = Skin::from_index(session);
            } else if let Err(theirs) = sh.session_skin.compare_exchange(none, self.skin as i32, Relaxed, Relaxed) {
                self.skin = Skin::from_index(theirs); // a state loaded meanwhile brought its own look
            }
        }
        self.damage.add_all();
    }

    fn param_changed(&mut self, index: usize, plain: f32) {
        let Some(v) = self.values.get_mut(index) else { return };
        if v.to_bits() == plain.to_bits() {
            return;
        }
        *v = plain;
        self.controls.param_changed(index, plain);
        let _ = self.controls.take_changed();
        self.damage.add_all();
    }

    fn tick(&mut self, dt: f32) {
        let Some(sh) = self.shared.clone() else { return };
        let dt = dt.clamp(0.0, 0.5);
        let rows = |lv: &crate::shared::Levels| {
            std::array::from_fn::<_, 2, _>(|c| (lv.vu[c].get(), lv.peak[c].get(), lv.value[c].get()))
        };
        for (w, lv) in [(0usize, rows(&sh.input)), (2, rows(&sh.output))] {
            for (row, v) in self.wells[w].rows.iter_mut().zip(lv) {
                (row.level, row.peak, row.number) = v;
            }
        }
        self.slow.update(sh.slow_gr.get(), dt);
        self.fast.update(sh.fast_gr.get(), dt);
        for (row, d) in self.wells[1].rows.iter_mut().zip([&self.slow, &self.fast]) {
            row.level = d.shown;
            row.peak = d.deep;
            row.number = d.shown;
        }
        for w in 0..3 {
            let now = self.wells[w].shown();
            if now != self.shown_wells[w] {
                self.shown_wells[w] = now;
                if !self.waterfall_open {
                    self.damage.add(damage(self.wells[w].bounds));
                }
            }
        }

        // crest below -99 is "not measured" (silence, no context yet) and shows dashes; a measured crest shows from 0 up
        let raw_crest = sh.crest.get();
        let crest = if raw_crest < -99.0 { raw_crest } else { raw_crest.max(0.0) };
        let loudness = sh.loudness.get();
        let rate = sh.sample_rate.get().max(1.0);
        let latency = sh.latency_samples.load(Relaxed) as f32 * 1000.0 / rate; // changes on prepare, also in silence
        if (loudness - self.loudness).abs() >= 0.05 || (crest - self.crest).abs() >= 0.05 || (latency - self.latency_ms).abs() >= 0.05 {
            self.loudness = loudness;
            self.crest = crest;
            self.latency_ms = latency;
            self.damage.add(damage(READOUTS));
        }
        let ag = sh.auto_gain_db.get();
        if (ag - self.auto_gain).abs() >= 0.05 {
            self.auto_gain = ag;
            self.damage.add(damage(AUTO_GAIN_TEXT));
        }

        // nothing new (a host that stops processing on stop): the open waterfall is not redrawn
        if self.update_waterfall(&sh) && self.waterfall_open {
            // one rectangle over the readouts and the waterfall: the canvas replays the live scene once per rectangle
            self.damage.add(DamageRect::new(16.0, 8.0, 968.0, 616.0));
        }

        // a state loaded while the editor is open (session, preset) brings its own look; one without keeps this one
        let saved = sh.session_skin.load(Relaxed);
        if saved < 0 {
            let _ = sh.session_skin.compare_exchange(saved, self.skin as i32, Relaxed, Relaxed);
        } else if Skin::from_index(saved) != self.skin {
            self.set_skin(Skin::from_index(saved), false);
        }
    }

    fn damage(&mut self) -> Option<Vec<DamageRect>> {
        self.sync();
        self.damage.pending().map(<[DamageRect]>::to_vec)
    }

    fn render(&mut self, scale: f32) -> Frame<'_> {
        self.sync();
        let key = self.layer_key();
        font::begin(self.look().terminal(), scale);
        // The canvas repaints its cached layer only for a new key or scale: build that scene only then.
        let mut layer = Scene::new();
        if self.layer_for != Some((key, scale.to_bits())) {
            let backdrop = self.backdrop(scale);
            self.paint_layer(&mut layer, &backdrop);
            font::replace_text(&mut layer);
            self.layer_for = Some((key, scale.to_bits()));
        }
        let mut live = Scene::new();
        self.paint_live(&mut live);
        font::replace_text(&mut live);
        let damage = self.damage.pending();
        let frame = self.canvas.frame_damaged(scale, key, |dl| dl.append(layer), |dl| dl.append(live), damage);
        self.damage.clear();
        frame
    }

    fn modifiers_changed(&mut self, modifiers: Modifiers) {
        self.controls.set_modifiers(modifiers);
    }

    fn mouse_down(&mut self, x: f32, y: f32, clicks: u32) {
        if self.handle_click(x, y) {
            return;
        }
        self.controls.mouse_down(x, y, clicks);
        self.damage.add_all();
        self.sync();
    }

    fn mouse_move(&mut self, x: f32, y: f32) {
        // the open waterfall covers the controls: they lose the hover instead of reacting under it
        let (x, y) = if self.waterfall_open && inside(WATERFALL, x, y) { (-1.0, -1.0) } else { (x, y) };
        let before = (self.controls.hovered(), self.controls.pressed());
        self.controls.mouse_move(x, y);
        if (self.controls.hovered(), self.controls.pressed()) != before {
            self.damage.add_all();
        }
        self.sync();
    }

    fn mouse_up(&mut self, x: f32, y: f32) {
        self.controls.mouse_up(x, y);
        self.damage.add_all();
        self.sync();
    }

    fn wheel(&mut self, x: f32, y: f32, dy: f32) {
        if self.waterfall_open && inside(WATERFALL, x, y) {
            return;
        }
        self.controls.wheel(x, y, dy);
        self.sync();
    }

    fn wants_keys(&self) -> bool {
        self.controls.wants_keys()
    }

    fn key_down(&mut self, key: Key, modifiers: Modifiers) -> bool {
        if self.waterfall_open {
            return false; // the controls are covered: a focused one must not move unseen, so the host gets the key
        }
        let r = self.controls.key_down(key, modifiers);
        self.damage.add_all();
        self.sync();
        r
    }

    fn key_up(&mut self, key: Key, modifiers: Modifiers) -> bool {
        self.controls.key_up(key, modifiers)
    }

    fn focus_changed(&mut self, focused: bool) {
        if !focused {
            self.controls.release_keys();
        }
    }

    fn take_text_edit(&mut self) -> Option<TextEdit> {
        self.controls.take_text_edit()
    }

    fn text_edit_commit(&mut self, text: &str) -> bool {
        let r = self.controls.text_edit_commit(text);
        self.sync();
        r
    }

    fn text_edit_cancel(&mut self) {
        self.controls.text_edit_cancel();
    }

    /// The controls, then the looks and the waterfall (not host parameters, so not in the control set).
    fn accessibility_nodes(&self) -> Vec<AccessNode> {
        let mut nodes = self.controls.accessibility_nodes();
        for (i, name) in theme::SKIN_NAMES.iter().enumerate() {
            let w = SKIN_SWITCH.w / 4.0;
            let on = self.skin as usize == i;
            nodes.push(AccessNode {
                label: format!("Look {}", name.to_lowercase()),
                value: if on { "selected" } else { "" }.into(),
                role: AccessRole::Switch,
                on,
                rect: DamageRect::new(SKIN_SWITCH.x + w * i as f32, SKIN_SWITCH.y, w, SKIN_SWITCH.h),
                focused: false,
                enabled: true,
            });
        }
        nodes.push(AccessNode {
            label: "Waterfall".into(),
            value: if self.waterfall_open { "open" } else { "closed" }.into(),
            role: AccessRole::Switch,
            on: self.waterfall_open,
            rect: DamageRect::new(WATERFALL_BUTTON.x, WATERFALL_BUTTON.y, WATERFALL_BUTTON.w, WATERFALL_BUTTON.h),
            focused: false,
            enabled: true,
        });
        nodes
    }

    fn accessibility_action(&mut self, node: usize, action: AccessAction) -> bool {
        let n = self.controls.accessibility_nodes().len();
        if node >= n {
            if action != AccessAction::Press {
                return false;
            }
            match node - n {
                i @ 0..4 => self.set_skin(Skin::from_index(i as i32), true),
                4 => self.set_waterfall_open(!self.waterfall_open),
                _ => return false,
            }
            return true;
        }
        let r = self.controls.accessibility_action(node, action);
        self.sync();
        r
    }

    fn accessibility_range(&self, node: usize) -> Option<AccessRange> {
        self.controls.accessibility_range(node)
    }

    fn accessibility_set_value(&mut self, node: usize, value: f64) -> bool {
        let r = self.controls.accessibility_set_value(node, value);
        self.sync();
        r
    }

    fn accessibility_focus(&mut self, node: usize) -> bool {
        self.controls.accessibility_focus(node)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::dsp::history::HistoryPoint;
    use openplugin::dri::goodlookindri::scene::Cmd;

    /// The visible texts of `s`, as the boxes of their ink: the glitch title's offset copies (3.2 points apart, 4 px
    /// once rounded) counted once, the faint
    /// ones (glow halos, the Matrix rain) left out.
    fn texts(s: &Scene) -> Vec<Rect> {
        let mut out: Vec<Rect> = Vec::new();
        for c in &s.cmds {
            let Cmd::Image { img, dest, .. } = c else { continue };
            if !font::audit::is_text(img) || img.px.iter().all(|p| p >> 24 < 77) {
                continue;
            }
            let copy = out.iter().any(|o| (o.w - dest.w).abs() < 0.5 && (o.h - dest.h).abs() < 0.5 && (o.x - dest.x).abs() <= 4.5 && (o.y - dest.y).abs() <= 4.5);
            if !copy {
                out.push(*dest);
            }
        }
        out
    }

    fn overlap(a: &Rect, b: &Rect) -> bool {
        a.right().min(b.right()) - a.x.max(b.x) > 1.0 && a.bottom().min(b.bottom()) - a.y.max(b.y) > 1.0
    }

    /// Everything the editor paints, closed or open, with its text drawn.
    fn paint_all(e: &DualSoneEditor) -> Scene {
        font::begin(e.look().terminal(), 1.0);
        let mut s = Scene::new();
        e.paint_static(&mut s);
        e.paint_layer(&mut s, &Arc::new(Image::new(1, 1, vec![0u32])));
        e.paint_live(&mut s);
        font::replace_text(&mut s);
        s
    }

    /// The open waterfall alone: its frame, axes, legend, data and view keys.
    fn paint_waterfall(e: &DualSoneEditor) -> Scene {
        let l = e.look();
        let mut s = Scene::new();
        waterfall::frame(&mut s, l, WATERFALL, if e.show_3d { "[ WATERFALL 3D ]" } else { "[ WATERFALL ]" });
        for live in [false, true] {
            if e.show_3d {
                e.spectral.paint(&mut s, l, WATERFALL, live);
            } else {
                e.history.paint(&mut s, l, WATERFALL, e.values[params::THRESHOLD], live);
            }
        }
        key_bank(&mut s, l, VIEW_KEYS, &["3D", "2D"], 0, l.slow);
        font::replace_text(&mut s);
        s
    }

    /// Text audit (plugin-qa): in every look, closed and in both waterfall views, no two texts overlap, none
    /// leaves the window, none is under 8 pt, and every key's label stays inside its key's outline.
    #[test]
    fn text_is_whole_apart_and_readable() {
        let _one = font::audit::ONE_AT_A_TIME.lock();
        let mut e = DualSoneEditor::new(EditorHost::detached());
        for i in 0..3000 {
            let level = -30.0 + 10.0 * (i as f32 * 0.01).sin();
            e.history.add(HistoryPoint { in_peak: level + 6.0, in_rms: level, out_peak: level + 3.0, out_rms: level - 3.0, slow_gr: -4.0, fast_gr: -2.0 });
        }
        let column: Vec<f32> = (0..waterfall::COLUMNS).map(|c| -40.0 - c as f32 * 0.2).collect();
        for _ in 0..waterfall::DEPTH {
            e.spectral.add(&column, &column, -4.0, -6.0);
        }
        let mut problems = Vec::new();
        for skin in theme::SKINS {
            e.set_skin(skin, false);
            let name = theme::SKIN_NAMES[skin as usize];
            for (view, open, three_d) in [("closed", false, true), ("3D", true, true), ("2D", true, false)] {
                e.set_waterfall_open(open);
                e.set_waterfall_3d(three_d);
                font::audit::reset();
                let mut boxes = texts(&paint_all(&e));
                if open {
                    // the waterfall covers everything below the header
                    boxes.retain(|b| b.bottom() <= WATERFALL.y);
                    boxes.extend(texts(&paint_waterfall(&e)));
                }
                for (i, a) in boxes.iter().enumerate() {
                    if a.x < 0.0 || a.y < 0.0 || a.right() > WIDTH as f32 || a.bottom() > HEIGHT as f32 {
                        problems.push(format!("{name} {view}: text at {a:?} leaves the window"));
                    }
                    for b in &boxes[i + 1..] {
                        if overlap(a, b) {
                            problems.push(format!("{name} {view}: texts at {a:?} and {b:?} overlap"));
                        }
                    }
                }
                let smallest = font::audit::smallest();
                if smallest < 8.0 {
                    problems.push(format!("{name} {view}: text at {smallest} pt"));
                }
            }

            // every key bank's labels inside their keys
            let l = e.look();
            let mut banks: Vec<(Rect, Vec<&str>)> = vec![
                (SKIN_SWITCH, theme::SKIN_NAMES.to_vec()),
                (WATERFALL_BUTTON, vec!["WATERFALL"]),
                (VIEW_KEYS, vec!["3D", "2D"]),
            ];
            for c in e.controls.iter() {
                if matches!(c.kind, ControlKind::KeyBank { .. }) {
                    let (x, y, w, h) = c.area.bounds();
                    banks.push((rect(x, y, w, h), key_names(PARAMS[c.param].id).to_vec()));
                }
            }
            for (r, names) in banks {
                font::begin(l.terminal(), 1.0);
                font::audit::reset();
                let mut s = Scene::new();
                key_bank(&mut s, l, r, &names, 0, l.slow);
                font::replace_text(&mut s);
                let b = r.reduced(2.0, 2.0);
                let n = names.len() as f32;
                // each key's outline: the neon keys' chamfered tube, the other looks' cells
                let outlines: Vec<(Rect, f32)> = (0..names.len())
                    .map(|i| match l.family {
                        theme::Family::Neon => {
                            let w = (b.w - NEON_GAP * (n - 1.0)) / n;
                            (rect(b.x + i as f32 * (w + NEON_GAP), b.y, w, b.h).reduced(2.0, 2.0), b.h * 0.3)
                        }
                        _ => (rect(b.x + i as f32 * b.w / n + 2.0, b.y, b.w / n - 4.0, b.h), 0.0),
                    })
                    .collect();
                for t in texts(&s) {
                    let centre = t.x + t.w * 0.5;
                    let Some(&(o, chamfer)) = outlines.iter().find(|(o, _)| centre >= o.x && centre <= o.right()) else { continue };
                    // a chamfered corner narrows the key above and below its straight sides
                    let inset = (chamfer - (t.y - o.y)).max(chamfer - (o.bottom() - t.bottom())).max(0.0);
                    if t.x < o.x + inset - 0.5 || t.right() > o.right() - inset + 0.5 || t.y < o.y - 0.5 || t.bottom() > o.bottom() + 0.5 {
                        problems.push(format!("{name}: a label of {names:?} ({:.0} x {:.0}) leaves its key ({:.0} x {:.0}, corners {chamfer:.1})", t.w, t.h, o.w, o.h));
                    }
                }
            }
        }
        assert!(problems.is_empty(), "{}", problems.join("\n"));
    }
}
