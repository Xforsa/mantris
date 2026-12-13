#!/bin/sh
# builds MANTRIS with the VIBE FM SDK (SDK=path to a vibe-fm-sdk checkout, default ../mantris-sdk)
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
SDK=${SDK:-$ROOT/../mantris-sdk}
export PATH="$HOME/.local/bin:$PATH"
cd "$SDK" && sh tools/build.sh "$ROOT/firmware/mantris"
mkdir -p "$ROOT/build" && cp "$SDK/build/mantris.wasm" "$SDK/build/mantris.zip" "$ROOT/build/"
echo "build/mantris.wasm"
