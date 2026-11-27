//! The JUCE build's fonts. Like JUCE, the plugin ships no font: it reads the computer's own system fonts at run
//! time, the ones JUCE picked there: Lucida Grande Bold and Menlo Bold (terminal look) on macOS, Verdana Bold
//! and Lucida Console on Windows. Where they are missing (or on Linux, which has no build yet) the SDK's own
//! face stays.
//!
//! The SDK draws text in one face, so the editor paints as usual and `replace_text` turns every text command
//! of a finished scene into an image of the text in these faces, as JUCE's `theme::font` / `uiFont` set it.
//! Text the JUCE build set otherwise (regular weight, no extra letter spacing, monospaced on every look) is
//! painted through `styled`. Sizes stay as the editor gives them: a JUCE font height times
//! `theme::FONT`.

use std::collections::HashMap;
use std::path::PathBuf;
use std::sync::atomic::{AtomicBool, AtomicU32, Ordering::Relaxed};
use std::sync::{Arc, Mutex, OnceLock};

use fontdue::{Font, FontSettings};
use openplugin::dri::goodlookindri::color::Color;
use openplugin::dri::goodlookindri::scene::{Cmd, Image, Rect, Scene};

use super::theme::FONT;

/// JUCE's `theme::font` added 6 % of the height between letters; its monospaced font added nothing.
const SANS_TRACKING: f32 = 0.06;

struct Face {
    font: Font,
    /// ascent and descent per pixel of em, both positive
    ascent: f32,
    descent: f32,
}

impl Face {
    fn load((path, index): (PathBuf, u32)) -> Option<Self> {
        let bytes = std::fs::read(path).ok()?;
        let font = Font::from_bytes(bytes, FontSettings { collection_index: index, ..FontSettings::default() }).ok()?;
        let m = font.horizontal_line_metrics(1000.0)?;
        Some(Self { font, ascent: m.ascent / 1000.0, descent: -m.descent / 1000.0 })
    }

    /// Pixels per em for a JUCE font `height` at `scale`: JUCE's height is the ascent plus the descent.
    fn em(&self, height: f32, scale: f32) -> f32 {
        height * scale / (self.ascent + self.descent)
    }

    /// Pen positions and the total advance, in pixels.
    fn layout(&self, text: &str, em: f32, tracking: f32) -> (Vec<(char, f32)>, f32) {
        let extra = tracking * em * (self.ascent + self.descent);
        let (mut pen, mut prev, mut out) = (0.0, None, Vec::with_capacity(text.len()));
        for c in text.chars() {
            if let Some(p) = prev {
                pen += self.font.horizontal_kern(p, c, em).unwrap_or(0.0) + extra;
            }
            out.push((c, pen));
            pen += self.font.metrics(c, em).advance_width;
            prev = Some(c);
        }
        (out, pen)
    }
}

/// Sans regular, sans bold, monospaced regular, monospaced bold.
struct Faces([Face; 4]);

/// (file, face in a collection) of the faces JUCE used on this system, in `Faces` order.
fn system_fonts() -> Option<[(PathBuf, u32); 4]> {
    if cfg!(target_os = "macos") {
        let (sans, mono) = ("/System/Library/Fonts/LucidaGrande.ttc", "/System/Library/Fonts/Menlo.ttc");
        Some([(sans.into(), 0), (sans.into(), 1), (mono.into(), 0), (mono.into(), 1)])
    } else if cfg!(windows) {
        let fonts = PathBuf::from(std::env::var_os("WINDIR")?).join("Fonts");
        // Lucida Console has no bold face (DirectWrite thickened it for JUCE); this draws it regular
        Some([(fonts.join("verdana.ttf"), 0), (fonts.join("verdanab.ttf"), 0), (fonts.join("lucon.ttf"), 0), (fonts.join("lucon.ttf"), 0)])
    } else {
        None
    }
}

fn faces() -> Option<&'static Faces> {
    static FACES: OnceLock<Option<Faces>> = OnceLock::new();
    FACES
        .get_or_init(|| {
            let [a, b, c, d] = system_fonts()?;
            Some(Faces([Face::load(a)?, Face::load(b)?, Face::load(c)?, Face::load(d)?]))
        })
        .as_ref()
}

/// How the JUCE build set a text.
#[derive(Clone, Copy, PartialEq)]
pub struct Style {
    /// `None`: the look's face (monospaced on the terminal look)
    mono: Option<bool>,
    bold: bool,
    /// extra space between letters as a share of the height; `None`: the face's (sans 6 %, monospaced 0)
    tracking: Option<f32>,
}

impl Style {
    /// `theme::font` / `uiFont`: the look's face, bold, its letter spacing.
    pub const LOOK: Self = Self { mono: None, bold: true, tracking: None };
    /// `uiFont (.., false)`, `mono (.., false)`.
    pub const REGULAR: Self = Self { bold: false, ..Self::LOOK };
    /// A plain `FontOptions (size, bold)`: no extra letter spacing.
    pub const UNTRACKED: Self = Self { tracking: Some(0.0), ..Self::LOOK };
    /// `theme::mono` on any look.
    pub const MONO: Self = Self { mono: Some(true), ..Self::LOOK };
    /// `theme::font (..).withExtraKerningFactor (t)`.
    pub const fn tracked(t: f32) -> Self {
        Self { tracking: Some(t), ..Self::LOOK }
    }

