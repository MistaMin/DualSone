//! The waterfall, as the JUCE editor's Waterfall.h, drawn over the meters and sections (the SDK's editor
//! is one window, so there is no separate waterfall window).
//!
//! 3D: spectrum slices receding into depth (newest at the front). Each slice is the output spectrum,
//! filled to hide the slices behind it, with the input spectrum as a faint line above, so the gap between
//! them is what the compressor took away, frequency by frequency. The output edge is coloured by the slice's
//! total gain reduction (slow colour at 0 dB, fast colour at 12 dB and beyond). A gain-reduction wall runs
//! down the right: the slow engine's reduction as one band, the total (slow + fast) as a second band.
//!
//! 2D: a scrolling history (newest on the right). Input and output levels rise from the floor, gain
//! reduction hangs from the top on the same dB scale. One point per 5 ms.

use super::font::{Style, styled};
use openplugin::dri::goodlookindri::color::Color;
use openplugin::dri::goodlookindri::retro;
use openplugin::dri::goodlookindri::scene::{Point, Rect, Scene};

use super::theme::{self, Align, Look, pt, rect};
use crate::dsp::history::HistoryPoint;

/// 30 s of points
pub const CAPACITY: usize = 6000;
/// 0 dB at the top, -60 dB at the floor
const RANGE_DB: f32 = 60.0;
const SECONDS: f32 = 10.0;
const POINT_SECONDS: f32 = 0.005;

/// log-spaced 20 Hz .. 20 kHz
pub const COLUMNS: usize = 160;
/// slices kept (one per UI tick: about 2.7 s at 30 Hz)
pub const DEPTH: usize = 80;
const FLOOR_DB: f32 = -90.0;
const CEILING_DB: f32 = 0.0;
const GR_RANGE_DB: f32 = 24.0;
pub const F_MIN: f32 = 20.0;
pub const F_MAX: f32 = 20000.0;
const SLICE_SECONDS: f32 = 1.0 / 30.0;

/// The legend row of both views: a colour swatch and a name per key.
fn legend(s: &mut Scene, l: &Look, r: Rect, keys: &[(&str, Color)]) {
    let mut x = r.x + 34.0;
    for (name, colour) in keys {
        s.fill_rect(rect(x, r.y + r.h * 0.5 - 4.0, 14.0, 8.0), *colour, *colour, true);
        let w = theme::text_width(name, 10.0);
        theme::text(s, name, rect(x + 20.0, r.y, w + 4.0, r.h), l.text, 10.0, Align::Left);
        x += w + 44.0;
    }
}

/// The frame both views sit in.
pub fn frame(s: &mut Scene, l: &Look, r: Rect, tab: &str) {
    theme::backdrop(s, l, r);
    let f = r.reduced(10.0, 10.0);
    match l.family {
        theme::Family::Terminal => theme::terminal_frame(s, l, f, l.slow, tab),
        theme::Family::Neon => theme::section_plate(s, l, f, l.slow, ""),
        theme::Family::Flat => theme::card(s, l, f, 10.0),
    }
}

pub struct History {
    points: Vec<HistoryPoint>,
    head: usize,
    count: usize,
}

impl Default for History {
    fn default() -> Self {
        Self { points: vec![HistoryPoint::default(); CAPACITY], head: 0, count: 0 }
    }
}

impl History {
    pub fn add(&mut self, p: HistoryPoint) {
        self.points[self.head] = p;
        self.head = (self.head + 1) % CAPACITY;
        self.count = (self.count + 1).min(CAPACITY);
    }

    fn y_for(plot: Rect, db: f32) -> f32 {
        plot.y + (-db / RANGE_DB).clamp(0.0, 1.0) * plot.h
    }

