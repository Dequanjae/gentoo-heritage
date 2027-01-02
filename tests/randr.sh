#!/bin/bash
# Isolate actual framebuffer changes from the user's display and session bus.
set -euo pipefail
export HOME=$(mktemp -d)
trap 'rm -rf "$HOME"' EXIT
timeout 55s dbus-run-session -- xvfb-run -a -s '-screen 0 1600x1200x24' bash -eu <<'RUN'
Xephyr -displayfd 3 -screen 1280x800 -noreset -nolisten tcp 3>"$HOME/display" &
server=$!
trap 'kill "$server" 2>/dev/null || true' EXIT
for i in {1..50};do [[ ! -s "$HOME/display" ]] || break; sleep .1; done
test -s "$HOME/display"
export DISPLAY=:$(cat "$HOME/display")
export DBUS_SYSTEM_BUS_ADDRESS="$DBUS_SESSION_BUS_ADDRESS"
export XCURSOR_THEME=default HERITAGE_LOCK_SECONDS=371
mkdir -p "$HOME/.local/share"
mkdir -p "$HOME/.config"
cp config/sxwmrc "$HOME/.config/sxwmrc"
ln -s "$PWD/personal" "$HOME/.local/share/heritage"
printf 'Heritage.sentinel: intact\n' | xrdb -merge
build/sxwm/sxwm &
wm=$!
build/heritage-shell &
shell=$!
sleep 1
xset q | grep -E 'timeout: +371 +cycle: +371'
xrdb -query | grep -E 'Heritage.sentinel:.*intact'
xrdb -query | grep -E 'Xcursor.size:.*32'
xrandr --query
geometry() { xdotool getdisplaygeometry; }
check_dock() {
    sleep .65
    read -r w h <<<"$(geometry)"
    dock=$(xdotool search --onlyvisible --name '^Heritage Dock$' | head -1)
    xdotool getwindowgeometry --shell "$dock" > "$HOME/geometry"
    cat "$HOME/geometry"
    grep -qx "WIDTH=$w" "$HOME/geometry"
    grep -qx "Y=$((h-62))" "$HOME/geometry"
    kill -0 "$wm" "$shell"
}
check_dock
xrandr -s 1024x768
test "$(geometry)" = '1024 768'
check_dock
build/heritage-shell settings
sleep .7
settings=$(xdotool search --onlyvisible --name '^Gentoo System Settings$' | head -1)
click() { xdotool mousemove --window "$settings" "$1" "$2" click 1; sleep .2; }
click 70 164
for i in {1..12};do
    click 264 160
    click 270 264
    [[ $(geometry) == '1024 768' ]] || break
done
test "$(geometry)" != '1024 768'
check_dock
click 380 169
test "$(geometry)" = '1024 768'
check_dock
echo "Native RandR preview, revert, dock geometry and Xlib defaults passed"
RUN