    fn face(self) -> Option<(&'static Face, f32)> {
        let mono = self.mono.unwrap_or_else(|| USE_MONO.load(Relaxed));
        let f = &faces()?.0[usize::from(mono) * 2 + usize::from(self.bold)];
        Some((f, self.tracking.unwrap_or(if mono { 0.0 } else { SANS_TRACKING })))
    }
}

/// The terminal look's monospaced face, and the device scale, for what is painted next.
// shortcut: process-wide paint state, right while hosts paint editors on their one UI thread; make it per editor if a
// shell ever paints two editors at once.
static USE_MONO: AtomicBool = AtomicBool::new(false);
static SCALE: AtomicU32 = AtomicU32::new(0x3f80_0000); // 1.0
/// The style `styled` is painting in, so `width` measures in it.
static CURRENT: Mutex<Style> = Mutex::new(Style::LOOK);

pub fn begin(mono: bool, scale: f32) {
    USE_MONO.store(mono, Relaxed);
    SCALE.store(scale.to_bits(), Relaxed);
}

fn current() -> Style {
    CURRENT.lock().map_or(Style::LOOK, |c| *c)
}

/// Width of `text` at `size` (editor units) in scene units, in the face it will be drawn with.
pub fn width(text: &str, size: f32) -> f32 {
    let style = current();
    match style.face() {
        Some((f, tracking)) => f.layout(text, f.em(size / FONT, 1.0), tracking).1,
        None => goodlookindri_shell::text::width(text, size),
    }
}

/// Paints `paint`'s text in `style` (the rest of what it paints as usual).
pub fn styled(scene: &mut Scene, style: Style, paint: impl FnOnce(&mut Scene)) {
    let outer = CURRENT.lock().map(|mut c| std::mem::replace(&mut *c, style)).unwrap_or(Style::LOOK);
    let mut s = Scene::new();
    paint(&mut s);
    if let Ok(mut c) = CURRENT.lock() {
        *c = outer;
    }
    replace(&mut s, style);
    scene.cmds.append(&mut s.cmds);
}

/// A rendered text: the image, its top-left corner from the pen start on the baseline, and the advance.
struct Rendered {
    img: Arc<Image>,
    dx: i64,
    dy: i64,
    advance: f32,
}

/// text, em, colour, tracking, face (address)
type Key = (String, u32, u32, u32, usize);

/// face (address), character, em
type GlyphKey = (usize, char, u32);
type Glyph = Arc<(fontdue::Metrics, Vec<u8>)>;

/// Rendered texts, and each glyph rasterised once per face and size (the glow's copies and the rain's many
/// colours of the same glyphs reuse it).
#[derive(Default)]
struct Caches {
    texts: HashMap<Key, Rendered>,
    glyphs: HashMap<GlyphKey, Glyph>,
}

fn caches() -> &'static Mutex<Caches> {
    static CACHES: OnceLock<Mutex<Caches>> = OnceLock::new();
    CACHES.get_or_init(|| Mutex::new(Caches::default()))
}

fn render(f: &Face, tracking: f32, text: &str, em: f32, colour: Color, cache: &mut HashMap<GlyphKey, Glyph>) -> Rendered {
    let (pens, advance) = f.layout(text, em, tracking);
    let glyphs: Vec<(i64, Glyph)> = pens
        .iter()
        .map(|&(c, pen)| (pen.round() as i64, cache.entry((f as *const Face as usize, c, em.to_bits())).or_insert_with(|| Arc::new(f.font.rasterize(c, em))).clone()))
        .collect();
    // the box of all glyphs, in pixels from the pen start on the baseline (y down)
    let (mut x0, mut y0, mut x1, mut y1) = (i64::MAX, i64::MAX, i64::MIN, i64::MIN);
    for (pen, g) in &glyphs {
        let m = &g.0;
        if m.width == 0 || m.height == 0 {
            continue;
        }
        let (left, top) = (pen + i64::from(m.xmin), -i64::from(m.ymin) - m.height as i64);
        (x0, y0, x1, y1) = (x0.min(left), y0.min(top), x1.max(left + m.width as i64), y1.max(top + m.height as i64));
    }
    if x0 >= x1 {
        return Rendered { img: Arc::new(Image::new(1, 1, vec![0u32])), dx: 0, dy: 0, advance };
    }
    let (w, h) = ((x1 - x0) as usize, (y1 - y0) as usize);
    let mut coverage = vec![0u8; w * h];
    for (pen, g) in &glyphs {
        let (m, bitmap) = (&g.0, &g.1);
        let (left, top) = (pen + i64::from(m.xmin) - x0, -i64::from(m.ymin) - m.height as i64 - y0);
        for row in 0..m.height {
            for col in 0..m.width {
                let k = (top as usize + row) * w + left as usize + col;
                coverage[k] = coverage[k].max(bitmap[row * m.width + col]);
            }
        }
    }
    // As the SDK's text: light text on the dark looks gets its edges lifted, or blending thins it.
    let luma = 2 * u32::from(colour.r()) + 5 * u32::from(colour.g()) + u32::from(colour.b());
    let lift = luma > 1020;
    let alpha = colour.alpha_f();
    let px: Vec<u32> = coverage
        .iter()
        .map(|&c| {
            let cov = f32::from(c) / 255.0;
            let a = alpha * if lift { cov.powf(1.0 / 1.45) } else { cov };
            let ch = |v: u8| (f32::from(v) * a).round() as u32;
            ((a * 255.0).round() as u32) << 24 | ch(colour.r()) << 16 | ch(colour.g()) << 8 | ch(colour.b())
        })
        .collect();
    Rendered { img: Arc::new(Image::new(w as u32, h as u32, px)), dx: x0, dy: y0, advance }
}