    /// `live` false paints what moves only with the look and the threshold (grid, axes, legend), true the levels.
    pub fn paint(&self, s: &mut Scene, l: &Look, r: Rect, threshold: f32, live: bool) {
        let mut inner = r.reduced(10.0, 10.0).reduced(14.0, 10.0);
        let legend_r = rect(inner.x, inner.y, inner.w, 22.0);
        inner = rect(inner.x + 34.0, inner.y + 22.0, inner.w - 34.0, inner.h - 22.0 - 18.0);
        let plot = inner;
        let time_y = plot.bottom();

        if !live {
        // grid: every 6 dB, every second
        let mut db = 0.0f32;
        while db >= -RANGE_DB {
            let y = Self::y_for(plot, db).floor() + 0.5;
            s.line(pt(plot.x, y), pt(plot.right(), y), l.text_dim.with_alpha(0.18), 1.0);
            styled(s, Style::REGULAR, |s| theme::text(s, &format!("{}", db as i32), rect(plot.x - 34.0, y - 6.0, 28.0, 12.0), l.text_dim, 9.5, Align::Right));
            db -= 6.0;
        }
        for sec in 0..=SECONDS as i32 {
            let x = (plot.right() - sec as f32 / SECONDS * plot.w).floor() + 0.5;
            s.line(pt(x, plot.y), pt(x, plot.bottom()), l.text_dim.with_alpha(0.12), 1.0);
            let t = if sec == 0 { "now".to_string() } else { format!("-{sec}s") };
            styled(s, Style::REGULAR, |s| theme::text(s, &t, rect(x - 20.0, time_y + 2.0, 40.0, 14.0), l.text_dim, 9.5, Align::Centre));
        }

        }
        if live {
        // one column per point of width: deepest gain, loudest levels
        let columns = (plot.w as usize).max(1);
        let span = (SECONDS / POINT_SECONDS).round() as usize;
        let visible = self.count.min(span);
        let per_column = span as f32 / columns as f32;
        let (mut in_peak, mut in_rms, mut out_rms, mut out_peak, mut slow_fill, mut total) =
            (Vec::new(), Vec::new(), Vec::new(), Vec::new(), Vec::new(), Vec::new());
        for c in 0..columns {
            let age_end = (columns - c) as f32 * per_column;
            let age_start = (columns - c - 1) as f32 * per_column;
            if age_start >= visible as f32 {
                continue;
            }
            let mut agg = HistoryPoint::default();
            let mut total_gr = 0.0f32;
            for a in age_start as usize..(age_end.ceil() as usize).min(visible) {
                let p = &self.points[(self.head + CAPACITY - 1 - a) % CAPACITY];
                agg.in_peak = agg.in_peak.max(p.in_peak);
                agg.in_rms = agg.in_rms.max(p.in_rms);
                agg.out_peak = agg.out_peak.max(p.out_peak);
                agg.out_rms = agg.out_rms.max(p.out_rms);
                agg.slow_gr = agg.slow_gr.min(p.slow_gr);
                total_gr = total_gr.min(p.slow_gr + p.fast_gr);
            }
            let x = plot.x + c as f32;
            if in_peak.is_empty() {
                for p in [&mut in_peak, &mut in_rms, &mut out_rms] {
                    p.push(pt(x, plot.bottom()));
                }
                slow_fill.push(pt(x, plot.y));
            }
            in_peak.push(pt(x, Self::y_for(plot, agg.in_peak)));
            in_rms.push(pt(x, Self::y_for(plot, agg.in_rms)));
            out_rms.push(pt(x, Self::y_for(plot, agg.out_rms)));
            out_peak.push(pt(x, Self::y_for(plot, agg.out_peak)));
            slow_fill.push(pt(x, Self::y_for(plot, agg.slow_gr)));
            total.push(pt(x, Self::y_for(plot, total_gr)));
        }
        if !in_peak.is_empty() {
            // areas as one-point columns (the floor or the top to the curve), curves in short pieces: the
            // software rasteriser's cost is the shape's box times its point count
            let (inc, outc) = (l.text_dim, l.main);
            let floor = plot.bottom();
            let (c_in_peak, c_in_rms, c_out_rms) = (inc.with_alpha(0.18), inc.with_alpha(0.30), outc.with_alpha(if l.glow() { 0.30 } else { 0.40 }));
            let c_slow = l.slow.with_alpha(0.35);
            for k in 1..in_peak.len() {
                let x = in_peak[k].x;
                // the three level fills overlap from their tops to the floor: one band per overlap, with the
                // layers already composited, so each pixel is painted once
                let layers = [(in_peak[k].y, c_in_peak), (in_rms[k].y, c_in_rms), (out_rms[k].y, c_out_rms)];
                let mut edges = [layers[0].0, layers[1].0, layers[2].0, floor];
                edges.sort_by(f32::total_cmp);
                for b in 0..3 {
                    let (top, bottom) = (edges[b], edges[b + 1]);
                    let c = layers.iter().filter(|(t, _)| *t <= top).fold(Color(0), |under, (_, c)| over(*c, under));
                    column(s, x, top, bottom.min(floor), c);
                }
                column(s, x, plot.y, slow_fill[k].y, c_slow);
            }
            pieces(s, &out_peak, outc.with_alpha(0.9), 1.0, None);
            pieces(s, &total, l.fast, if l.glow() { 1.6 } else { 1.8 }, l.glow().then_some(0.6));
        }

        }
        if !live {
        // threshold (the slow engine's, in LUFS: read against the levels as a guide)
        let y = Self::y_for(plot, threshold);
        let mut x = plot.x;
        while x < plot.right() {
            s.line(pt(x, y), pt((x + 6.0).min(plot.right()), y), l.text.with_alpha(0.5), 1.0);
            x += 10.0;
        }
        theme::text(s, "THRESHOLD", rect(plot.x + 6.0, y - 14.0, 120.0, 12.0), l.text.with_alpha(0.5), 9.5, Align::Left);

        legend(s, l, legend_r, &[("INPUT", l.text_dim), ("OUTPUT", l.main), ("SLOW GR", l.slow), ("TOTAL GR (SLOW + FAST)", l.fast)]);
        }
    }
}

