#!/bin/sh
# Compile the pinned release into a new source directory (no sudo needed).
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
src=${1:-"$here/build/sxwm"}
ref=f121814
patch="$here/patches/vista-titlebars.patch"
for command in git make cc pkg-config; do
    command -v "$command" >/dev/null || { echo "Missing $command" >&2; exit 1; }
done
pkg-config --exists x11 xext xft xrender xinerama xcursor gdk-pixbuf-2.0 ||
    { echo "Missing GdkPixbuf or X11 development libraries; see README.md." >&2; exit 1; }
if [ ! -e "$src" ]; then
    mkdir -p "$(dirname "$src")"
    git clone https://github.com/uint23/sxwm.git "$src"
    git -C "$src" checkout --detach "$ref"
fi
cd "$src"
git rev-parse --is-inside-work-tree >/dev/null 2>&1 ||
    { echo "Not an sxwm Git checkout: $src" >&2; exit 1; }
want=$(git rev-parse "$ref^{commit}")
have=$(git rev-parse HEAD)
[ "$have" = "$want" ] || { echo "Expected sxwm commit $ref. Use a fresh directory." >&2; exit 1; }
if git apply --reverse --check "$patch" >/dev/null 2>&1; then
    echo "Heritage patch already present."
else
    # Do not overwrite the user's old patched checkout or local changes.
    [ -z "$(git status --porcelain --untracked-files=all)" ] ||
        { echo "Checkout is not clean; use a new directory instead." >&2; exit 1; }
    git apply --check "$patch"
    git apply "$patch"
fi
make clean
make -j"${JOBS:-2}"
printf '\nBuilt %s/sxwm\n' "$PWD"
