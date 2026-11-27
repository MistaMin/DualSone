//! The JUCE releases' identity: every pin usable, and the ids hosts stored for 1.0.0 to 1.1.1.

use dualsone::{DualSone, PARAMS};
use openplugin::prelude::*;

#[test]
fn every_pin_is_usable() {
    let plugin = DualSone::default();
    let errors = openplugin::core::identity::check_pins(&plugin);
    assert!(errors.is_empty(), "{errors:?}");
    assert!(plugin.vst3_ids().is_some_and(|ids| ids.is_valid()));
}

#[test]
fn parameter_ids_are_the_juce_ones_in_the_juce_order() {
    let ids: Vec<&str> = PARAMS.iter().map(|p| p.id).collect();
    assert_eq!(
        ids,
        [
            "detector", "mode", "threshold", "mix", "output", "slowOn", "slowRatio", "slowAttack", "slowRelease", "slowWindow",
            "fastOn", "fastCrest", "fastRatio", "fastAttack", "fastRelease", "fastLookahead", "input", "autoGain", "delta"
        ]
    );
}