fn fill(s: &mut Scene, pts: Vec<Point>, c: Color) {
    if pts.len() >= 3 {
        s.fill_poly(pts, c, c);
    }
}

/// `top` over `under`, both straight-alpha: the colour that paints the two in one pass.
fn over(top: Color, under: Color) -> Color {
    let (ta, ua) = (top.alpha_f(), under.alpha_f());
    let a = ta + ua * (1.0 - ta);
    if a <= 0.0 {
        return Color(0);
    }
    let ch = |t: u8, u: u8| ((f32::from(t) * ta + f32::from(u) * ua * (1.0 - ta)) / a).round().clamp(0.0, 255.0) as u32;
    Color::rgba(ch(top.r(), under.r()), ch(top.g(), under.g()), ch(top.b(), under.b()), (a * 255.0).round() as u32)
}

/// A one-point column from `top` to `bottom` at `x` (pixel-snapped, so neighbours meet without seams).
fn column(s: &mut Scene, x: f32, top: f32, bottom: f32, c: Color) {
    if bottom > top {
        s.fill_rect(rect(x.floor(), top, 1.0, bottom - top), c, c, true);
    }
}

/// A polyline as pieces of eight points (sharing their ends), each with a small box; `glow` draws them
/// as neon tubes of that strength.
fn pieces(s: &mut Scene, pts: &[Point], c: Color, w: f32, glow: Option<f32>) {
    if pts.len() < 2 {
        return;
    }
    let mut start = 0;
    while start + 1 < pts.len() {
        let end = (start + 8).min(pts.len());
        match glow {
            Some(strength) => retro::glow_stroke(s, &pts[start..end], c, w, strength, true, false),
            None => s.stroke_poly(pts[start..end].to_vec(), c, w, false),
        }
        start = end - 1;
    }
}

/// A visible run of one slice: the fill's top and bottom edges, and a line over it.
type Run = (Vec<Point>, Vec<Point>, Vec<Point>);

#[derive(Clone)]
pub struct Slice {
    pub input: [f32; COLUMNS],
    pub output: [f32; COLUMNS],
    pub slow_gr: f32,
    pub total_gr: f32,
}

pub struct Spectral {
    slices: Vec<Slice>,
    head: usize,
    count: usize,
}

