//! The SDK's conformance kit. Debug builds run Options::quick(); release builds every rate and block size.

use dualsone::DualSone;
use openplugin::testing::{Options, conformance};

openplugin::testing::install_allocator!();

#[test]
fn conforms() {
    let mut options = if cfg!(debug_assertions) { Options::quick() } else { Options::default() };
    // The real ceiling: Input +24 dB, Output +24 dB and the Autogain make-up (clamped to +24 dB) on a
    // full-scale input is +72 dB, a factor of 3981.
    options.max_output = 4000.0;
    conformance(DualSone::default, options).assert_pass();
}
