#!/bin/sh
set -eu
cd "$(dirname "$0")"
out=${1:-build/heritage-shell}
mkdir -p "$(dirname "$out")"
libs='gio-2.0 gdk-pixbuf-2.0 pangocairo cairo-xlib x11 xinerama xext'
pkg-config --exists $libs || {
    echo 'Need GLib, GdkPixbuf, Pango, Cairo and X11 development packages' >&2
    exit 1
}
tmp=$(mktemp "$out.XXXXXX")
trap 'rm -f "$tmp"' EXIT
# shellcheck disable=SC2046
"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Wno-unused-parameter -Wno-deprecated-declarations \
    -Werror=implicit-function-declaration -Werror=incompatible-pointer-types \
    shell/*.c -o "$tmp" $(pkg-config --cflags --libs $libs) -lm
chmod 755 "$tmp"
"$tmp" --check
mv -f "$tmp" "$out"
