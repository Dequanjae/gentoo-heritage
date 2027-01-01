#!/bin/bash
set -euo pipefail
export HOME=$(mktemp -d)
export PATH="$HOME/.local/bin:$PATH"
export GDK_BACKEND=x11 GTK_THEME=Heritage
python3 deploy.py
timeout 35s dbus-run-session -- xvfb-run -a bash -eu <<'RUN'
export HERITAGE_PICOM=picom-xrender
heritage-session &
session=$!
trap 'kill "$session" 2>/dev/null || true' EXIT
for i in {1..40};do
 if gdbus call --session --dest org.gentoo.Heritage --object-path /org/gentoo/Heritage --method org.gentoo.Heritage.Help 2>/dev/null;then break;fi
 sleep .25
done
gdbus call --session --dest org.gentoo.Heritage --object-path /org/gentoo/Heritage --method org.gentoo.Heritage.Show
notify-send 'Gentoo Heritage' 'Testing Larry'
python3 "$HOME/.local/share/heritage/shell/control.py" &
settings=$!
sleep 2
kill -0 "$session" "$settings"
xwininfo -root -tree | grep -i 'system settings'
python3 "$HOME/.local/share/heritage/shell/menu.py" &
menu=$!
sleep 2
kill -0 "$menu"
scrot "$PWD/session-test.png"
cat "$HOME/.local/state/heritage/session.log"
if grep -E 'Traceback|Segmentation fault' "$HOME/.local/state/heritage/session.log"; then exit 1;fi
kill "$settings" "$menu" || true
RUN
