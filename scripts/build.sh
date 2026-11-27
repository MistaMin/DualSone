#!/bin/sh
# Builds DualSone's macOS bundles into dist/rust/: VST3, Audio Unit, CLAP, LV2 and, when an AAX SDK is
# found, AAX. Universal (arm64 and x86_64), macOS 11.0.
#   scripts/build.sh
# OpenPluginSDK (with GoodLookin DRI in its tree) is expected at ../../Dependencies, at the revision below.
# Third-party SDKs: set VST3_SDK, AU_SDK and AAX_SDK, or keep them in a Dependencies or SDKs folder nearby.
# Signing is optional and only from the environment (the SDK's scripts/build_plugin.sh --help).
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SDK="$(cd "$ROOT/../../Dependencies/OpenPluginSDK" && pwd)"
SDK_REV=07f97e1f8fe6a2be3a3cfc2f390f81b01837f077

find_sdk() { # env override, then folder names under nearby Dependencies or SDKs folders
  if [ -n "$1" ] && [ -d "$1" ]; then echo "$1"; return 0; fi
  shift
  for base in "$ROOT/.." "$ROOT/../.." "$ROOT/../Dependencies" "$ROOT/../../Dependencies" "$ROOT/../SDKs" "$ROOT/../../SDKs" "$HOME/Dependencies" "$HOME/SDKs"; do
    for rel in "$@"; do
      [ -d "$base/$rel" ] && { (cd "$base/$rel" && pwd); return 0; }
    done
  done
  return 1
}
VST3_SDK="$(find_sdk "$VST3_SDK" vst3sdk)" || { echo "VST3 SDK not found; set VST3_SDK" >&2; exit 1; }
AU_SDK="$(find_sdk "$AU_SDK" AudioUnitSDK)" || { echo "AudioUnitSDK not found; set AU_SDK" >&2; exit 1; }
FORMATS="${DS_FORMATS:-vst3,au,clap,lv2,aax}"
case ",$FORMATS," in
  *,aax,*)
    if AAX_SDK="$(find_sdk "$AAX_SDK" aax-sdk-2-8-1)"; then :
    elif [ -n "${DS_FORMATS:-}" ]; then echo "AAX SDK not found; set AAX_SDK" >&2; exit 1  # asked for by name
    else AAX_SDK=""; FORMATS="${FORMATS%,aax}"; echo "no AAX SDK: AAX is not built" >&2; fi ;;
  *) AAX_SDK="" ;;
esac

[ "$(git -C "$SDK" rev-parse HEAD 2>/dev/null)" = "$SDK_REV" ] || echo "note: OpenPluginSDK is not at $SDK_REV" >&2

VERSION="$(sed -n 's/^version = "\(.*\)"/\1/p' "$ROOT/Cargo.toml" | head -1)"

# The identity is the JUCE releases' (pinned in src/lib.rs): the AU codes Dsne / OpGr, bundle id com.opengrid.dualsone.
"$SDK/scripts/build_plugin.sh" --manifest-path "$ROOT/Cargo.toml" --name DualSone --version "$VERSION" \
  --bundle-id com.opengrid.dualsone --manufacturer OpenGrid \
  --ttl-bin lv2_ttl --editor --tail --aax-pages --formats "$FORMATS" --archs "${DS_ARCHS:-universal}" \
  --vst3-sdk "$VST3_SDK" --au-sdk "$AU_SDK" ${AAX_SDK:+--aax-sdk "$AAX_SDK"} \
  --out "$ROOT/dist/rust" --work-dir "$ROOT/build-op"
