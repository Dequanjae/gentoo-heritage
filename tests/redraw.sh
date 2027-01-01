#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
baseline=${1:?Pass a checkout of the reference revision}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export HOME=$tmp
for variant in reference candidate; do
    dir=./shell
    libs='xft xrender libwebp'
    if [[ $variant == reference ]]; then
        dir=$baseline/shell
        libs='pangocairo cairo-xlib gdk-pixbuf-2.0'
    fi
    objects=()
    for source in "$dir"/*.c; do
        case "$source" in */main.c|*/x11.c) continue ;; esac
        objects+=("$source")
    done
    cc -std=c11 -O2 -I"$dir" tests/redraw.c "${objects[@]}" \
       -o "$tmp/$variant" $(pkg-config --cflags --libs gio-2.0 $libs x11 xinerama xext) -lm
done
export baseline
xvfb-run -a -s '-screen 0 1280x800x24 -noreset' bash -ec '
    for variant in reference candidate candidate reference; do
        assets="$PWD/personal"
        if [[ $variant == reference ]]; then assets="$baseline/personal"; fi
        "$HOME/$variant" "$variant" "$assets"
    done'
