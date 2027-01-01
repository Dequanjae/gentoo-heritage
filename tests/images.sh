#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export HOME=$tmp
cc -std=c11 -O2 -Ishell shell/images.c shell/png_import.c tests/images.c -o "$tmp/check" \
    $(pkg-config --cflags --libs glib-2.0 libwebp) -lm
ldd "$tmp/check" | tee "$tmp/deps"
if grep -E 'libpng[0-9]*[.]so' "$tmp/deps"; then exit 1; fi
cd "$tmp"
convert -size 4x2 xc:'#ff000080' PNG32:red.png
convert -size 4x2 xc:'#0000ff80' PNG32:blue.png
cp red.png 'app icon.png'
cp blue.png expected.png
touch -r 'app icon.png' blue.png
echo '<svg width="4" height="2" xmlns="http://www.w3.org/2000/svg"><rect width="4" height="2" fill="#ff0000"/></svg>' >test.svg
mkdir -p exports/share/icons/hicolor/128x128/apps
cp test.svg exports/share/icons/hicolor/128x128/apps/org.example.HeritageTest.svg
XDG_DATA_DIRS="$tmp/exports/share:/usr/share" PATH=/nonexistent ./check
cmp before.png red.png
cmp 'app icon.png' expected.png
test "$(find .cache/shell -name '*.webp' | wc -l)" = 2
echo "Image scaling, alpha, cache reuse, repair and refresh passed."