/// Every text command left in `scene` becomes an image of the text in the JUCE build's face, placed as JUCE
/// placed it: the pen at the anchor (or centred on it), the box of ascent and descent centred on the anchor's line.
pub fn replace_text(scene: &mut Scene) {
    replace(scene, Style::LOOK);
}

fn replace(scene: &mut Scene, style: Style) {
    let Some((f, tracking)) = style.face() else { return };
    let scale = f32::from_bits(SCALE.load(Relaxed));
    let Ok(mut caches) = caches().lock() else { return };
    let Caches { texts, glyphs } = &mut *caches;
    if texts.len() > 4096 {
        texts.clear(); // shortcut: whole-cache reset, fine for an editor's few hundred strings and the rain
    }
    if glyphs.len() > 8192 {
        glyphs.clear();
    }
    for cmd in &mut scene.cmds {
        let Cmd::Text { at, text, color, size, center } = cmd else { continue };
        let em = f.em(*size / FONT, scale);
        #[cfg(test)]
        if let Ok(mut smallest) = audit::SMALLEST.lock() {
            *smallest = smallest.min(*size / FONT);
        }
        let key = (std::mem::take(text), em.to_bits(), color.0, tracking.to_bits(), f as *const Face as usize);
        let r = texts.entry(key).or_insert_with_key(|k| render(f, tracking, &k.0, em, *color, glyphs));
        let pen = (at.x * scale - if *center { r.advance * 0.5 } else { 0.0 }).round() as i64;
        let baseline = (at.y * scale + (f.ascent - f.descent) * em * 0.5).round() as i64;
        let (x, y) = ((pen + r.dx) as f32 / scale, (baseline + r.dy) as f32 / scale);
        *cmd = Cmd::Image { img: r.img.clone(), dest: Rect::new(x, y, r.img.w as f32 / scale, r.img.h as f32 / scale), opacity: 1.0 };
    }
}

/// For the text audit: the smallest JUCE height drawn, and which images are texts.
#[cfg(test)]
pub(crate) mod audit {
    use super::*;

    pub(crate) static SMALLEST: Mutex<f32> = Mutex::new(f32::MAX);
    /// The tests that paint share the process-wide paint state: one at a time.
    pub(crate) static ONE_AT_A_TIME: Mutex<()> = Mutex::new(());

    pub(crate) fn reset() {
        if let Ok(mut c) = caches().lock() {
            c.texts.clear();
        }
        if let Ok(mut s) = SMALLEST.lock() {
            *s = f32::MAX;
        }
    }
    pub(crate) fn smallest() -> f32 {
        SMALLEST.lock().map_or(0.0, |s| *s)
    }
    pub(crate) fn is_text(img: &Image) -> bool {
        caches().lock().is_ok_and(|c| c.texts.values().any(|r| r.img.id == img.id))
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use openplugin::dri::goodlookindri::scene::Point;

    #[test]
    fn text_is_drawn_in_the_juce_builds_system_fonts_where_the_system_has_them() {
        let _one = audit::ONE_AT_A_TIME.lock();
        let Some(f) = faces() else {
            eprintln!("SKIP: the JUCE build's system fonts are not installed");
            return;
        };
        begin(true, 2.0);
        assert_eq!(width("iii", 12.0), width("WWW", 12.0), "the terminal look's face is monospaced");
        assert!(f.0[3].font.lookup_glyph_index('\u{2588}') != 0, "it has the title's block cursor");
        begin(false, 2.0);
        assert!(width("iii", 12.0) < width("WWW", 12.0) * 0.6, "the other looks' face is proportional");
        let mut s = Scene::new();
        let mut tight = 0.0;
        styled(&mut s, Style::UNTRACKED, |_| tight = width("GAIN", 12.0));
        assert!(tight < width("GAIN", 12.0), "no extra letter spacing in an untracked style");
        s.text(Point::new(10.0, 10.0), "GAIN", Color(0xffff_ffff), 12.0, false);
        replace_text(&mut s);
        let Cmd::Image { img, .. } = &s.cmds[0] else { panic!("the text was not replaced") };
        assert!(img.px.iter().any(|p| p >> 24 > 200), "the text has ink");
    }
}
