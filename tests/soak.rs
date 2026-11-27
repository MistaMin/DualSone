//! Many seeds of the conformance kit, and the strict hostile-input fuzz. Ignored in a plain `cargo test`;
//! the commit tester runs them with `--ignored`. OPENPLUGIN_SOAK_SEEDS sets the number of seeds.

use dualsone::DualSone;
use openplugin::testing::{Options, conformance};

openplugin::testing::install_allocator!();

fn seeds() -> u64 {
    std::env::var("OPENPLUGIN_SOAK_SEEDS").ok().and_then(|s| s.parse().ok()).unwrap_or(24)
}

/// Input +24 dB, Output +24 dB and the Autogain make-up (+24 dB at most) on a full-scale input.
const MAX_OUTPUT: f32 = 4000.0;

#[test]
#[ignore]
fn soak_many_seeds() {
    for seed in 1..=seeds() {
        let report = conformance(DualSone::default, Options { fuzz_sessions: 12, max_output: MAX_OUTPUT, ..Options::default() }.with_seed(seed));
        assert!(report.passed(), "seed {seed}:\n{report}");
    }
}

// Longer fuzz, not strict about the output: the audio path is the input delayed times a gain, so a NaN or a
// denormal the host sends comes out 45 ms later, once, as in the JUCE releases. Every format shell sets
// flush-to-zero around `process` (JUCE: ScopedNoDenormals), so a host never feeds it denormals; neither ever
// reaches the detectors' state (the soak and the conformance kit check that).
#[test]
#[ignore]
fn fuzz_long() {
    let options = Options { fuzz_sessions: 32, max_output: MAX_OUTPUT, ..Options::default() };
    conformance(DualSone::default, options).assert_pass();
}
