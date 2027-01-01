#!/bin/bash
set -euo pipefail
export HOME=$(mktemp -d)
export PATH="$HOME/.local/bin:$PATH"
export GDK_BACKEND=x11 GTK_THEME=Heritage
python3 deploy.py
timeout 60s dbus-run-session -- xvfb-run -a -s '-screen 0 1280x800x24' bash -eu <<'RUN'
export HERITAGE_PICOM=picom-xrender
heritage-session &
session=$!
trap 'kill "$session" 2>/dev/null || true' EXIT
for i in {1..40};do
 if gdbus call --session --dest org.gentoo.Heritage --object-path /org/gentoo/Heritage --method org.gentoo.Heritage.Help 2>/dev/null;then break;fi
 sleep .25
done
gdbus call --session --dest org.gentoo.Heritage --object-path /org/gentoo/Heritage --method org.gentoo.Heritage.Show
notice() {
 gdbus call --session --dest org.freedesktop.Notifications --object-path /org/freedesktop/Notifications --method "org.freedesktop.Notifications.$@"
}
notice GetServerInformation | grep Larry
notice GetCapabilities | grep body
first=$(notify-send -p 'Gentoo Heritage' 'First message')
second=$(notify-send -p -r "$first" 'Gentoo Heritage' 'Replacement')
test "$first" = "$second"
notice CloseNotification "$second"
mkdir -p "$HOME/.local/share/applications"
cat > "$HOME/.local/share/applications/heritage-test.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=Heritage Test Needle
Exec=/usr/bin/touch $HOME/test-launched
EOF
heritage-shell menu
sleep .4
xdotool type --delay 25 "needle heritage"
xdotool key Return
for i in {1..20};do test ! -e "$HOME/test-launched" || break; sleep .1; done
test -e "$HOME/test-launched"
echo "Launcher search, application launch and notification replacement passed"
heritage-shell power
sleep .4
xwininfo -root -tree | grep -i "Gentoo Heritage .* Power"
wmctrl -c "Gentoo Heritage — Power" || true
st -t "st — Suckless Terminal" -g 88x18 &
sleep .6
term=$(xdotool search --onlyvisible --name 'Suckless Terminal' | head -1)
xdotool windowmove "$term" 383 48
xdotool type --window "$term" 'ls ~/.local/bin/heritage-*'
xdotool key --window "$term" Return
sleep .4
heritage-shell settings
sleep 2
kill -0 "$session"
xwininfo -root -tree | grep -i 'system settings'
settings=$(xdotool search --onlyvisible --name 'Gentoo System Settings' | head -1)
xdotool windowmove "$settings" 504 116
sleep .4
xdotool mousemove --window "$settings" 71 126 click 1
sleep .3
xdotool mousemove --window "$settings" 70 87 click 1
xdotool mousemove 1130 690
notify-send -i network-wired -t 5000 'Network' 'Connected to the network'
heritage-shell menu
sleep 2
xwininfo -root -tree | grep -i "Heritage Launcher"
scrot "$PWD/session-test.png"
xdotool key Escape
sleep .3
if xwininfo -root -tree | grep -i "Heritage Launcher";then exit 1;fi
heritage-shell help
cat "$HOME/.local/state/heritage/session.log"
if grep -E 'Traceback|Segmentation fault|CRITICAL|assertion failed' "$HOME/.local/state/heritage/session.log"; then exit 1;fi
RUN
