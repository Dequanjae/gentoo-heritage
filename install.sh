#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
case ${1:-} in
 system) shift; exec bash dependencies.install "$@";;
 plan|preflight) exec python3 installer.py "$@";;
 user) shift; exec bash desktop.install "$@";;
 check) exec bash tests/check.sh;;
 '') ;;
 *) echo 'Usage: bash install.sh [plan|preflight|system [core|apps|gaming|development|login|complete] [--browser NAME] | user [--xinitrc] | check]'; exit 64;;
esac
if ((EUID==0));then echo 'Run the wizard as your desktop user. For root-only package setup use bash install.sh system core.';exit 1;fi
if command -v sudo >/dev/null;then elevate=(sudo)
elif command -v doas >/dev/null;then elevate=(doas)
else echo 'Run bash install.sh system core as root, then bash install.sh user as your desktop user.';exit 1;fi
echo 'Core includes XFE, st, X11 and the Heritage shell dependencies. Additional groups are optional.'
echo '1 Core   2 Core + apps   3 Core + gaming   4 Core + development   5 Core + login packages   6 Complete'
read -r -p 'Choose [1]: ' choice
case ${choice:-1} in
 1) group=core;;2) group=apps;;3) group=gaming;;4) group=development;;5) group=login;;6) group=complete;;*)exit 64;;esac
read -r -p 'Browser: firefox (binary), chrome, vivaldi, flatpak (Chromium), none [none]: ' browser
browser=${browser:-none}
case "$browser" in firefox|chrome|vivaldi|flatpak|none);;*)exit 64;;esac
rc=0
"${elevate[@]}" bash install.sh system "$group" --browser "$browser" --with-core || rc=$?
if ((rc!=0 && rc!=2));then exit "$rc";fi
if ((rc==2));then echo 'Optional stages failed. Continuing with the core desktop.';fi
if [[ $browser == flatpak ]] && command -v flatpak >/dev/null;then
 if flatpak remotes --user --columns=name | grep -Fxq flathub;then
  flatpak install --user flathub org.chromium.Chromium || rc=2
 else echo 'No user Flathub remote configured. Chromium skipped.';rc=2;fi
fi
args=()
if [[ ! -e ~/.xinitrc && ! -L ~/.xinitrc ]];then
 read -r -p 'Create ~/.xinitrc for startx? [y/N] ' answer
 case $answer in y|Y|yes)args+=(--xinitrc);;esac
fi
bash desktop.install "${args[@]}" || exit 1
echo 'Test from a free TTY: startx "$HOME/.local/bin/heritage-session"'
echo 'Only after a successful test, optionally register LightDM with sudo bash login.install --theme.'
exit "$rc"