impl Default for Spectral {
    fn default() -> Self {
        let empty = Slice { input: [FLOOR_DB; COLUMNS], output: [FLOOR_DB; COLUMNS], slow_gr: 0.0, total_gr: 0.0 };
        Self { slices: vec![empty; DEPTH], head: 0, count: 0 }
    }
}

impl Spectral {
    pub fn add(&mut self, input: &[f32], output: &[f32], slow_gr: f32, total_gr: f32) {
        let sl = &mut self.slices[self.head];
        sl.input.copy_from_slice(&input[..COLUMNS]);
        sl.output.copy_from_slice(&output[..COLUMNS]);
        sl.slow_gr = slow_gr;
        sl.total_gr = total_gr;
        self.head = (self.head + 1) % DEPTH;
        self.count = (self.count + 1).min(DEPTH);
    }

    /// newest = 0
    fn slice(&self, age: usize) -> &Slice {
        &self.slices[(self.head + 2 * DEPTH - 1 - age) % DEPTH]
    }

    /// `live` false paints the axes and legend, true the slices and the wall.
    pub fn paint(&self, s: &mut Scene, l: &Look, r: Rect, live: bool) {
        let occlude = if l.flat() { l.panel_top } else { l.panel_bottom };
        let f = r.reduced(10.0, 10.0).reduced(14.0, 10.0);
        let legend_r = rect(f.x, f.y, f.w, 24.0);
        let inner = rect(f.x + 34.0, f.y + 24.0, f.w - 34.0 - 64.0, f.h - 24.0 - 20.0);

        // oblique perspective: older slices move up and to the right and narrow slightly
        let front_w = inner.w * 0.80;
        let slice_h = inner.h * 0.46;
        let (shift_x, shift_y) = (inner.w - front_w, inner.h - slice_h);
        let geometry = |age: usize| {
            let t = age as f32 / (DEPTH - 1) as f32;
            let sc = 1.0 - 0.22 * t;
            let width = front_w * sc;
            (inner.x + shift_x * t + front_w * (1.0 - sc) * 0.5, width, inner.bottom() - shift_y * t, slice_h * sc)
        };
        let y_of = |db: f32, base: f32, height: f32| base - height * ((db - FLOOR_DB) / (CEILING_DB - FLOOR_DB)).clamp(0.0, 1.0);
        let gr_colour = |total: f32| l.slow.mix(l.fast, (-total / 12.0).clamp(0.0, 1.0));

        if live {
        // Floating horizon: slices are opaque, so each one shows only where it rises above everything in
        // front of it. Walking front to back, a slice is cut to the columns (one per point) where its top is
        // above the horizon, filled down to the horizon, and the horizon then rises to its top. The pieces
        // are drawn back to front as before, so lines and edges layer the same way; the pixels painted
        // are those that show, instead of 80 overlapping polygons.
        let x0 = inner.x.floor();
        let n = (inner.right().ceil() - x0) as usize + 2;
        let mut horizon = vec![f32::INFINITY; n];
        let mut visible: Vec<Vec<Run>> = Vec::with_capacity(self.count);
        let mut wall: Vec<(f32, f32, f32, f32)> = Vec::with_capacity(self.count);
        for age in 0..self.count {
            let sl = self.slice(age);
            let (left, width, base, height) = geometry(age);
            let mut runs = Vec::new();
            let (mut fill_top, mut fill_bottom, mut out_line, mut in_line) = (Vec::new(), Vec::new(), Vec::new(), Vec::new());
            let first = (left - x0).ceil().max(0.0) as usize;
            let last = ((left + width - x0).floor() as usize).min(n - 1);
            for (k, hz) in horizon.iter_mut().enumerate().take(last + 1).skip(first) {
                let x = x0 + k as f32;
                let u = ((x - left) / width * (COLUMNS - 1) as f32).clamp(0.0, (COLUMNS - 1) as f32);
                let i = (u as usize).min(COLUMNS - 2);
                let f = u - i as f32;
                let yo = y_of(sl.output[i] + (sl.output[i + 1] - sl.output[i]) * f, base, height);
                let yi = y_of(sl.input[i] + (sl.input[i + 1] - sl.input[i]) * f, base, height);
                let top = yo.min(yi); // the fill covers both curves
                let bottom = base.min(*hz);
                if top < bottom {
                    fill_top.push(pt(x, top));
                    fill_bottom.push(pt(x, bottom));
                    out_line.push(pt(x, yo.min(bottom)));
                    in_line.push(pt(x, yi.min(bottom)));
                    *hz = top;
                } else if !fill_top.is_empty() {
                    runs.push((std::mem::take(&mut fill_top), std::mem::take(&mut fill_bottom), std::mem::take(&mut out_line)));
                    runs.push((Vec::new(), Vec::new(), std::mem::take(&mut in_line)));
                }
            }
            if !fill_top.is_empty() {
                runs.push((fill_top, fill_bottom, out_line));
                runs.push((Vec::new(), Vec::new(), in_line));
            }
            visible.push(runs);
            // gain-reduction wall: slow and total hang from the slice's top edge on one dB scale
            let top = base - height;
            let depth_of = |gr: f32| top + height * (-gr / GR_RANGE_DB).clamp(0.0, 1.0);
            wall.push((left + width + 12.0, top, depth_of(sl.slow_gr), depth_of(sl.total_gr.min(sl.slow_gr))));
        }
        wall.reverse(); // back to front
        for (age, runs) in visible.into_iter().enumerate().rev() {
            let sl = self.slice(age);
            let t = age as f32 / (DEPTH - 1) as f32;
            let fade = 1.0 - 0.75 * t;
            let edge = gr_colour(sl.total_gr);
            // one fill: the opaque panel colour with the slice's tint already laid over it
            let tint = occlude.mix(edge.with_alpha(1.0), 0.10 * fade);
            for pair in runs.chunks(2) {
                let (top, bottom, out_line) = &pair[0];
                for (t, b) in top.iter().zip(bottom) {
                    column(s, t.x, t.y, b.y, tint);
                }
                if let Some((_, _, in_line)) = pair.get(1) {
                    pieces(s, in_line, l.text_dim.with_alpha(0.55 * fade), 0.8, None);
                }
                if age == 0 && l.glow() {
                    pieces(s, out_line, edge, 1.6, Some(0.7));
                } else {
                    pieces(s, out_line, edge.with_alpha(0.25 + 0.75 * fade), if age == 0 { 1.8 } else { 1.0 }, None);
                }
            }
        }

        if wall.len() > 1 {
            // two bands, as in the 2D view, as one quad per pair of slices
            for k in 1..wall.len() {
                let (a, b) = (wall[k - 1], wall[k]);
                fill(s, vec![pt(a.0, a.1), pt(b.0, b.1), pt(b.0, b.2), pt(a.0, a.2)], l.slow.with_alpha(0.35));
                fill(s, vec![pt(a.0, a.2), pt(b.0, b.2), pt(b.0, b.3), pt(a.0, a.3)], l.fast.with_alpha(0.28));
            }
            let line = |f: fn(&(f32, f32, f32, f32)) -> f32| wall.iter().map(|w| pt(w.0, f(w))).collect::<Vec<Point>>();
            pieces(s, &line(|w| w.2), l.slow.with_alpha(0.9), 1.2, None);
            pieces(s, &line(|w| w.3), l.fast, if l.glow() { 1.5 } else { 1.6 }, l.glow().then_some(0.6));
            pieces(s, &line(|w| w.1), l.text_dim.with_alpha(0.5), 0.8, None);
        }

        }
        if !live {
        // axes on the front slice: frequency underneath, level on the left; depth labels on the right
        let (left, width, base, height) = geometry(0);
        styled(s, Style::REGULAR, |s| {
        for f in [50.0f32, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0] {
            let x = (left + width * (f / F_MIN).ln() / (F_MAX / F_MIN).ln()).floor() + 0.5;
            s.line(pt(x, base), pt(x, base + 4.0), l.text_dim, 1.0);
            let t = if f >= 1000.0 { format!("{}k", (f / 1000.0) as i32) } else { format!("{}", f as i32) };
            theme::text(s, &t, rect(x - 20.0, base + 4.0, 40.0, 14.0), l.text_dim, 9.5, Align::Centre);
        }
        for db in [0.0f32, -30.0, -60.0, -90.0] {
            let y = y_of(db, base, height);
            theme::text(s, &format!("{}", db as i32), rect(left - 40.0, y - 6.0, 34.0, 12.0), l.text_dim, 9.5, Align::Right);
        }
        theme::text(s, "now", rect(left + width + 18.0, base - 6.0, 40.0, 12.0), l.text_dim, 9.5, Align::Left);
        let (bl, bw, bb, bh) = geometry(DEPTH - 1);
        theme::text(s, &format!("-{:.1} s", SLICE_SECONDS * (DEPTH - 1) as f32), rect(bl + bw + 18.0, bb - 6.0, 44.0, 12.0), l.text_dim, 9.5, Align::Left);
        theme::text(s, "GR", rect(bl + bw + 6.0, bb - bh - 16.0, 30.0, 12.0), l.text_dim, 9.5, Align::Centre);
        });

        legend(s, l, legend_r, &[("OUTPUT (colour = total GR)", l.slow.mix(l.fast, 0.5)), ("INPUT", l.text_dim), ("SLOW GR", l.slow), ("TOTAL GR (SLOW + FAST)", l.fast)]);
        }
        if self.count == 0 {
            theme::text(s, "waiting for audio", inner, l.text_dim, 12.0, Align::Centre);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use goodlookindri_shell::Framebuffer;

    /// The 2D view fills its areas as one-pixel columns instead of one polygon (plugin-gui-performance): the
    /// columns must look like the polygon (mean channel difference < 0.5) and a flat translucent band must have
    /// no seam (every pixel of a row inside it the same).
    #[test]
    fn column_fill_matches_the_polygon() {
        let (w, h, scale) = (240usize, 120usize, 2.0f32);
        openplugin::dri::goodlookindri::hardware::set_device_scale(scale);
        let paint = |s: &Scene| {
            let mut fb = Framebuffer::new(w * 2, h * 2);
            fb.clear(Color(0xff10_1216));
            fb.replay(s, scale);
            fb.pixels
        };
        let c = Color(0xff80_c0ff).with_alpha(0.35);
        let (floor, x0) = (100.0, 20.3); // a plot edge off the pixel grid, as the views have
        // as the 2D view builds it: one point per pixel column
        let curve: Vec<Point> = (0..200).map(|i| pt(x0 + i as f32, 50.0 + 25.0 * (i as f32 * 0.04).sin())).collect();
        let mut columns = Scene::new();
        for p in &curve {
            column(&mut columns, p.x, p.y, floor, c);
        }
        let mut polygon = Scene::new();
        let mut outline = vec![pt(x0.floor(), floor)];
        outline.extend(curve.iter().map(|p| pt(p.x.floor(), p.y)));
        outline.push(pt(curve[curve.len() - 1].x.floor() + 1.0, curve[curve.len() - 1].y));
        outline.push(pt(curve[curve.len() - 1].x.floor() + 1.0, floor));
        fill(&mut polygon, outline, c);
        let (a, b) = (paint(&columns), paint(&polygon));
        let channel = |v: u32, shift: u32| f64::from((v >> shift) & 255);
        let diff: f64 = a.iter().zip(&b).map(|(x, y)| [16, 8, 0].iter().map(|&s| (channel(*x, s) - channel(*y, s)).abs()).sum::<f64>()).sum();
        let mean = diff / (a.len() * 3) as f64;
        assert!(mean < 0.5, "columns against the polygon: mean channel difference {mean:.3}");

        let mut flat = Scene::new();
        for i in 0..200 {
            column(&mut flat, x0 + i as f32, 40.0, floor, c);
        }
        let px = paint(&flat);
        let row = &px[140 * w * 2 + 50..140 * w * 2 + 420];
        assert!(row.iter().all(|&p| p == row[0]), "a seam in a flat translucent band");
    }
}
