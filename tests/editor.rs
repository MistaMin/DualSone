//! The editor: every parameter has a control (a parameter with no control is a GUI item left out), every
//! look paints, and the look and the waterfall work as the JUCE editor's did.

use std::sync::atomic::Ordering::Relaxed;

use dualsone::shared::Shared;
use dualsone::ui::{DualSoneEditor, theme::Skin};
use dualsone::{DualSone, PARAMS};
use openplugin::core::editor::{AccessRole, Key, Modifiers};
use openplugin::core::{Editor, EditorHost};
use openplugin::prelude::*;

fn editor_for(plugin: &DualSone) -> DualSoneEditor {
    // the machine default goes to a scratch folder, never the user's settings
    dualsone::ui::use_settings_dir(std::env::temp_dir().join(format!("dualsone-editor-test-{}", std::process::id())));
    let mut e = DualSoneEditor::new(EditorHost::detached());
    e.bind(plugin.editor_state());
    e
}

#[test]
fn every_parameter_has_exactly_one_control_named_after_it() {
    let plugin = DualSone::default();
    let e = editor_for(&plugin);
    let nodes = e.accessibility_nodes();
    for p in PARAMS.iter() {
        let n = nodes.iter().filter(|n| n.label == p.name).count();
        assert_eq!(n, 1, "{} has {n} controls", p.name);
    }
    // and the controls sit inside the window, without overlapping each other
    let rects: Vec<_> = nodes.iter().filter(|n| PARAMS.iter().any(|p| p.name == n.label)).map(|n| n.rect).collect();
    for (i, a) in rects.iter().enumerate() {
        assert!(a.x >= 0.0 && a.y >= 0.0 && a.x + a.w <= 1000.0 && a.y + a.h <= 636.0, "{a:?}");
        for b in &rects[i + 1..] {
            let overlap = a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
            assert!(!overlap, "{a:?} overlaps {b:?}");
        }
    }
    assert!(nodes.iter().any(|n| n.label == "Waterfall" && n.role == AccessRole::Switch));
}

#[test]
fn every_look_and_both_waterfall_views_paint() {
    let mut plugin = DualSone::default();
    plugin.prepare(48000.0, 512, 2);
    let mut e = editor_for(&plugin);
    for skin in [Skin::Cyber, Skin::Modern, Skin::Dark, Skin::Matrix] {
        e.set_skin(skin, false);
        for (open, three_d) in [(false, true), (true, true), (true, false)] {
            e.set_waterfall_open(open);
            e.set_waterfall_3d(three_d);
            let mut l = vec![0.25f32; 512];
            let mut r = vec![-0.25f32; 512];
            let mut io: [&mut [f32]; 2] = [&mut l, &mut r];
            plugin.process(&mut io, 512);
            e.tick(1.0 / 30.0);
            let f = e.render(1.0);
            assert_eq!((f.width, f.height), (1000, 636));
            let distinct = f.pixels.iter().step_by(97).collect::<std::collections::HashSet<_>>().len();
            assert!(distinct > 20, "{skin:?} open {open}: a blank frame");
        }
    }
}

#[test]
fn the_look_is_saved_with_the_session_and_follows_a_loaded_one() {
    let mut plugin = DualSone::default();
    let shared = plugin.editor_state().unwrap().downcast::<Shared>().unwrap();
    let mut e = editor_for(&plugin);
    e.set_skin(Skin::Matrix, false);
    assert_eq!(shared.session_skin.load(Relaxed), Skin::Matrix as i32);
    let saved = plugin.save_state().unwrap();
    assert!(String::from_utf8_lossy(&saved).contains("skin=\"3\""));

    // a session with another look, loaded while the editor is open
    let mut other = DualSone::default();
    let other_shared = other.editor_state().unwrap().downcast::<Shared>().unwrap();
    other_shared.session_skin.store(Skin::Dark as i32, Relaxed);
    assert!(plugin.load_state(&other.save_state().unwrap()));
    e.tick(1.0 / 30.0);
    assert_eq!(e.skin(), Skin::Dark);
}

#[test]
fn clicks_switch_the_look_and_open_the_waterfall_over_the_controls() {
    let plugin = DualSone::default();
    let mut e = editor_for(&plugin);
    e.set_skin(Skin::Cyber, false);
    e.mouse_down(300.0 + 228.0 * 0.375, 24.0, 1); // the second key: MODERN
    e.mouse_up(300.0 + 228.0 * 0.375, 24.0);
    assert_eq!(e.skin(), Skin::Modern);
    e.mouse_down(400.0, 50.0, 1); // WATERFALL
    assert!(e.waterfall_open());
    // a click on a knob under the waterfall does nothing
    let before = e.accessibility_nodes().iter().find(|n| n.label == "Slow Ratio").map(|n| n.value.clone());
    e.mouse_down(380.0, 420.0, 2);
    e.mouse_up(380.0, 420.0);
    assert_eq!(e.accessibility_nodes().iter().find(|n| n.label == "Slow Ratio").map(|n| n.value.clone()), before);
    e.mouse_down(400.0, 50.0, 1);
    assert!(!e.waterfall_open());
}

