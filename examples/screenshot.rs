//! Renders the editor offscreen after some audio, in every look (and the waterfall views), to PPM files:
//!   cargo run --release --example screenshot -- <out dir> [scale]
//! Also prints the time each frame took to paint.

use std::io::Write;
use std::time::Instant;

use dualsone::DualSone;
use dualsone::ui::{DualSoneEditor, theme::Skin};
use openplugin::core::{Editor, EditorHost};
use openplugin::prelude::*;

fn write_ppm(path: &std::path::Path, f: &openplugin::core::Frame) {
    let mut out = Vec::with_capacity(f.pixels.len() * 3 + 32);
    write!(out, "P6\n{} {}\n255\n", f.width, f.height).unwrap();
    for p in f.pixels {
        out.extend_from_slice(&[(p >> 16) as u8, (p >> 8) as u8, *p as u8]);
    }
    std::fs::write(path, out).unwrap();
}

fn main() {
    let args: Vec<String> = std::env::args().collect();
    let dir = std::path::PathBuf::from(args.get(1).map_or("screenshots", String::as_str));
    let scale: f32 = args.get(2).and_then(|s| s.parse().ok()).unwrap_or(2.0);
    std::fs::create_dir_all(&dir).unwrap();

    let mut plugin = DualSone::default();
    plugin.prepare(48000.0, 512, 2);
    plugin.set_param("threshold", -30.0);
    let state = plugin.editor_state();
    let mut editor = DualSoneEditor::new(EditorHost::detached());
    editor.bind(state);
    for (i, p) in dualsone::PARAMS.iter().enumerate() {
        editor.param_changed(i, plugin.param(p.id).unwrap_or(p.default));
    }

    // 4 s of a drum-like test signal: noise bursts over a low tone
    let mut seed = 1u32;
    let mut t = 0usize;
    for _ in 0..(4 * 48000 / 512) {
        let mut l = vec![0.0f32; 512];
        let mut r = vec![0.0f32; 512];
        for i in 0..512 {
            seed = seed.wrapping_mul(1664525).wrapping_add(1013904223);
            let noise = (seed >> 9) as f32 / (1u32 << 23) as f32 * 2.0 - 1.0;
            let env = if (t % 24000) < 2400 { 1.0 - (t % 24000) as f32 / 2400.0 } else { 0.0 };
            let tone = 0.3 * (t as f32 * 2.0 * std::f32::consts::PI * 110.0 / 48000.0).sin();
            l[i] = tone + 0.6 * env * noise;
            r[i] = tone * 0.9 + 0.5 * env * noise;
            t += 1;
        }
        let mut io: [&mut [f32]; 2] = [&mut l, &mut r];
        plugin.process(&mut io, 512);
        editor.tick(512.0 / 48000.0);
    }

    for (skin, name) in [(Skin::Cyber, "cyber"), (Skin::Modern, "modern"), (Skin::Dark, "dark"), (Skin::Matrix, "matrix")] {
        editor.set_skin(skin, false);
        editor.tick(0.0);
        let start = Instant::now();
        let f = editor.render(scale);
        let ms = start.elapsed().as_secs_f64() * 1e3;
        write_ppm(&dir.join(format!("{name}.ppm")), &f);
        println!("{name}: {}x{} in {ms:.1} ms", f.width, f.height);
    }
    // steady state: one tick (1/30 s of audio) and one frame, as a host does
    let tick = |plugin: &mut DualSone, editor: &mut DualSoneEditor, t: &mut usize, seed: &mut u32| {
        for _ in 0..3 {
            let mut l = vec![0.0f32; 533];
            let mut r = vec![0.0f32; 533];
            for i in 0..533 {
                *seed = seed.wrapping_mul(1664525).wrapping_add(1013904223);
                let noise = (*seed >> 9) as f32 / (1u32 << 23) as f32 * 2.0 - 1.0;
                let env = if (*t % 24000) < 2400 { 1.0 - (*t % 24000) as f32 / 2400.0 } else { 0.0 };
                let tone = 0.3 * (*t as f32 * 2.0 * std::f32::consts::PI * 110.0 / 48000.0).sin();
                l[i] = tone + 0.6 * env * noise;
                r[i] = tone * 0.9 + 0.5 * env * noise;
                *t += 1;
            }
            let mut io: [&mut [f32]; 2] = [&mut l, &mut r];
            plugin.process(&mut io, 533);
        }
        editor.tick(1.0 / 30.0);
    };
    for (name, open, three_d) in [("closed", false, true), ("waterfall3d", true, true), ("waterfall2d", true, false)] {
        editor.set_skin(Skin::Cyber, false);
        editor.set_waterfall_open(open);
        editor.set_waterfall_3d(three_d);
        for _ in 0..90 {
            tick(&mut plugin, &mut editor, &mut t, &mut seed);
            let _ = editor.render(scale);
        }
        let mut times = Vec::new();
        for _ in 0..30 {
            tick(&mut plugin, &mut editor, &mut t, &mut seed);
            let start = Instant::now();
            let _ = editor.render(scale);
            times.push(start.elapsed().as_secs_f64() * 1e3);
        }
        times.sort_by(f64::total_cmp);
        println!("{name}: median {:.1} ms, worst {:.1} ms per tick at {scale}x", times[15], times[29]);
        editor.damage_all();
        let f = editor.render(scale);
        write_ppm(&dir.join(format!("{name}.ppm")), &f);
    }
}
