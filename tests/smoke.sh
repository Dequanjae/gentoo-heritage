#!/bin/bash
set -euo pipefail
export HOME=$(mktemp -d)
export PATH="$HOME/.local/bin:$PATH"
python3 libexec/deploy.py
timeout 60s dbus-run-session -- xvfb-run -a -s '-screen 0 1280x800x24' bash -eu <<'RUN'
export HERITAGE_PICOM=${HERITAGE_PICOM:-picom-xrender}
# Never invoke a privileged locker or request credentials on a runner.
printf '%s\n' '#!/bin/sh' 'touch "$HOME/lock-called"' > "$HOME/.local/bin/slock"
chmod +x "$HOME/.local/bin/slock"
export HERITAGE_LOCK_SECONDS=600
export DBUS_SYSTEM_BUS_ADDRESS="$DBUS_SESSION_BUS_ADDRESS"
/usr/bin/python3 tests/login1.py &
fixture=$!
gdbus wait --session --timeout 5 org.freedesktop.login1
heritage-session &
session=$!
trap 'kill "$session" "$fixture" 2>/dev/null || true' EXIT
for i in {1..40};do
 if gdbus call --session --dest org.gentoo.Heritage --object-path /org/gentoo/Heritage --method org.gentoo.Heritage.Help 2>/dev/null;then break;fi
 sleep .25
done
gdbus call --session --dest org.gentoo.Heritage --object-path /org/gentoo/Heritage --method org.gentoo.Heritage.Show
notice() {
 gdbus call --session --dest org.freedesktop.Notifications --object-path /org/freedesktop/Notifications --method "org.freedesktop.Notifications.$@"
}
# Verify the WM opens the user's home via the host handler.
cat >"$HOME/.local/bin/xdg-open" <<'SH'
#!/bin/sh
echo "$1" > "$HOME/opened-folder"
SH
chmod +x "$HOME/.local/bin/xdg-open"
xdotool key super+e
for i in {1..30};do test ! -s "$HOME/opened-folder" || break; sleep .1; done
test "$(cat "$HOME/opened-folder")" = "$HOME"
echo "Super+E folder handoff passed"
notice GetServerInformation | grep Larry
notice GetCapabilities | grep body
check_lock(){
 for i in {1..40};do [[ ! -f $HOME/lock-called ]] || break; sleep .1; done
 if [[ ! -f $HOME/lock-called ]];then cat "$HOME/.local/state/heritage/session.log"; exit 1;fi
 rm "$HOME/lock-called"
}
xdotool key super+l
check_lock
xset q | grep -E 'timeout: +600 +cycle: +600'
for round in 1 2; do
 xset s activate
 check_lock
 xset s reset
 sleep .3
