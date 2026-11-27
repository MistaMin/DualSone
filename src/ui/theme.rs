//! Four looks over the same layout and controls, in three families (as the JUCE editor's Theme.h):
//!   neon     - Cyber: near-black glass, neon cyan (slow), hot magenta (fast), acid yellow (main), glow, scanlines;
//!   flat     - Modern (light) and Dark (dark grey): cards, hairlines, flat_Arc knobs, segmented controls;
//!   terminal - Matrix: phosphor green on black, digital rain, bracketed terminal frames, dot lamps.
//! Drawing comes from GoodLookin DRI (knobs, neon keys, glow strokes, chamfers, scanlines). DRI has one
//! face (Source Sans Pro Semibold), so the terminal look is not monospaced and headings are semibold.

use super::font::{Style, styled};
use openplugin::dri::goodlookindri::color::Color;
use openplugin::dri::goodlookindri::retro;
use openplugin::dri::goodlookindri::scene::{Blend, Paint, Point, Rect, Scene, Shape, Stops};

/// Index order is the saved value (sessions and the machine default): append, never reorder.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Skin {
    Cyber = 0,
    Modern = 1,
    Dark = 2,
    Matrix = 3,
}

pub const SKINS: [Skin; 4] = [Skin::Cyber, Skin::Modern, Skin::Dark, Skin::Matrix];
pub const SKIN_NAMES: [&str; 4] = ["CYBER", "MODERN", "DARK", "MATRIX"];

impl Skin {
    pub fn from_index(i: i32) -> Self {
        SKINS[i.clamp(0, 3) as usize]
    }
}

#[derive(Clone, Copy, PartialEq, Eq)]
pub enum Family {
    Neon,
    Flat,
    Terminal,
}

#[derive(Clone, Copy)]
pub struct LampPair {
    pub lit: Color,
    pub dim: Color,
}

pub struct Look {
    pub skin: Skin,
    pub family: Family,
    pub background: Color,
    pub background_hi: Color,
    pub panel_top: Color,
    pub panel_bottom: Color,
    pub border: Color,
    pub shadow: Color,
    /// segmented control / switch backgrounds (flat)
    pub control_bg: Color,
    pub track_off: Color,
    pub text: Color,
    pub text_dim: Color,
    /// section accents
    pub main: Color,
    pub slow: Color,
    pub fast: Color,
    /// level meter zones
    pub lamp_low: LampPair,
    pub lamp_mid: LampPair,
    pub lamp_high: LampPair,
    /// unlit lamp (flat); neon and terminal dim the lit colour
    pub lamp_off: Color,
    /// "" = the design file's style
    pub knob_style: &'static str,
}

impl Look {
    pub fn glow(&self) -> bool {
        self.family != Family::Flat
    }
    pub fn terminal(&self) -> bool {
        self.family == Family::Terminal
    }
    pub fn neon(&self) -> bool {
        self.family == Family::Neon
    }
    pub fn flat(&self) -> bool {
        self.family == Family::Flat
    }
}

const fn c(v: u32) -> Color {
    Color(v)
}

const fn pair(lit: u32, dim: u32) -> LampPair {
    LampPair { lit: Color(lit), dim: Color(dim) }
}

static CYBER: Look = Look {
    skin: Skin::Cyber,
    family: Family::Neon,
    background: c(0xff05060a),
    background_hi: c(0xff0b1018),
    panel_top: c(0xff0a111c),
    panel_bottom: c(0xff04070c),
    border: c(0xff19e6ff),
    shadow: c(0x00000000),
    control_bg: c(0xff020407),
    track_off: c(0xff0a2730),
    text: c(0xffe6f7ff),
    text_dim: c(0xff5d7380),
    main: c(0xfff9f002),
    slow: c(0xff19e6ff),
    fast: c(0xffff2bd6),
    lamp_low: pair(0xff19e6ff, 0xff0a2730),
    lamp_mid: pair(0xfff9f002, 0xff353306),
    lamp_high: pair(0xffff2bd6, 0xff3d0f30),
    lamp_off: c(0xff0a2730),
    knob_style: "",
};

