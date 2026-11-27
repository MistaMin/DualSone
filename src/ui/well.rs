//! ArcVu's arc lamp meter (ArcVu dsp/src/lib.rs, MIT, same author), as the JUCE editor's ArcWell: 40 lamps
//! on a shallow arc, lit/unlit colour pairs with a halo behind lit lamps, a thin peak lamp, scale captions,
//! and seven-segment digits with ghost segments. Two concentric rows share one well (L/R, or the slow and
//! fast gain reduction). Flat looks draw it without a halo with plain numbers; the terminal look as a dot
//! matrix. What never moves is in the editor's cached layer (`paint_static`); lit lamps and digits are live.

use super::font::{Style, styled};
use openplugin::dri::goodlookindri::color::Color;
use openplugin::dri::goodlookindri::retro;
use openplugin::dri::goodlookindri::scene::{Point, Rect, Scene};

use super::theme::{self, Align, Look, pt, rect};

#[derive(Clone, Copy)]
pub struct Row {
    pub name: &'static str,
    /// dB on the well's scale; below the floor = dark
    pub level: f32,
    /// dB of the peak lamp; below the floor = none
    pub peak: f32,
    /// the digits under the arc
    pub number: f32,
    /// single colour (gain reduction); None = level zones
    pub colour: Option<Color>,
}

#[derive(Clone, Copy)]
pub struct Well {
    pub bounds: Rect,
    pub name: &'static str,
    lo: f32,
    hi: f32,
    /// lamps light from the right end (gain reduction)
    reversed: bool,
    digits_label: &'static str,
    captions: &'static [f32],
    pub rows: [Row; 2],
}

const ROW_NAME_MARGIN: f32 = 24.0;

struct Geometry {
    centre: Point,
    radius: f32,
    half: f32,
    step: f32,
}

struct Band {
    r0: f32,
    r1: f32,
    width: f32,
}

impl Geometry {
    fn band(&self, k: usize) -> Band {
        let (r0, r1) = if k == 0 { (self.radius - 36.0, self.radius - 18.0) } else { (self.radius - 58.0, self.radius - 40.0) };
        Band { r0, r1, width: self.step * r1 * 0.72 }
    }
    fn dir(&self, lamp: f32) -> Point {
        let a = -self.half + self.step * lamp;
        pt(a.sin(), -a.cos())
    }
}

fn at(c: Point, d: Point, r: f32) -> Point {
    pt(c.x + d.x * r, c.y + d.y * r)
}