done
sleep_signal(){
 gdbus call --system --dest org.freedesktop.login1 --object-path /org/freedesktop/login1 --method org.gentoo.Test.Sleep "$1"
}
sleep_signal true
check_lock
sleep_signal false
sleep .3
pgrep -P "$session" -x xss-lock
echo "Manual, repeated X11 and simulated sleep lock dispatch passed"
first=$(notify-send -p 'Gentoo Heritage' 'First message')
second=$(notify-send -p -r "$first" 'Gentoo Heritage' 'Replacement')
test "$first" = "$second"
notice CloseNotification "$second"
# Exercise the new Xlib windows, not just their D-Bus methods.
panel=$(xdotool search --onlyvisible --name '^Heritage Dock$' | head -1)
xdotool mousemove --window "$panel" 490 32 click 3
sleep .3
actions=$(xdotool search --onlyvisible --name '^Heritage Actions$' | head -1)
xdotool mousemove --window "$actions" 80 78 click 1
sleep .3
help=$(xdotool search --onlyvisible --name '^Larry$' | head -1)
xdotool mousemove --window "$help" 295 126 click 1
sleep .25
if xdotool search --onlyvisible --name '^Larry$'; then exit 1; fi
echo "Dock context menu and Ask Larry passed"
mkdir -p "$HOME/.local/share/applications"
cat > "$HOME/.local/share/applications/heritage-test.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=Heritage Test Needle
Exec=/usr/bin/touch $HOME/test-launched
EOF
xdotool mousemove --window "$panel" 31 30 click 1
sleep .4
# Exercise the actual Clay switcher and a mouse-selected search result.
launcher=$(xdotool search --onlyvisible --name "Heritage Launcher" | head -1)
xdotool mousemove --window "$launcher" 100 382 click 1
sleep .2
xdotool type --delay 25 "needle heritagez"
xdotool key BackSpace
sleep .25
xdotool mousemove --window "$launcher" 65 110 click 1
for i in {1..30};do test ! -e "$HOME/test-launched" || break; sleep .1; done
test -e "$HOME/test-launched"
rm "$HOME/test-launched"
heritage-shell menu
sleep .4
xdotool type "discard"
xdotool key ctrl+a
xdotool type --delay 25 "needle heritagez"
xdotool key BackSpace
xdotool key Down Up Return
for i in {1..20};do test ! -e "$HOME/test-launched" || break; sleep .1; done
test -e "$HOME/test-launched"
echo "Launcher search, application launch and notification replacement passed"
st -t "st — Suckless Terminal" -g 88x18 -e env HOME="$HOME" PS1='\[\e[1;32m\]\u\[\e[0m\] ~ $ ' bash --noprofile --norc -i &
sleep .6
term=$(xdotool search --onlyvisible --name 'Suckless Terminal' | head -1)
xdotool windowmove "$term" 383 48
xdotool type --window "$term" 'ls -1 shell/'
xdotool key --window "$term" Return
sleep .4
cc -std=c99 -Wall -Wextra tests/frame-icon.c -lX11 -o "$HOME/frame-icon"
"$HOME/frame-icon" "$term"
heritage-shell settings
sleep 2
kill -0 "$session"
xwininfo -root -tree | grep -i 'system settings'
settings=$(xdotool search --onlyvisible --name 'Gentoo System Settings' | head -1)
sleep .4
xdotool mousemove --window "$settings" 71 164 click 1
sleep .3
xwininfo -root -tree | grep -i "Gentoo System Settings .* Display"
xdotool mousemove --window "$settings" 70 98 click 1
sleep .3
xdotool mousemove --window "$settings" 71 130 click 1
sleep .3
xwininfo -root -tree | grep -i "Gentoo System Settings .* Appearance"
xdotool mousemove --window "$settings" 70 98 click 1
sleep .3
xwininfo -root -tree | grep -i '"Gentoo System Settings"'
xdotool mousemove 1127 694
notify-send -i network-wired -t 5000 'Network' 'Connected to the network'
heritage-shell menu
sleep 3
xwininfo -root -tree | grep -i "Heritage Launcher"
pgrep -u "$(id -u)" -x picom >/dev/null
shot="$PWD/session-test-$HERITAGE_PICOM.png"
# On the 1280x800 test display the favorites pane is light and the
# bottom power strip dark. A mapped window can still have stale pixels.
for attempt in {1..8}; do
    scrot -o "$shot"
    contrast=$(convert "$shot" -colorspace Gray -format '%[fx:u.p{230,440}-u.p{175,700}]' info:)
    if awk -v delta="$contrast" 'BEGIN { exit !(delta > 0.35) }'; then break; fi
    if [ "$attempt" = 8 ]; then echo "Launcher did not paint ($HERITAGE_PICOM, contrast $contrast)" >&2; exit 1; fi
    sleep .3
done
xdotool key Escape
sleep .3
if xwininfo -root -tree | grep -i "Heritage Launcher";then exit 1;fi
heritage-shell power
sleep .4
xwininfo -root -tree | grep -i "Gentoo Heritage .* Power"
heritage-shell help
cat "$HOME/.local/state/heritage/session.log"
if grep -E 'Traceback|Segmentation fault|CRITICAL|[Aa]ssertion' "$HOME/.local/state/heritage/session.log"; then exit 1;fi
heritage-shell menu
sleep .4
launcher=$(xdotool search --onlyvisible --name '^Heritage Launcher$' | head -1)
xdotool mousemove --window "$launcher" 404 456 click 1
sleep .25
kill -0 "$session"
xdotool click 1
for i in {1..30};do kill -0 "$session" 2>/dev/null || break; sleep .1; done
if kill -0 "$session" 2>/dev/null; then echo "Native logout failed"; exit 1; fi
wait "$session"
echo "Confirmed native logout passed"
RUN