static MODERN: Look = Look {
    skin: Skin::Modern,
    family: Family::Flat,
    background: c(0xffeef0f3),
    background_hi: c(0xfff5f6f8),
    panel_top: c(0xffffffff),
    panel_bottom: c(0xffffffff),
    border: c(0xffe1e4e9),
    shadow: c(0x12000000),
    control_bg: c(0xfff1f3f6),
    track_off: c(0xffd5d9e0),
    text: c(0xff1c1f26),
    text_dim: c(0xff6b7280),
    main: c(0xff2b2f38),
    slow: c(0xff2f6bff),
    fast: c(0xffff5a36),
    lamp_low: pair(0xff2f6bff, 0xffe6e9ee),
    lamp_mid: pair(0xfff5a524, 0xffe6e9ee),
    lamp_high: pair(0xffe5484d, 0xffe6e9ee),
    lamp_off: c(0xffe6e9ee),
    knob_style: "flat_Arc",
};

static DARK: Look = Look {
    skin: Skin::Dark,
    family: Family::Flat,
    background: c(0xff1b1d21),
    background_hi: c(0xff1f2125),
    panel_top: c(0xff26292e),
    panel_bottom: c(0xff26292e),
    border: c(0xff353941),
    shadow: c(0x55000000),
    control_bg: c(0xff1e2024),
    track_off: c(0xff474c55),
    text: c(0xffe9ebee),
    text_dim: c(0xff9aa1ab),
    main: c(0xffd5d9df),
    slow: c(0xff4d8dff),
    fast: c(0xffff6b4a),
    lamp_low: pair(0xff4d8dff, 0xff383c44),
    lamp_mid: pair(0xfff5b13d, 0xff383c44),
    lamp_high: pair(0xffef5a5f, 0xff383c44),
    lamp_off: c(0xff383c44),
    knob_style: "flat_Arc",
};

static MATRIX: Look = Look {
    skin: Skin::Matrix,
    family: Family::Terminal,
    background: c(0xff010603),
    background_hi: c(0xff021008),
    panel_top: c(0xff010a04),
    panel_bottom: c(0xff000502),
    border: c(0xff00ff41),
    shadow: c(0x00000000),
    control_bg: c(0xff000000),
    track_off: c(0xff06301a),
    text: c(0xffc8ffd4),
    text_dim: c(0xff2f8a4a),
    main: c(0xffc8ffd4),
    slow: c(0xff00ff41),
    fast: c(0xffb4ff00),
    lamp_low: pair(0xff00ff41, 0xff06301a),
    lamp_mid: pair(0xffb4ff00, 0xff253306),
    lamp_high: pair(0xffeaffef, 0xff1c3324),
    lamp_off: c(0xff06301a),
    knob_style: "flat_Led",
};

pub fn look(skin: Skin) -> &'static Look {
    match skin {
        Skin::Cyber => &CYBER,
        Skin::Modern => &MODERN,
        Skin::Dark => &DARK,
        Skin::Matrix => &MATRIX,
    }
}

/// The section's accent: slow, fast or main.
#[derive(Clone, Copy, PartialEq, Eq)]
pub enum Group {
    Main,
    Slow,
    Fast,
}

pub fn accent(l: &Look, g: Group) -> Color {
    match g {
        Group::Main => l.main,
        Group::Slow => l.slow,
        Group::Fast => l.fast,
    }
}

/// Readable text on an accent fill.
pub fn on_accent(accent: Color) -> Color {
    if accent.perceived_brightness() > 0.6 { Color(0xff111316) } else { Color(0xffffffff) }
}

// ---- geometry and text ----

pub fn rect(x: f32, y: f32, w: f32, h: f32) -> Rect {
    Rect::new(x, y, w, h)
}

pub fn pt(x: f32, y: f32) -> Point {
    Point::new(x, y)
}

#[derive(Clone, Copy, PartialEq, Eq)]
pub enum Align {
    Left,
    Centre,
    Right,
}