impl Well {
    #[allow(clippy::too_many_arguments)] // the JUCE ArcWell's constructor, plus its bounds and row names
    pub fn new(name: &'static str, lo: f32, hi: f32, reversed: bool, digits_label: &'static str, captions: &'static [f32], bounds: Rect, names: [&'static str; 2]) -> Self {
        let row = |name| Row { name, level: -200.0, peak: -200.0, number: -200.0, colour: None };
        Self { bounds, name, lo, hi, reversed, digits_label, captions, rows: [row(names[0]), row(names[1])] }
    }

    /// What the well shows, rounded to what can be seen: a change here needs a repaint.
    pub fn shown(&self) -> [i32; 6] {
        let mut now = [0; 6];
        for (k, row) in self.rows.iter().enumerate() {
            now[3 * k] = self.lit_end(row.level);
            now[3 * k + 1] = self.lit_end(row.peak);
            now[3 * k + 2] = if row.number < -99.0 { -10000 } else { (row.number * 10.0).round() as i32 };
        }
        now
    }

    /// Arc geometry exactly as ArcVu: a 36 px sagitta across the well, lamps hanging from the arc.
    fn geometry(&self) -> Geometry {
        let r = self.bounds;
        let half_w = (r.w - 28.0 - 2.0 * ROW_NAME_MARGIN) * 0.5;
        let sagitta = 36.0;
        let radius = (half_w * half_w + sagitta * sagitta) / (2.0 * sagitta);
        let half = (half_w / radius).asin();
        Geometry { centre: pt(r.x + r.w * 0.5, r.y + 46.0 + radius), radius, half, step: 2.0 * half / 39.0 }
    }

    fn digit_cell(&self, k: usize) -> Rect {
        let b = self.bounds.reduced(16.0, 0.0);
        let digits = rect(b.x, b.bottom() - 36.0, b.w, 26.0);
        let cell = digits.w / 2.0;
        let c = rect(digits.x + k as f32 * cell, digits.y, cell, digits.h);
        rect(c.x + cell * 0.42, c.y, c.w - cell * 0.42, c.h)
    }

    fn lit_end(&self, db: f32) -> i32 {
        if self.reversed {
            // gain reduction: 0 dB = nothing lit, lo (e.g. -24) = all lit
            if db > -0.05 {
                return -1;
            }
            return ((db / self.lo).clamp(0.0, 1.0) * 39.0).round() as i32;
        }
        if db < -80.0 {
            return -1;
        }
        (((db - self.lo) / (self.hi - self.lo)).clamp(0.0, 1.0) * 39.0).round() as i32
    }

    fn lamp_db(&self, i: usize) -> f32 {
        let t = i as f32 / 39.0;
        if self.reversed { self.lo * (1.0 - t) } else { self.lo + (self.hi - self.lo) * t }
    }

    fn lamp_colour(&self, l: &Look, row: &Row, i: usize, on: bool) -> Color {
        if let Some(c) = row.colour {
            if on {
                return c;
            }
            if l.glow() {
                let (h, s, v) = c.to_hsv();
                return Color::from_hsv(h, s * 0.7, v * 0.22);
            }
            return l.lamp_off;
        }
        let db = self.lamp_db(i);
        let p = if db >= -6.0 {
            l.lamp_high
        } else if db >= -12.0 {
            l.lamp_mid
        } else {
            l.lamp_low
        };
        if on { p.lit } else { p.dim }
    }

    /// Fractional lamp index (0..39) of a scale value.
    fn lamp_position(&self, db: f32) -> f32 {
        let t = if self.reversed { 1.0 - (db / self.lo).clamp(0.0, 1.0) } else { ((db - self.lo) / (self.hi - self.lo)).clamp(0.0, 1.0) };
        t * 39.0
    }

    /// The static layer: plate, title, ribbon, unlit lamps, row names, captions, digit labels.
    pub fn paint_static(&self, s: &mut Scene, l: &Look) {
        let r = self.bounds;
        theme::backdrop(s, l, r);
        plate(s, l, r);
        let title = match l.family {
            theme::Family::Terminal => format!("[ {} ]", self.name),
            theme::Family::Neon => self.name.to_string(),
            theme::Family::Flat => {
                let lower = self.name.to_lowercase();
                format!("{}{}", &self.name[..1], &lower[1..])
            }
        };
        theme::label(s, l, &title, rect(r.x + 16.0, r.y + 8.0, r.w - 32.0, 20.0), if l.terminal() { l.slow } else { l.text }, if l.neon() { 15.0 } else { 14.0 }, Align::Left);

        let geo = self.geometry();
        if l.neon() {
            // dark ribbon behind both rows
            let mut ribbon = Vec::with_capacity(32);
            for i in 0..16 {
                let a = -geo.half - 0.01 + (2.0 * geo.half + 0.02) * i as f32 / 15.0;
                ribbon.push(at(geo.centre, pt(a.sin(), -a.cos()), geo.radius + 8.0));
            }
            for i in (0..16).rev() {
                let a = -geo.half - 0.01 + (2.0 * geo.half + 0.02) * i as f32 / 15.0;
                ribbon.push(at(geo.centre, pt(a.sin(), -a.cos()), geo.radius - 66.0));
            }
            s.fill_poly(ribbon, Color(0xff04080b), Color(0xff04080b));
        }

        for (k, row) in self.rows.iter().enumerate() {
            let band = geo.band(k);
            for i in 0..40 {
                lamp_shape(s, l, geo.centre, geo.dir(i as f32), band.r0, band.r1, band.width, self.lamp_colour(l, row, i, false));
            }
            // row name in the margin, right-aligned against the row's left end (never on the lamps)
            let end = at(geo.centre, geo.dir(0.0), (band.r0 + band.r1) * 0.5);
            let right = end.x - 6.0;
            let left = (r.x + 8.0).max(right - 40.0);
            let colour = row.colour.map_or(l.text_dim, |c| c.with_alpha(0.9));
            theme::text(s, row.name, rect(left, end.y - 6.0, right - left, 12.0), colour, 9.0, Align::Right);

            let c = self.digit_cell(k);
            theme::text(s, &format!("{} {}", row.name, self.digits_label), rect(c.x - 120.0, c.y, 112.0, c.h), l.text_dim, 9.0, Align::Right);
        }

        // scale captions at their exact positions, with a tick
        for &db in self.captions {
            let d = geo.dir(self.lamp_position(db));
            s.line(at(geo.centre, d, geo.radius - 15.0), at(geo.centre, d, geo.radius - 11.0), l.text.with_alpha(0.35), 1.0);
            let text = if db.abs() < 0.05 { "0".to_string() } else if db > 0.0 { format!("+{}", db.round() as i32) } else { format!("{}", db.round() as i32) };
            let p = at(geo.centre, d, geo.radius - 3.0);
            let colour = if l.neon() { l.text.with_alpha(0.85) } else { l.text_dim };
            styled(s, Style::REGULAR, |s| theme::text(s, &text, rect(p.x - 15.0, p.y - 6.0, 30.0, 12.0), colour, 10.0, Align::Centre));
        }
    }

    /// The live layer: lit lamps, peak lamps and the digits.
    pub fn paint_live(&self, s: &mut Scene, l: &Look) {
        let geo = self.geometry();
        for (k, row) in self.rows.iter().enumerate() {
            let band = geo.band(k);
            let end = self.lit_end(row.level);
            if end >= 0 {
                for i in 0..40usize {
                    let lit = if self.reversed { i as i32 >= 39 - end } else { i as i32 <= end };
                    if !lit {
                        continue;
                    }
                    let colour = self.lamp_colour(l, row, i, true);
                    let d = geo.dir(i as f32);
                    if l.glow() {
                        lamp_shape(s, l, geo.centre, d, band.r0 - 4.0, band.r1 + 4.0, band.width * 1.5, colour.with_alpha(0.22));
                    }
                    lamp_shape(s, l, geo.centre, d, band.r0, band.r1, band.width, colour);
                }
            }
            let peak = self.lit_end(row.peak);
            if peak >= 0 {
                let i = if self.reversed { 39 - peak } else { peak };
                lamp(s, geo.centre, geo.dir(i as f32), band.r0 - 2.0, band.r1 + 2.0, band.width * 0.3, if l.glow() { Color(0xffffffff) } else { l.text });
            }
        }

        for (k, row) in self.rows.iter().enumerate() {
            let c = self.digit_cell(k);
            let lit = row.colour.unwrap_or(l.slow);
            let number = if row.number.abs() < 0.05 { 0.0 } else { row.number }; // no "-0.0"
            let text = if number < -99.0 { if l.flat() { "--".to_string() } else { "--.-".to_string() } } else { format!("{number:.1}") };
            match l.family {
                theme::Family::Neon => digital_value(s, pt(c.x + 8.0, c.y + 2.0), 18.0, number, 5, lit),
                theme::Family::Terminal => theme::label(s, l, &text, rect(c.x + 8.0, c.y, c.w - 8.0, c.h), lit, 18.0, Align::Left),
                theme::Family::Flat => styled(s, Style::UNTRACKED, |s| theme::text(s, &text, rect(c.x + 8.0, c.y, c.w - 8.0, c.h), l.text, 19.0, Align::Left)),
            }
        }
    }
}

