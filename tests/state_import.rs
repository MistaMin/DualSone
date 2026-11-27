//! Sessions saved by the JUCE 1.1.1 release open in the port: the states captured from the signed
//! release bundles (`openplugin-port capture`, tests/fixtures/juce-1.1.1) load, through every format's
//! container, with every parameter where the release had it.

use std::path::Path;

use dualsone::{DualSone, PARAMS};
use openplugin::core::foreign_state::ForeignStateKind;
use openplugin::prelude::*;

const DIR: &str = concat!(env!("CARGO_MANIFEST_DIR"), "/tests/fixtures/juce-1.1.1");

fn blob(name: &str) -> Vec<u8> {
    std::fs::read(Path::new(DIR).join(name)).expect(name)
}

fn values(p: &DualSone) -> Vec<f32> {
    p.values().to_vec()
}

#[test]
fn vst3_states_load_with_every_value_the_release_read_back() {
    let manifest: serde_json::Value = serde_json::from_slice(&blob("dualsone.vst3.capture.json")).unwrap();
    for state in manifest["states"].as_array().unwrap() {
        let file = state["blobs"][0]["file"].as_str().unwrap();
        let mut p = DualSone::default();
        assert!(p.load_foreign_state(ForeignStateKind::Vst3Component, &blob(file)), "{file}");
        for c in state["params"].as_array().unwrap() {
            let name = c["name"].as_str().unwrap();
            let Some(i) = PARAMS.iter().position(|q| q.name == name) else { continue }; // JUCE's own Bypass
            let want = c["normalized"].as_f64().unwrap() as f32;
            let got = PARAMS[i].to_normalized(p.values()[i]);
            // JUCE snaps choices and whole steps on load; compare where the value landed
            let want = PARAMS[i].to_normalized(PARAMS[i].from_normalized(want));
            assert!((got - want).abs() < 1e-4, "{file} {name}: {got} vs {want}");
        }
    }
}

#[test]
fn every_format_of_the_same_session_loads_the_same_values() {
    let mut vst3 = DualSone::default();
    assert!(vst3.load_foreign_state(ForeignStateKind::Vst3Component, &blob("dualsone.vst3.blobs/001-set.vst3-component.bin")));
    let mut clap = DualSone::default();
    assert!(clap.load_state(&blob("dualsone.clap.blobs/001-set.clap-state.bin")));
    let mut au = DualSone::default();
    assert!(au.load_foreign_state(ForeignStateKind::AuClassInfo, &blob("dualsone.au.blobs/001-set.au-classinfo.bin")));
    // the AAX chunk is the same blob behind JUCE's chunk id
    let mut chunk = b"juce".to_vec();
    chunk.extend_from_slice(&blob("dualsone.clap.blobs/001-set.clap-state.bin"));
    let mut aax = DualSone::default();
    assert!(aax.load_foreign_state(ForeignStateKind::AaxChunk, &chunk));

    assert_ne!(values(&vst3), values(&DualSone::default()), "the set state is not the defaults");
    assert_eq!(values(&clap), values(&vst3));
    assert_eq!(values(&au), values(&vst3));
    assert_eq!(values(&aax), values(&vst3));
}

#[test]
fn defaults_load_as_defaults() {
    let mut p = DualSone::default();
    assert!(p.load_foreign_state(ForeignStateKind::Vst3Component, &blob("dualsone.vst3.blobs/000-default.vst3-component.bin")));
    // JUCE stored its defaults after a float round trip through 0..1 (800 ms as 799.9999 ms)
    for (got, want) in values(&p).iter().zip(values(&DualSone::default())) {
        assert!((got - want).abs() <= want.abs() * 1e-6, "{got} vs {want}");
    }
}

#[test]
fn a_damaged_session_changes_nothing() {
    let good = blob("dualsone.vst3.blobs/001-set.vst3-component.bin");
    let mut p = DualSone::default();
    let before = values(&p);
    assert!(!p.load_foreign_state(ForeignStateKind::Vst3Component, &good[..good.len() / 2]));
    assert!(!p.load_foreign_state(ForeignStateKind::AuClassInfo, &good));
    assert!(!p.load_foreign_state(ForeignStateKind::Vst3Controller, &good));
    assert!(!p.load_state(b"not a state"));
    assert_eq!(values(&p), before);
}