/// JUCE font heights include ascent and descent; DRI sizes are the em. This keeps the JUCE layout's
/// text the same visual size.
pub const FONT: f32 = 0.92;

pub fn text_width(s: &str, size: f32) -> f32 {
    super::font::width(s, size * FONT)
}

/// Text in `r`, vertically centred, aligned as `align`.
pub fn text(scene: &mut Scene, s: &str, r: Rect, colour: Color, size: f32, align: Align) {
    if s.is_empty() {
        return;
    }
    let size = size * FONT;
    let y = r.y + r.h * 0.5;
    match align {
        Align::Centre => scene.text(pt(r.x + r.w * 0.5, y), s, colour, size, true),
        Align::Left => scene.text(pt(r.x, y), s, colour, size, false),
        Align::Right => {
            let w = super::font::width(s, size);
            scene.text(pt(r.right() - w, y), s, colour, size, false)
        }
    }
}

/// Text; glowing looks add a soft halo under the crisp text.
pub fn label(scene: &mut Scene, l: &Look, s: &str, r: Rect, colour: Color, size: f32, align: Align) {
    if l.glow() {
        let halo = colour.with_alpha(0.25 * colour.alpha_f());
        for (dx, dy) in [(-0.8, 0.0), (0.8, 0.0), (0.0, 0.8)] {
            text(scene, s, r.translated(dx, dy), halo, size, align);
        }
    }
    text(scene, s, r, colour, size, align);
}

/// A one-pixel horizontal or vertical rule.
pub fn rule(scene: &mut Scene, a: Point, b: Point, colour: Color, width: f32) {
    scene.line(a, b, colour, width);
}

// ---- shapes ----

/// The title: glitch offset (cyber), a plain wordmark (flat), a prompt with a cursor block (terminal).
pub fn title(scene: &mut Scene, l: &Look, r: Rect) {
    match l.family {
        Family::Flat => styled(scene, Style::UNTRACKED, |s| text(s, "DualSone", r, l.text, 25.0, Align::Left)),
        Family::Terminal => label(scene, l, "> DUAL_SONE\u{2588}", r, l.slow, 22.0, Align::Left),
        Family::Neon => styled(scene, Style::tracked(0.12), |scene| {
            let s = "DUAL//SONE";
            text(scene, s, r.translated(-1.6, 0.6), l.fast.with_alpha(0.75), 27.0, Align::Left);
            text(scene, s, r.translated(1.6, -0.6), l.slow.with_alpha(0.75), 27.0, Align::Left);
            label(scene, l, s, r, l.main, 27.0, Align::Left);
        }),
    }
}

pub fn subtitle(l: &Look) -> &'static str {
    match l.family {
        Family::Flat => "Dual-engine compressor",
        Family::Terminal => "// dual-engine compressor",
        Family::Neon => "DUAL-ENGINE COMPRESSOR",
    }
}

/// "Digital rain": columns of glyphs fading down the screen (deterministic, so it caches).
fn rain(scene: &mut Scene, l: &Look, r: Rect) {
    let mut seed: u32 = 0x5eed;
    let mut next = move || {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        seed
    };
    let glyphs: Vec<char> = "0123456789ABCDEF<>/\\=+*:".chars().collect();
    let mut x = r.x + 4.0;
    while x < r.right() {
        let head = r.y + (next() % 10_000) as f32 / 10_000.0 * r.h;
        let length = 6 + (next() % 18) as i32;
        for k in 0..length {
            let y = head - k as f32 * 13.0;
            if y < r.y - 12.0 {
                break;
            }
            let fade = 1.0 - k as f32 / length as f32;
            let colour = if k == 0 { l.lamp_high.lit } else { l.slow };
            let alpha = 0.10 * fade + if k == 0 { 0.08 } else { 0.0 };
            let g = glyphs[(next() as usize) % glyphs.len()];
            styled(scene, Style::REGULAR, |s| text(s, &g.to_string(), rect(x, y, 12.0, 13.0), colour.with_alpha(alpha), 11.0, Align::Centre));
        }
        x += 14.0;
    }
}

