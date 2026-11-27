#!/bin/bash
# ptsl.sh <command> [json body]: one PTSL call with a registered session id (cached next to this script)
P=/Volumes/Developer/Dependencies/PTSL_SDK_CPP.2026.11.0.1360578/install/x86_64_arm64/Release/ptslcmd/ptslcmd
F="$(dirname "$0")/ptsl.id"
nc -z 127.0.0.1 31416 2>/dev/null || { echo "no PTSL listener" >&2; exit 2; }
if [ ! -s "$F" ]; then
  "$P" RegisterConnection -json_request '{"company_name":"OpenGrid","application_name":"DualSone QA"}' > "$F.out" 2>&1
  grep -o '"session_id[^,}]*' "$F.out" | head -1 | sed -E 's/.*:[ \\"]*([^"\\]+).*/\1/' > "$F"
fi
"$P" "$1" -json_request "${2:-{\}}" -header:session_id "$(cat "$F")" 2>&1
