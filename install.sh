#!/usr/bin/env bash
# One entry point for interactive use, chroots, recovery and CI.
set -euo pipefail
cd -- "$(dirname -- "$0")"
export PYTHONDONTWRITEBYTECODE=1

usage() {
    cat <<'HELP'
Gentoo Heritage
  bash install.sh                         Open the terminal menu
  bash install.sh plan|preflight|system [GROUP] [--add GROUP] [--browser NAME]
  bash install.sh user [--xinitrc]         Build and deploy as your desktop user
  bash install.sh build [shell|sxwm|both] Compile without deploying
  bash install.sh chroot USER [core|all]  Run inside the Gentoo target as root
  bash install.sh associations            Set defaults for installed applications
  bash install.sh login [--theme]         Register a tested LightDM session
  bash install.sh rollback [BACKUP]       Restore a user deployment
  bash install.sh doctor                  Inspect the installed desktop
  bash install.sh check                   Run repository tests

Groups    core, apps, gaming, development, login, fetch, appearance, browser, complete
Browsers  none, firefox, chrome, vivaldi, flatpak
Repeat --add to combine groups. Complete includes core, apps, gaming, development
and login packages. System and preflight require root. Plan prints the list offline.
HELP
}
fail() { printf '%s\n' "$*" >&2; exit 1; }
desktop_user() { (( EUID != 0 )) || fail 'Run this action as your regular desktop user.'; }
ask() {
    local answer
    read -r -p "$1 [y/N] " answer || return 1
    [[ $answer == [yY] || $answer == [yY][eE][sS] ]]
}
as_root() {
    if (( EUID == 0 )); then bash ./install.sh "$@"
    elif command -v sudo >/dev/null; then sudo bash ./install.sh "$@"
    elif command -v doas >/dev/null; then doas bash ./install.sh "$@"
    else fail "Install sudo or doas, or run bash install.sh $* as root."
    fi
}

build_shell() (
    out=${1:-build/heritage-shell}
    mkdir -p "$(dirname "$out")"
    libs='gio-2.0 libwebp xft xrender x11 xinerama xext'
    pkg-config --exists $libs || {
        echo 'Need GLib, libwebp, Xft, XRender and X11 development packages' >&2
        exit 1
    }
    tmp=$(mktemp "$out.XXXXXX")
    trap 'rm -f "$tmp"' EXIT
    # shellcheck disable=SC2046
    "${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Wno-unused-parameter -Wno-deprecated-declarations \
        -Werror=implicit-function-declaration -Werror=incompatible-pointer-types \
        shell/*.c -o "$tmp" $(pkg-config --cflags --libs $libs) -lm
    chmod 755 "$tmp"
    "$tmp" --check
    mv -f "$tmp" "$out"
)

build_sxwm() (
    here=$PWD
    src=${1:-"$here/build/sxwm"}
    ref=f121814
    patch="$here/patches/vista-titlebars.patch"
    for command in git make cc pkg-config; do
        command -v "$command" >/dev/null || { echo "Missing $command" >&2; exit 1; }
    done
    pkg-config --exists x11 xext xft xrender xinerama xcursor glib-2.0 libwebp ||
        { echo "Missing libwebp or X11 development libraries; see README.md." >&2; exit 1; }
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
    tmp=$(mktemp -d)
    trap 'rm -rf "$tmp"' EXIT
    # shellcheck disable=SC2046
    "${CC:-cc}" -std=c11 -O2 -c "$here/shell/images.c" $(pkg-config --cflags glib-2.0 libwebp) -o "$tmp/images.o"
    # shellcheck disable=SC2046
    "${CC:-cc}" -std=c11 -O2 -c "$here/shell/png_import.c" $(pkg-config --cflags libwebp) -o "$tmp/png_import.o"
    ar rcs "$tmp/libimages.a" "$tmp/images.o" "$tmp/png_import.o"
    make -j"${JOBS:-2}" HERITAGE_IMAGES="$tmp/libimages.a" HERITAGE_INCLUDE="$here/shell"
    printf '\nBuilt %s/sxwm\n' "$PWD"
)

