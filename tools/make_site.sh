#!/bin/sh
# The site (GitHub Pages): site/ plus the screens from docs/shots and the version from firmware.json -> build/site
set -e
cd "$(dirname "$0")/.."
V=$(python3 -c "import json; print(json.load(open('firmware/mantris/firmware.json'))['version'])")
rm -rf build/site && mkdir -p build/site/shots build/site/media build/site/manual
cp site/style.css site/site.js build/site/
cp site/media/* build/site/media/
cp docs/shots/*.png build/site/shots/
for p in index.html ru.html manual/en.html manual/ru.html; do sed "s/@VERSION@/$V/g" "site/$p" > "build/site/$p"; done
echo "build/site ($V)"
