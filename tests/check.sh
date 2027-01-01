#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
bash tests/test.sh
for file in *.install *.sh bin/heritage-{session,terminal,doctor} tests/*.sh config/sxwm/heritage/*.sh;do bash -n "$file"; done
export PYTHONDONTWRITEBYTECODE=1
python3 - <<'PY'
import ast,pathlib
for folder in ('config','tests'):
 for p in pathlib.Path(folder).rglob('*.py'):ast.parse(p.read_text())
PY
python3 tests/installer_test.py
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp/repo/build/sxwm" "$tmp/home/.config"
cp -r config bin deploy.py xinitrc "$tmp/repo/"
if [ -d personal ]; then cp -r personal "$tmp/repo/";fi
cd "$tmp/repo"
export HOME="$tmp/home"
cp /bin/true build/sxwm/sxwm
cp /bin/true build/heritage-shell
echo old > "$HOME/.config/sxwmrc"
echo original > "$HOME/.xinitrc"
python3 deploy.py --xinitrc
test -x "$HOME/.local/bin/heritage-sxwm"
test -x "$HOME/.local/bin/heritage-shell"
test -e "$HOME/.local/share/heritage/shell/dock.css"
test ! -e "$HOME/.local/share/heritage/shell/dock.py"
cmp xinitrc "$HOME/.xinitrc"
python3 deploy.py --restore "$HOME"/.local/state/heritage/backups/*
grep -qx original "$HOME/.xinitrc"
grep -qx old "$HOME/.config/sxwmrc"
test ! -e "$HOME/.local/bin/heritage-sxwm"
test ! -e "$HOME/.local/bin/heritage-shell"
echo 'Staged deployment and rollback passed.'
python3 - <<'PY'
from pathlib import Path
from unittest.mock import patch
import deploy
binary=Path('build/sxwm/sxwm')
original=deploy.copy
def fail_once(src,target):
    if str(src)=='bin/heritage-session':
        raise OSError('simulated deployment interruption')
    original(src,target)
try:
    with patch.object(deploy,'copy',fail_once):
        deploy.install(False,binary)
except OSError as err:assert 'simulated' in str(err)
else:raise AssertionError('Expected a simulated failure')
assert not (deploy.HOME/'.local/bin/heritage-sxwm').exists()
assert (deploy.HOME/'.config/sxwmrc').read_text()=='old\n'
deploy.install(False,binary)
asset=deploy.HOME/'.local/share/heritage/icons/larry.png'
if asset.exists():
    asset.write_bytes(b'my custom Larry')
    deploy.install(False,binary)
    assert asset.read_bytes()==b'my custom Larry'
assert (deploy.HOME/'.xinitrc').read_text()=='original\n'
print('Interrupted deployment recovery and custom file preservation passed.')
PY