deploy_user() (
    ((EUID!=0)) || { echo 'Run user setup as your desktop user.';exit 1; }
    [[ $# == 0 || ( $# == 1 && $1 == --xinitrc ) ]] || exit 64
    state=$HOME/.local/state/heritage
    mkdir -p "$state" build
    log=$(mktemp "$state/user-install.XXXXXXXX.log")
    echo "User install log: $log"
    exec > >(tee -a "$log") 2>&1
    stage=$(mktemp -d "$PWD/build/heritage.XXXXXXXX")
    trap 'rc=$?; rm -rf -- "$stage"; if ((rc)); then echo "Failed during $phase ($rc). Check $log and retry bash install.sh user $*"; fi' EXIT
    phase=validation
    bash tests/test.sh
    phase=build
    build_shell "$stage/heritage-shell"
    build_sxwm "$stage/sxwm"
    phase="binary verification"
    test -x "$stage/sxwm/sxwm"
    ldd "$stage/sxwm/sxwm" "$stage/heritage-shell" > "$stage/libs"
    cat "$stage/libs"
    if grep -q 'not found' "$stage/libs";then exit 1;fi
    phase=deployment
    python3 libexec/deploy.py --shell "$stage/heritage-shell" --binary "$stage/sxwm/sxwm" "$@"
    echo 'User deployment complete.'
)

associations() (
    desktop_user
    dir="${XDG_CONFIG_HOME:-$HOME/.config}"
    mkdir -p "$dir"
    backup=$(mktemp -d "$dir/heritage-mime.XXXXXXXX")
    for f in "$dir"/*mimeapps.list; do [[ ! -f "$f" ]] || cp -p "$f" "$backup"; done
    echo "Saved prior config MIME lists under $backup"
    setdefault(){
     local candidates=$1 file id
     shift
     for id in $candidates; do
      for file in "$HOME/.local/share/applications/$id" "/usr/share/applications/$id"; do
       if [[ -f $file ]]; then xdg-mime default "$id" "$@";return 0; fi
      done
     done
     echo "No installed entry for $candidates, leaving defaults alone."
    }
    setdefault 'org.kde.ark.desktop ark.desktop' application/zip application/x-tar application/x-compressed-tar application/x-7z-compressed application/x-xz-compressed-tar
    setdefault 'xfe.desktop' inode/directory
    setdefault 'xfw.desktop xfwrite.desktop' text/plain
    setdefault 'xfi.desktop xfimage.desktop' image/png image/jpeg
)

register_login() (
    [[ $EUID == 0 && -f /etc/gentoo-release ]] || exit 1
    read -r -p 'Have you tested the Heritage session successfully from a TTY? [y/N] ' answer
    case $answer in y|Y|yes) ;; *) exit 1;;esac
    bash install.sh system login
    mkdir -p /var/backups
    backup=$(mktemp -d /var/backups/heritage-login.XXXXXXXX)
    echo "Login file backups: $backup"
    put() {
     if [[ -e $3 || -L $3 ]];then cp -a --parents "$3" "$backup/"; fi
     install -Dm"$1" "$2" "$3"
    }
    put 644 config/session/heritage.desktop /usr/share/xsessions/heritage.desktop
    put 755 config/session/xinitrc /usr/local/bin/heritage-login
    if [[ ${1:-} == --theme ]]; then
     put 644 config/themes/Heritage/gtk-3.0/gtk.css /usr/share/themes/Heritage/gtk-3.0/gtk.css
     put 644 config/session/greeter.conf /etc/lightdm/lightdm-gtk-greeter.conf.d/80-heritage.conf
    fi
    echo 'Session registered. No display manager enabled.'
)

install_chroot() (
if [[ $EUID != 0 || ! -f /etc/gentoo-release || $# -lt 1 || $# -gt 2 ]]; then
 echo 'Usage inside Gentoo as root: bash install.sh chroot USER [core|all]' >&2
 exit 2
fi
account=$1
[[ $account =~ ^[a-zA-Z_][a-zA-Z0-9_-]*$ ]] || exit 2
entry=$(getent passwd "$account")
IFS=: read -r name password uid gid gecos home shell <<< "$entry"
[[ $uid -ne 0 && $home == /* && -d $home ]] || { echo 'Create the desktop user and mount their home first.'; exit 1; }
case ${2:-core} in core|all) ;; *) exit 2;; esac
command -v runuser >/dev/null
rc=0
HERITAGE_TARGET_USER="$account" bash install.sh system "${2:-core}" || rc=$?
if [[ $rc != 0 && $rc != 2 ]];then exit "$rc";fi
# Pass source over stdin. No root writes into a user-controlled destination.
tar -cf - --exclude=.git --exclude=build --exclude='__pycache__' --exclude='*.zip' . |
 runuser -u "$account" -- env -i HOME="$home" USER="$account" LOGNAME="$account" SHELL="$shell" PATH=/usr/local/bin:/usr/bin:/bin LC_ALL=C.UTF-8 \
 bash -euc '
 cd "$HOME"
 mkdir -p .local/src
 dest=$(mktemp -d "$HOME/.local/src/heritage.XXXXXXXX")
 echo "User source directory: $dest"
 cd "$dest"
 tar -xf -
 if [[ -e "$HOME/.xinitrc" || -L "$HOME/.xinitrc" ]]; then
   bash install.sh user
   echo "Existing .xinitrc preserved. Use startx \"$HOME/.local/bin/heritage-session\""
 else
   bash install.sh user --xinitrc
 fi'

exit "$rc"
)

rollback() {
    desktop_user
    local backup=$1 number i
    if [[ -z $backup ]]; then
        local -a backups=()
        for path in "$HOME"/.local/state/heritage/backups/*; do
            if [[ -f $path/manifest.json ]]; then backups=("$path" "${backups[@]}"); fi
        done
        (( ${#backups[@]} )) || fail 'No desktop backups found for this account.'
        echo 'Desktop backups, newest first'
        for i in "${!backups[@]}"; do printf '  %d  %s\n' "$((i+1))" "${backups[i]##*/}"; done
        read -r -p 'Choose a backup or press Enter to cancel > ' number || return 0
        [[ -n $number ]] || return 0
        [[ $number =~ ^[1-9][0-9]{0,6}$ ]] && (( number <= ${#backups[@]} )) || fail 'Unknown backup.'
        backup=${backups[number-1]}
    fi
    [[ -f $backup/manifest.json ]] || fail "Missing backup manifest in $backup"
    echo "Selected $backup"
    ask 'Restore managed files and overwrite any later edits to them?' || return 0
    python3 libexec/deploy.py --restore "$backup"
    echo 'User files restored. Restart your session.'
}

# Build an argument array from a fixed menu. Portage resolves the union once.
select_packages() {
    local mode=$1 input token browser_id
    local -a picks=() groups=() names=(none core apps gaming development login fetch appearance complete)
    local -a browsers=(none firefox chrome vivaldi flatpak)
    cat <<'PACKAGES'

  1  Core desktop        SXWM, Clay shell, X11, XFE, st and Picom
  2  Applications        Ark, GIMP, display, audio, network and theme tools
  3  Gaming              Steam, if available
  4  Development         CMake, Ninja and GDB
  5  Login packages      LightDM and greeter, no activation
  6  Fetch               Terminal system information
  7  Appearance          LXAppearance only
  8  Complete            Groups 1 through 5
  9  Browser only        Skip package groups
  0  Cancel
PACKAGES
    if [[ $mode == desktop ]]; then
        echo 'Desktop install always includes core. Press Enter for core only.'
        groups=(core)
    fi
    read -r -p 'Choose one or more numbers, e.g. 1 2 4 [1] > ' input || exit 0
    input=${input//,/ }
    read -r -a picks <<< "$input"
    if (( ! ${#picks[@]} )); then picks=(1); fi
    for token in "${picks[@]}"; do
        case $token in
            0) exit 0 ;;
            9) [[ $mode != desktop && ${#picks[@]} == 1 ]] || fail 'Browser only is a separate package action.' ;;
            [1-8]) groups+=("${names[token]}") ;;
            *) fail "Unknown group $token" ;;
        esac
    done
    echo 'Browser    0 None   1 Firefox binary   2 Chrome   3 Vivaldi   4 Chromium (Flatpak)'
    read -r -p 'Choose a browser [0] > ' browser_id || exit 0
    browser_id=${browser_id:-0}
    [[ $browser_id =~ ^[0-4]$ ]] || fail 'Unknown browser.'
    browser=${browsers[browser_id]}
    if (( ! ${#groups[@]} )); then
        [[ $browser != none ]] || exit 0
        groups=(browser)
    fi
    args=("${groups[0]}" --browser "$browser")
    for token in "${groups[@]:1}"; do
        [[ $token == "${groups[0]}" ]] || args+=(--add "$token")
    done
    printf '\nSelected packages\n'
    python3 libexec/installer.py plan "${args[@]}"
}

user_step() {
    desktop_user
    local -a options=()
    if [[ ! -e ~/.xinitrc && ! -L ~/.xinitrc ]] && ask 'Create ~/.xinitrc for startx?'; then
        options+=(--xinitrc)
    fi
    deploy_user "${options[@]}"
    echo 'Test from a free TTY with startx "$HOME/.local/bin/heritage-session"'
}

packages() {
    local mode=$1 browser rc=0
    local -a args=()
    select_packages "$mode"
    case $mode in
        plan) return 0 ;;
        preflight) as_root preflight "${args[@]}"; return ;;
    esac
    ask 'Continue to Portage preflight and installation prompts?' || return 0
    as_root system "${args[@]}" || rc=$?
    case $rc in
        0) ;;
        2) echo 'Some optional packages failed or were skipped. Check the Portage log.' ;;
        *) return "$rc" ;;
    esac
    if [[ $browser == flatpak && $EUID != 0 ]]; then
        if command -v flatpak >/dev/null && flatpak remotes --user --columns=name | grep -Fxq flathub; then
            flatpak install --user flathub org.chromium.Chromium || rc=2
        else
            echo 'Chromium skipped. Flatpak needs a user Flathub remote.'
            rc=2
        fi
    fi
    if [[ $mode == desktop ]]; then user_step; fi
    return "$rc"
}

menu() {
    local choice user group
    cat <<'MENU'

  Gentoo Heritage  /  X11 + SXWM

  Install
    1  Install or update the desktop
    2  Install packages only, including optional extras
    3  Rebuild and deploy for this user
    4  Set default apps for folders, text, images and archives
    5  Register LightDM after testing the desktop
    6  Install inside a Gentoo chroot

  Inspect and recover
    7  Preview package choices offline
    8  Check dependencies with Portage, no installation
    9  Check installed desktop tools
   10  Restore a desktop backup
   11  Run project tests
   12  Build both binaries without installing
    0  Exit
MENU
    if (( EUID == 0 )); then echo 'Root session. Use 6 inside a chroot or 2 for packages only.'; fi
    read -r -p 'Choose an action > ' choice || exit 0
    case $choice in
        1) desktop_user; packages desktop ;;
        2) packages system ;;
        3) user_step ;;
        4) desktop_user; if ask 'Make XFE, XFW, XFI and Ark the defaults where installed?'; then associations; fi ;;
        5) if ask 'Include the Heritage greeter theme?'; then as_root login --theme; else as_root login; fi ;;
        6) read -r -p 'Target desktop username > ' user || exit 0
           read -r -p '1 Core or 2 Complete [1] > ' group || exit 0
           case ${group:-1} in 1) group=core ;; 2) group=all ;; *) fail 'Invalid group.' ;; esac
           as_root chroot "$user" "$group" ;;
        7) packages plan ;;
        8) packages preflight ;;
        9) doctor ;;
        10) rollback "" ;;
        11) bash tests/check.sh ;;
        12) build both ;;
        0|'') return 0 ;;
        *) usage >&2; exit 64 ;;
    esac
}

doctor() { PATH="$HOME/.local/bin:$PATH" bash bin/heritage-doctor; }
build() {
    desktop_user
    case $1 in
        shell) build_shell ;;
        sxwm) build_sxwm ;;
        both) build_shell; build_sxwm ;;
        *) usage >&2; exit 64 ;;
    esac
}

command_name=${1:-menu}
if (( $# )); then shift; fi
case $command_name in
    plan|preflight|system) exec python3 libexec/installer.py "$command_name" "$@" ;;
    user) deploy_user "$@" ;;
    chroot) install_chroot "$@" ;;
    login) [[ $# == 0 || ( $# == 1 && $1 == --theme ) ]] || exit 64; register_login "$@" ;;
    rollback) (( $# <= 1 )) || exit 64; rollback "${1:-}" ;;
    build) (( $# <= 1 )) || exit 64; build "${1:-both}" ;;
    menu|associations|doctor|check|--help|-h|help)
        (( $# == 0 )) || exit 64
        case $command_name in
            menu) menu ;;
            associations) associations ;;
            doctor) doctor ;;
            check) exec bash tests/check.sh ;;
            *) usage ;;
        esac ;;
    *) usage >&2; exit 64 ;;
esac