/// A lamp in the look's shape: ArcVu's tapered wedge, or two dots of a dot matrix (terminal).
#[allow(clippy::too_many_arguments)]
fn lamp_shape(s: &mut Scene, l: &Look, c: Point, d: Point, r0: f32, r1: f32, width: f32, colour: Color) {
    if !l.terminal() {
        lamp(s, c, d, r0, r1, width, colour);
        return;
    }
    let dot = (width * 0.95).min((r1 - r0) * 0.48);
    for t in [0.27, 0.73] {
        let p = at(c, d, r0 + (r1 - r0) * t);
        s.fill_ellipse_solid(rect(p.x - dot * 0.5, p.y - dot * 0.5, dot, dot), colour);
    }
}

fn lamp(s: &mut Scene, c: Point, d: Point, r0: f32, r1: f32, width: f32, colour: Color) {
    let side = pt(-d.y * width * 0.5, d.x * width * 0.5);
    let a = at(c, d, r0);
    let b = at(c, d, r1);
    s.fill_poly(
        vec![
            pt(a.x + side.x, a.y + side.y),
            pt(b.x + side.x * 0.82, b.y + side.y * 0.82),
            pt(b.x - side.x * 0.82, b.y - side.y * 0.82),
            pt(a.x - side.x, a.y - side.y),
        ],
        colour,
        colour,
    );
}

