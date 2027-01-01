#!/usr/bin/env bash
# No emerge, network calls or writes to the real user account.
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export HOME="$tmp"
run_menu() { printf '%s' "$1" | bash install.sh; }
run_menu $'0\n' >/dev/null
if run_menu $'7\n1;echo\n' >/dev/null 2>&1; then exit 1; fi
if run_menu $'7\n2\n8\n' >/dev/null 2>&1; then exit 1; fi
if run_menu $'7\n3\n0\n' >/dev/null 2>&1; then exit 1; fi
plan=$(run_menu $'7\n1,2 4 2\n1\n')
for atom in x11-terms/st kde-apps/ark dev-build/cmake sys-apps/flatpak; do
    [[ $(grep -oF "$atom" <<< "$plan" | wc -l) == 1 ]]
done
[[ $plan != *steam-launcher* ]]
plan=$(run_menu $'7\n9\n1\n')
[[ $plan == *sys-apps/flatpak* && $plan != *x11-terms/st* ]]
plan=$(run_menu $'7\n6 7\n\n')
[[ $plan == *app-misc/fetch* && $plan == *lxde-base/lxappearance* && $plan != *x11-terms/st* ]]
plan=$(run_menu $'7\n8\n\n')
[[ $plan == *x11-misc/lightdm* && $plan != *steam-launcher* && $plan == *x11-terms/st* ]]
# Neither cancellation nor the offline preview should request elevation.
printf '#!/bin/sh\ntouch "$HOME/escalated"\nexit 1\n' > "$tmp/sudo"
chmod +x "$tmp/sudo"
export PATH="$tmp:$PATH"
run_menu $'2\n2\n0\nn\n' >/dev/null
if (( EUID != 0 )); then
    plan=$(run_menu $'1\n2 4\n0\nn\n')
    [[ $plan == *x11-terms/st* && $plan == *kde-apps/ark* && $plan == *dev-build/cmake* ]]
    run_menu $'4\nn\n' >/dev/null
fi
test ! -e "$tmp/escalated"
echo 'Menu selection, browser, combined groups and cancellation passed.'