/// Window backdrop.
pub fn backdrop(scene: &mut Scene, l: &Look, r: Rect) {
    match l.family {
        Family::Flat => scene.fill_rect(r, l.background, l.background, true),
        Family::Terminal => {
            let c = r.center();
            let reach = (r.w * r.w + r.h * r.h).sqrt() * 0.5;
            let stops = Stops::two(l.background_hi, l.background);
            scene.fill_shape(Shape::Round(r, 0.0), Paint::Radial { stops, center: c, rx: reach, ry: reach, focus: c }, 0.0, Blend::Over);
            rain(scene, l, r);
            retro::scanlines(scene, r, 0.0, 0.16, true);
        }
        Family::Neon => {
            scene.fill_rect(r, l.background_hi, l.background, true);
            let grid = l.slow.with_alpha(0.035);
            let mut x = r.x;
            while x < r.right() {
                rule(scene, pt(x + 0.5, r.y), pt(x + 0.5, r.bottom()), grid, 1.0);
                x += 24.0;
            }
            let mut y = r.y;
            while y < r.bottom() {
                rule(scene, pt(r.x, y + 0.5), pt(r.right(), y + 0.5), grid, 1.0);
                y += 24.0;
            }
            retro::scanlines(scene, r, 0.0, 0.10, true);
        }
    }
}

/// A card with a hairline and a soft shadow that follows the rounded corners (flat looks).
pub fn card(scene: &mut Scene, l: &Look, r: Rect, radius: f32) {
    if l.shadow.a() > 0 {
        scene.shadow_round(r.translated(0.0, 2.0), radius, 4.0, l.shadow);
    }
    scene.fill_round(r, radius, l.panel_top, l.panel_top, true);
    scene.stroke_round(r.reduced(0.5, 0.5), radius, l.border, 1.0);
}

/// A terminal frame: black panel, thin phosphor border with corner ticks; `tab` breaks the top edge.
pub fn terminal_frame(scene: &mut Scene, l: &Look, r: Rect, accent: Color, tab: &str) {
    scene.fill_rect(r, l.panel_bottom.with_alpha(0.92), l.panel_bottom.with_alpha(0.92), true);
    scene.stroke_round(r, 0.0, accent.with_alpha(0.45), 1.0);
    let t = 12.0;
    for (cx, cy, sx, sy) in [(r.x, r.y, 1.0, 1.0), (r.right(), r.y, -1.0, 1.0), (r.x, r.bottom(), 1.0, -1.0), (r.right(), r.bottom(), -1.0, -1.0)] {
        rule(scene, pt(cx, cy), pt(cx + sx * t, cy), accent, 2.0);
        rule(scene, pt(cx, cy), pt(cx, cy + sy * t), accent, 2.0);
    }
    if !tab.is_empty() {
        let w = text_width(tab, 12.0) + 16.0;
        let tr = rect(r.x + 18.0, r.y - 8.0, w, 16.0);
        scene.fill_rect(tr, l.background, l.background, true);
        label(scene, l, tab, tr, accent, 12.0, Align::Centre);
    }
}

/// A section plate in the look's family; the terminal frame carries `tab` in its top edge.
pub fn section_plate(scene: &mut Scene, l: &Look, r: Rect, accent: Color, tab: &str) {
    match l.family {
        Family::Flat => {
            card(scene, l, r, 10.0);
            scene.fill_round(rect(r.x + 16.0, r.y + 12.0, 3.0, 14.0), 1.5, accent, accent, true);
        }
        Family::Terminal => terminal_frame(scene, l, r.reduced(1.0, 1.0), accent, tab),
        Family::Neon => {
            let path = retro::chamfer(r.reduced(1.5, 1.5), 14.0, false);
            scene.fill_poly(path.clone(), l.panel_top, l.panel_bottom);
            retro::glow_stroke(scene, &path, accent.with_alpha(0.85), 1.2, 0.6, true, true);
        }
    }
}
