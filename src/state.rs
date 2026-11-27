//! Session state. The port writes and reads the JUCE build's own format, so a session saved by any
//! DualSone opens in any other, in both directions:
//!
//!   "VC2!" (u32 LE magic 0x21324356), u32 LE length of the XML, UTF-8 XML, a zero byte;
//!   XML: `<DualLoudnessComp skin="n"><PARAM id="threshold" value="-18.0"/>...</DualLoudnessComp>`
//!   with plain values and the look (`skin`, absent when none was chosen).
//!
//! Where the old builds' hosts wrapped it: VST3 component state (the blob, then JUCE's private trailer),
//! the Audio Unit ClassInfo dictionary (key `jucePluginState`), the AAX chunk (`juce`, then the blob) and
//! CLAP (the blob alone). A state is read whole and checked before anything changes.

use openplugin::core::foreign_state::{ForeignStateKind, plist, xml};

use crate::params::{COUNT, PARAMS};

const MAGIC: &[u8; 4] = b"VC2!";
const ROOT: &str = "DualLoudnessComp";

pub struct Loaded {
    pub values: [f32; COUNT],
    /// the look, -1 when the session has none
    pub skin: i32,
}

pub fn encode(values: &[f32; COUNT], skin: i32) -> Vec<u8> {
    let mut x = String::from("<?xml version=\"1.0\" encoding=\"UTF-8\"?> <");
    x.push_str(ROOT);
    if skin >= 0 {
        x.push_str(&format!(" skin=\"{skin}\""));
    }
    x.push('>');
    // JUCE writes the parameters sorted by id; keep its order so the bytes compare
    let mut order: Vec<usize> = (0..COUNT).collect();
    order.sort_by_key(|&i| PARAMS[i].id);
    for i in order {
        x.push_str(&format!("<PARAM id=\"{}\" value=\"{:?}\"/>", PARAMS[i].id, f64::from(values[i])));
    }
    x.push_str("</");
    x.push_str(ROOT);
    x.push('>');
    let mut out = Vec::with_capacity(x.len() + 9);
    out.extend_from_slice(MAGIC);
    out.extend_from_slice(&(x.len() as u32).to_le_bytes()); // the zero byte is not counted
    out.extend_from_slice(x.as_bytes());
    out.push(0);
    out
}

/// A blob as written by `encode` or any JUCE build of DualSone; `None` for anything else.
/// `defaults` fill parameters an older version did not have (Input before 1.1.0, Autogain and Delta
/// before 1.1.1).
pub fn decode(data: &[u8], defaults: &[f32; COUNT]) -> Option<Loaded> {
    let body = data.strip_prefix(MAGIC)?;
    let len = u32::from_le_bytes(body.get(..4)?.try_into().ok()?) as usize;
    let text = body.get(4..4 + len)?;
    let text = text.strip_suffix(&[0]).unwrap_or(text);
    let root = xml::parse(text).ok()?;
    if root.name != ROOT {
        return None;
    }
    let skin = match root.attr("skin") {
        Some(s) => s.trim().parse::<i32>().ok().filter(|s| *s >= 0)?,
        None => -1,
    };
    let mut values = *defaults;
    let mut seen = [false; COUNT];
    for p in root.children_named("PARAM") {
        let id = p.attr("id")?;
        let value: f64 = p.attr("value")?.trim().parse().ok()?;
        if !value.is_finite() {
            return None;
        }
        // an id this build does not know: a newer version's, kept out (a later build adds at the end)
        if let Some(i) = PARAMS.iter().position(|q| q.id == id) {
            if seen[i] {
                return None;
            }
            seen[i] = true;
            values[i] = PARAMS[i].clamp(value as f32);
        }
    }
    seen.iter().any(|s| *s).then_some(Loaded { values, skin })
}

/// The state a JUCE build of DualSone saved through a VST3, Audio Unit or AAX host.
pub fn decode_foreign(kind: ForeignStateKind, data: &[u8], defaults: &[f32; COUNT]) -> Option<Loaded> {
    match kind {
        ForeignStateKind::Vst3Component => decode(data, defaults),
        ForeignStateKind::AaxChunk => decode(data.strip_prefix(b"juce")?, defaults),
        ForeignStateKind::AuClassInfo => {
            let dict = plist::parse(data).ok()?;
            decode(dict.get("jucePluginState")?.as_data()?, defaults)
        }
        _ => None,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn defaults() -> [f32; COUNT] {
        std::array::from_fn(|i| PARAMS[i].default)
    }

    #[test]
    fn round_trips_bit_for_bit() {
        let mut v = defaults();
        v[crate::params::FAST_ATTACK] = 3.702_795_5;
        let a = encode(&v, 2);
        let l = decode(&a, &defaults()).unwrap();
        assert_eq!(l.values, v);
        assert_eq!(l.skin, 2);
        assert_eq!(encode(&l.values, l.skin), a);
    }

    #[test]
    fn refuses_what_it_does_not_know() {
        let d = defaults();
        let a = encode(&d, -1);
        assert!(decode(&a[..a.len() - 10], &d).is_none());
        assert!(decode(b"VC2!\xff\xff\xff\xff", &d).is_none());
        assert!(decode(b"something else", &d).is_none());
        let other = String::from_utf8_lossy(&a).replace(ROOT, "Other");
        assert!(decode(other.as_bytes(), &d).is_none());
        let nan = String::from_utf8_lossy(&a).replace("value=\"-18.0\"", "value=\"nan\"");
        assert!(decode(nan.as_bytes(), &d).is_none());
    }
}
