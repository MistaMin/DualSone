//! Paints the editor tick after tick with audio running, for profiling (`sample <pid>`):
//!   cargo run --release --example paint_profile -- [seconds] [scale] [open] [3d]
use std::time::Instant;

use dualsone::DualSone;
use dualsone::ui::DualSoneEditor;
use openplugin::core::{Editor, EditorHost};
use openplugin::prelude::*;

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let seconds: f64 = a.get(1).and_then(|s| s.parse().ok()).unwrap_or(10.0);
    let scale: f32 = a.get(2).and_then(|s| s.parse().ok()).unwrap_or(2.0);
    let open = a.get(3).is_some_and(|s| s == "open");
    let three_d = !a.get(4).is_some_and(|s| s == "2d");
    let mut plugin = DualSone::default();
    plugin.prepare(48000.0, 512, 2);
    plugin.set_param("threshold", -30.0);
    let mut editor = DualSoneEditor::new(EditorHost::detached());
    editor.bind(plugin.editor_state());
    editor.set_waterfall_open(open);
    editor.set_waterfall_3d(three_d);
    let (mut seed, mut t) = (1u32, 0usize);
    let start = Instant::now();
    let (mut frames, mut paint) = (0u32, 0.0f64);
    while start.elapsed().as_secs_f64() < seconds {
        for _ in 0..3 {
            let mut l = vec![0.0f32; 533];
            let mut r = vec![0.0f32; 533];
            for i in 0..533 {
                seed = seed.wrapping_mul(1664525).wrapping_add(1013904223);
                let noise = (seed >> 9) as f32 / (1u32 << 23) as f32 * 2.0 - 1.0;
                let env = if t % 24000 < 2400 { 1.0 - (t % 24000) as f32 / 2400.0 } else { 0.0 };
                let tone = 0.3 * (t as f32 * 2.0 * std::f32::consts::PI * 110.0 / 48000.0).sin();
                l[i] = tone + 0.6 * env * noise;
                r[i] = tone * 0.9 + 0.5 * env * noise;
                t += 1;
            }
            let mut io: [&mut [f32]; 2] = [&mut l, &mut r];
            plugin.process(&mut io, 533);
        }
        let p = Instant::now();
        editor.tick(1.0 / 30.0);
        let _ = editor.render(scale);
        paint += p.elapsed().as_secs_f64();
        frames += 1;
    }
    println!("{frames} ticks, {:.1} ms per tick and frame (open {open}, 3d {three_d}, {scale}x)", paint * 1e3 / f64::from(frames));
}
