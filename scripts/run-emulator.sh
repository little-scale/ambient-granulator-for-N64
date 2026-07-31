#!/usr/bin/env bash
set -euo pipefail

project_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
rom="${1:-$project_dir/n64_ambient_granulator.z64}"

if command -v ares >/dev/null 2>&1; then
  ares_binary="$(command -v ares)"
elif [[ -x /Applications/ares.app/Contents/MacOS/ares ]]; then
  ares_binary="/Applications/ares.app/Contents/MacOS/ares"
else
  echo "Ares is not installed. On macOS: brew install --cask ares-emulator" >&2
  exit 1
fi

if [[ ! -s "$rom" ]]; then
  echo "ROM not found: $rom" >&2
  echo "Run scripts/build.sh first." >&2
  exit 1
fi

exec "$ares_binary" \
  --system "Nintendo 64" \
  --no-file-prompt \
  --setting "General/HomebrewMode=true" \
  --setting "Nintendo64/ExpansionPak=false" \
  --setting "Video/Blocking=true" \
  --setting "Video/ThreadedRenderer=false" \
  --setting "Video/Flush=false" \
  --setting "Video/Output=IntegerFixed" \
  --setting "Video/FixedScale=2" \
  --setting "Video/InterframeBlending=false" \
  --setting "Video/Quality=SD" \
  --setting "Video/Supersampling=false" \
  --setting "Video/DisableVideoInterfaceProcessing=false" \
  --setting "Video/WeaveDeinterlacing=false" \
  "$rom"
