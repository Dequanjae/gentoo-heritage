#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
bash tests/test.sh
for file in *.install *.sh bin/* tests/*.sh config/sxwm/heritage/*.sh;do bash -n "$file"; done
export PYTHONDONTWRITEBYTECODE=1
python3 - <<'PY'
import ast,pathlib
for folder in ('config','tests'):
 for p in pathlib.Path(folder).rglob('*.py'):ast.parse(p.read_text())
PY
python3 config/sxwm/heritage/menu.py --check
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp/repo/build/sxwm" "$tmp/home/.config"
cp -r config bin deploy.py xinitrc "$tmp/repo/"
if [ -d personal ]; then cp -r personal "$tmp/repo/";fi
cd "$tmp/repo"
export HOME="$tmp/home"
cp /bin/true build/sxwm/sxwm
echo old > "$HOME/.config/sxwmrc"
echo original > "$HOME/.xinitrc"
python3 deploy.py --xinitrc
test -x "$HOME/.local/bin/heritage-sxwm"
test -e "$HOME/.local/share/heritage/shell/dock.py"
cmp xinitrc "$HOME/.xinitrc"
python3 deploy.py --restore "$HOME"/.local/state/heritage/backups/*
grep -qx original "$HOME/.xinitrc"
grep -qx old "$HOME/.config/sxwmrc"
test ! -e "$HOME/.local/bin/heritage-sxwm"
echo 'Staged deployment and rollback passed.'