/// 1/30 s of a drum-like signal (noise bursts over a low tone) through the plugin, then one editor tick.
fn play_a_tick(plugin: &mut DualSone, e: &mut DualSoneEditor, t: &mut usize) {
    let mut seed = *t as u32 | 1;
    let (mut l, mut r) = (vec![0.0f32; 1600], vec![0.0f32; 1600]);
    for i in 0..1600 {
        seed = seed.wrapping_mul(1664525).wrapping_add(1013904223);
        let noise = (seed >> 9) as f32 / (1u32 << 23) as f32 * 2.0 - 1.0;
        let env = if *t % 24000 < 2400 { 1.0 - (*t % 24000) as f32 / 2400.0 } else { 0.0 };
        let tone = 0.3 * (*t as f32 * 2.0 * std::f32::consts::PI * 110.0 / 48000.0).sin();
        (l[i], r[i]) = (tone + 0.6 * env * noise, 0.9 * tone + 0.5 * env * noise);
        *t += 1;
    }
    plugin.process(&mut [&mut l[..], &mut r[..]], 1600);
    e.tick(1.0 / 30.0);
}

#[test]
fn under_the_open_waterfall_the_controls_neither_hover_nor_take_keys() {
    let mut plugin = DualSone::default();
    plugin.prepare(48000.0, 512, 2);
    let mut e = editor_for(&plugin);
    e.set_waterfall_open(true);
    let _ = e.render(1.0);
    let knob = e.accessibility_nodes().into_iter().find(|n| n.label == "Slow Ratio").unwrap().rect;
    e.mouse_move(knob.x + knob.w * 0.5, knob.y + knob.h * 0.5);
    assert_eq!(e.damage(), Some(vec![]), "hovering a covered knob repainted the editor");
    assert!(!e.key_down(Key::Up, Modifiers::default()), "a key went to a covered control");
}

#[test]
fn the_open_waterfall_is_not_redrawn_when_no_audio_arrives() {
    let mut plugin = DualSone::default();
    plugin.prepare(48000.0, 512, 2);
    let mut e = editor_for(&plugin);
    e.set_waterfall_open(true);
    let mut t = 0;
    for _ in 0..10 {
        play_a_tick(&mut plugin, &mut e, &mut t);
        let _ = e.render(1.0);
    }
    play_a_tick(&mut plugin, &mut e, &mut t);
    assert_ne!(e.damage(), Some(vec![]), "new audio redraws it");
    let _ = e.render(1.0);
    e.tick(1.0 / 30.0); // the host stopped calling process
    assert_eq!(e.damage(), Some(vec![]));
}

/// The fastest of 10 frames at 2x after 3 s of audio, against the JUCE build's budget (its PluginTests: 2D and the
/// closed editor inside a 30 Hz frame, 3D at 2x 45 ms). The fastest frame is the code's cost, not the machine's
/// load, so a busy machine does not fail it and a slower painter still does.
#[test]
#[cfg_attr(debug_assertions, ignore = "timing: runs in cargo test --release")]
fn painting_at_2x_stays_inside_the_juce_builds_budget() {
    let mut plugin = DualSone::default();
    plugin.prepare(48000.0, 2048, 2);
    plugin.set_param("threshold", -30.0);
    let mut e = editor_for(&plugin);
    e.param_changed(dualsone::params::THRESHOLD, -30.0);
    let mut t = 0;
    for (name, open, three_d, budget_ms) in [("closed", false, true, 33.0), ("3D waterfall", true, true, 45.0), ("2D waterfall", true, false, 33.0)] {
        e.set_waterfall_open(open);
        e.set_waterfall_3d(three_d);
        for _ in 0..90 {
            play_a_tick(&mut plugin, &mut e, &mut t);
            let _ = e.render(2.0);
        }
        let fastest = (0..10)
            .map(|_| {
                play_a_tick(&mut plugin, &mut e, &mut t);
                let start = std::time::Instant::now();
                let _ = e.render(2.0);
                start.elapsed().as_secs_f64() * 1e3
            })
            .fold(f64::MAX, f64::min);
        println!("{name}: {fastest:.1} ms at 2x");
        assert!(fastest < budget_ms, "{name}: {fastest:.1} ms at 2x, budget {budget_ms} ms");
    }
}
