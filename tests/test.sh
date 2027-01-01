#!/bin/sh
# Renderer and patch integrity tests; no X server or X11 headers required.
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
git -C "$tmp" apply --numstat "$here/patches/vista-titlebars.patch"
# Extract the actual renderer header from the distributable patch.
awk '/^diff --git a\/amethyst_render\.h / {inside=1;next}
     /^diff --git / {inside=0}
     inside && /^\+/ && !/^\+\+\+/ {sub(/^\+/,"");print}' \
    "$here/patches/vista-titlebars.patch" > "$tmp/amethyst_render.h"
cc -std=c99 -pedantic -Wall -Wextra -Werror -O2 -I"$tmp" "$here/tests/render-test.c" -o "$tmp/renderer-test"
if [ "$#" = 1 ]; then "$tmp/renderer-test" "$1"; else "$tmp/renderer-test"; fi
for file in rollback.sh build-sxwm.sh xinitrc bin/heritage-terminal; do
    sh -n "$here/$file"
done
echo "Patch syntax, renderer, and shell syntax checks passed."
