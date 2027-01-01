#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export HOME=$tmp
cc -std=c11 -O2 -Ishell shell/images.c tests/images.c -o "$tmp/check" \
    $(pkg-config --cflags --libs gio-2.0 libwebp) -lm
export REAL_WEBP="$(command -v cwebp)"
cat >"$tmp/cwebp" <<'SH'
#!/bin/sh
echo call >>"$HOME/count"
exec "$REAL_WEBP" "$@"
SH
chmod +x "$tmp/cwebp"
export PATH="$tmp:$PATH"
cd "$tmp"
convert -size 4x2 xc:'#ff000080' PNG32:red.png
convert -size 4x2 xc:'#0000ff80' PNG32:blue.png
cp red.png 'app icon.png'
cp blue.png expected.png
touch -r 'app icon.png' blue.png
echo '<svg width="4" height="2" xmlns="http://www.w3.org/2000/svg"><rect width="4" height="2" fill="#ff0000"/></svg>' >test.svg
./check
cmp before.png red.png
cmp 'app icon.png' expected.png
test "$(wc -l <count)" = 3
test "$(find .cache/shell -name '*.webp' | wc -l)" = 2
echo "Image scaling, alpha, cache reuse, repair and refresh passed."
