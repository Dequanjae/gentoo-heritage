#!/bin/sh
set -eu
cd "$(dirname "$0")"
out=${1:-build/heritage-shell}
mkdir -p "$(dirname "$out")"
pkg-config --exists 'gtk+-3.0 >= 3.22' gdk-x11-3.0 x11 || {
    echo 'Need GTK 3 with X11 support and pkg-config' >&2
    exit 1
}
tmp=$(mktemp "$out.XXXXXX")
trap 'rm -f "$tmp"' EXIT
# shellcheck disable=SC2046
"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Wno-unused-parameter -Wno-deprecated-declarations \
    -Werror=implicit-function-declaration -Werror=incompatible-pointer-types \
    shell/*.c -o "$tmp" $(pkg-config --cflags --libs gtk+-3.0 gdk-x11-3.0 x11) -lm
chmod 755 "$tmp"
"$tmp" --check
mv -f "$tmp" "$out"
