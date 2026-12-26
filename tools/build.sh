#!/bin/sh
# builds MANTRIS with the VIBE FM SDK (SDK=path to a vibe-fm-sdk checkout, default ../mantris-sdk)
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
SDK=${SDK:-$ROOT/../mantris-sdk}
export PATH="$HOME/.local/bin:$PATH"
# the version on the start screen is the one in firmware.json
V=$(python3 -c "import json,sys; print(json.load(open(sys.argv[1]))['version'])" "$ROOT/firmware/mantris/firmware.json")
printf '#define MANTRIS_VERSION "%s"   /* written by tools/build.sh from firmware.json */\n' "$V" > "$ROOT/firmware/mantris/version.h"
cd "$SDK" && sh tools/build.sh "$ROOT/firmware/mantris"
mkdir -p "$ROOT/build" && cp "$SDK/build/mantris.wasm" "$SDK/build/mantris.zip" "$ROOT/build/"
echo "build/mantris.wasm"
