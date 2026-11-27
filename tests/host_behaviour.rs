//! Host behaviour the conformance kit does not drive.

use dualsone::DualSone;
use openplugin::prelude::*;

fn run(plugin: &mut DualSone, buffers: &mut [Vec<f32>], frames: usize) {
    let mut io: Vec<&mut [f32]> = buffers.iter_mut().map(|c| c.as_mut_slice()).collect();
    plugin.process(&mut io, frames);
}

fn finite(buffers: &[Vec<f32>]) -> bool {
    buffers.iter().flatten().all(|s| s.is_finite())
}

#[test]
fn process_before_prepare_is_defined() {
    let mut plugin = DualSone::default();
    let mut buffers = vec![vec![0.5; 64]; 2];
    run(&mut plugin, &mut buffers, 64);
    assert!(finite(&buffers));
}

#[test]
fn a_rate_change_without_a_reset_keeps_working() {
    let mut plugin = DualSone::default();
    plugin.prepare(44100.0, 512, 2);
    run(&mut plugin, &mut vec![vec![0.25; 512]; 2], 512);
    plugin.prepare(96000.0, 512, 2); // a device switch: no reset in between
    assert_eq!(plugin.latency(), 4320, "45 ms at 96 kHz");
    for _ in 0..200 {
        let mut buffers = vec![vec![0.25; 512]; 2];
        run(&mut plugin, &mut buffers, 512);
        assert!(finite(&buffers));
    }
}

#[test]
fn every_frame_count_up_to_the_buffer_length_works() {
    let mut plugin = DualSone::default();
    plugin.prepare(48000.0, 4096, 2);
    for frames in [1usize, 2, 3, 7, 64, 333, 2047, 2048, 2049, 4096] {
        let mut buffers = vec![vec![0.1; 4096]; 2];
        run(&mut plugin, &mut buffers, frames);
        assert!(finite(&buffers), "frames = {frames}");
    }
}

#[test]
fn latency_is_45_ms_and_the_audio_path_is_a_pure_delay_below_threshold() {
    let mut plugin = DualSone::default();
    plugin.prepare(48000.0, 512, 2);
    assert_eq!(plugin.latency(), 2160);
    // -60 dBFS noise-free tone: far under the -18 LUFS threshold, so the output is the delayed input exactly
    let input: Vec<f32> = (0..48000).map(|i| 0.001 * (i as f32 * 0.05).sin()).collect();
    let mut out = Vec::new();
    for block in input.chunks(512) {
        let mut b = vec![block.to_vec(), block.to_vec()];
        run(&mut plugin, &mut b, block.len());
        out.extend_from_slice(&b[0]);
    }
    for i in 2160..48000 {
        assert_eq!(out[i].to_bits(), input[i - 2160].to_bits(), "sample {i}");
    }
}