/// ArcVu's plate: bezel, black glass and a soft top reflection with a neon edge; flat: a card.
fn plate(s: &mut Scene, l: &Look, r: Rect) {
    match l.family {
        theme::Family::Terminal => theme::terminal_frame(s, l, r.reduced(2.0, 2.0), l.slow, ""),
        theme::Family::Flat => theme::card(s, l, rect(r.x + 4.0, r.y + 3.0, r.w - 8.0, r.h - 8.0), 10.0),
        theme::Family::Neon => {
            s.fill_round(r.reduced(1.0, 1.0), 9.0, Color(0xff1a2433), Color(0xff070b11), true);
            let face = r.reduced(5.0, 5.0);
            s.fill_round(face, 6.0, Color(0xff0b1013), Color(0xff030507), true);
            s.stroke_round(face, 6.0, Color(0xff000000), 1.5);
            s.fill_round(rect(face.x + 2.0, face.y + 2.0, face.w - 4.0, face.h * 0.42), 5.0, Color(0x1cffffff), Color(0x03ffffff), true);
            retro::glow_round(s, r.reduced(1.0, 1.0), 9.0, l.slow.with_alpha(0.55), 1.0, 0.45, true);
            retro::scanlines(s, face, 0.0, 0.08, true);
        }
    }
}

/// ArcVu's seven-segment cell; returns its advance.
fn seven_segment(s: &mut Scene, x: f32, y: f32, h: f32, ch: char, lit: Color) -> f32 {
    let t = (h * 0.14).max(1.4);
    let w = h * 0.58;
    if ch == '.' {
        let d = t * 1.3;
        s.fill_rect(rect(x + t * 0.4, y + h - d, d, d), lit, lit, true);
        return t * 2.4;
    }
    let mask: u8 = match ch {
        '0' => 0b0111111,
        '1' => 0b0000110,
        '2' => 0b1011011,
        '3' => 0b1001111,
        '4' => 0b1100110,
        '5' => 0b1101101,
        '6' => 0b1111101,
        '7' => 0b0000111,
        '8' => 0b1111111,
        '9' => 0b1101111,
        '-' => 0b1000000,
        _ => 0,
    };
    let seg = [
        rect(x + t, y, w - 2.0 * t, t),
        rect(x + w - t, y + t, t, h * 0.5 - 1.5 * t),
        rect(x + w - t, y + h * 0.5 + 0.5 * t, t, h * 0.5 - 1.5 * t),
        rect(x + t, y + h - t, w - 2.0 * t, t),
        rect(x, y + h * 0.5 + 0.5 * t, t, h * 0.5 - 1.5 * t),
        rect(x, y + t, t, h * 0.5 - 1.5 * t),
        rect(x + t, y + h * 0.5 - 0.5 * t, w - 2.0 * t, t),
    ];
    for (i, r) in seg.iter().enumerate() {
        if mask & (1 << i) != 0 {
            let halo = lit.with_alpha(0.19);
            s.fill_rect(r.expanded(1.2), halo, halo, true);
            s.fill_rect(*r, lit, lit, true);
        } else {
            let ghost = lit.with_alpha(0.13);
            s.fill_rect(*r, ghost, ghost, true);
        }
    }
    w + t * 1.2
}

/// ArcVu's digit string: right-aligned, one decimal, "--.-" when silent.
pub fn digital_value(s: &mut Scene, at: Point, h: f32, db: f32, chars: usize, lit: Color) {
    let text = if db < -99.0 { format!("{}.-", "-".repeat(chars.saturating_sub(2))) } else { format!("{:>chars$.1}", db.min(99.9)) };
    let cell = h * 0.58 + h * 0.14 * 1.2;
    let mut x = at.x;
    for ch in text.chars() {
        if ch == '.' {
            x += seven_segment(s, x, at.y, h, ch, lit);
        } else {
            seven_segment(s, x, at.y, h, ch, lit);
            x += cell;
        }
    }
}
