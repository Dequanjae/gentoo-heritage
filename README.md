# Gentoo Heritage

Experimental X11 desktop for Gentoo. The window manager is [SXWM](https://github.com/uint23/sxwm), built at revision `f121814` with the included C titlebar patch. The shell is a GTK 3 application. Picom supplies compositing. This repository builds from source and requires network access.

**Check the Verify Heritage workflow on your GitHub commit before relying on this session.** The local development environment could not run X11 or build upstream SXWM. Keep an existing working login and TTY available. The workflow tests Ubuntu/Xvfb, not Portage or your GPU.

![Offline appearance preview](preview/Heritage-Preview-v3.jpg)

## Private all-in-one edition

This repository tracks the entire personal folder, including your wallpapers, icon crops and converted cursors. Keep the repository private. Open Preview.html locally after extracting the complete ZIP. Click the orb for search, the clock for wallpaper settings, or Larry for help. Double-click desktop folders. The preview uses a sample profile and simulated windows. Native apps and power commands do not run in the browser. The image above is a layout illustration with launcher and help open. The installed profile uses ~/.face or your profile.ini avatar and falls back to the Gentoo logo. Only expanded Larry uses the full cow. For a real session screenshot, check the session-test artifact after a successful GitHub Actions run.

## Push to your own private GitHub repository

Create an empty private repository named gentoo-heritage. Extract the ZIP and run these commands from the directory containing this README. Replace YOURNAME with your GitHub username. Include hidden files, especially .github/workflows. The following uses your configured GitHub authentication.

```bash
git init -b main
git add .
git ls-files personal/Wallpaper
git commit -m "Add Gentoo Heritage with personal theme assets"
git remote add origin https://github.com/YOURNAME/gentoo-heritage.git
git push -u origin main
```

Use your normal authenticated Git method when cloning from the chroot. Do not put credentials in the repository or in the URL. For HTTPS, use a short-lived, read-only token scoped to this repository at Git's password prompt.

## Install from the Gentoo chroot

Use the target chroot as root after selecting a desktop-capable X11 profile, syncing Portage, configuring graphics and input drivers, mounting the user's home, and creating a regular account. DNS, time, certificates, /proc and /dev need to work. Check space and Portage's proposed USE flags, licenses, keyword changes and build time. The scripts do not edit Portage policy, networking, boot settings or init services.

```bash
emerge --ask dev-vcs/git
cd /root
git clone https://github.com/YOURNAME/gentoo-heritage.git
cd gentoo-heritage
bash install.sh system plan
bash chroot.install YOUR_LINUX_USERNAME
```

The last command asks Portage to install the core and apps, then uses runuser to stage sources in a new user-owned directory under ~/.local/src and build the patched binary as that user. It prints the path and the rollback directory. An existing ~/.xinitrc is preserved. The SXWM config at ~/.config/sxwmrc is backed up and replaced. A failed build stops before deployment. If installing just the core, use `bash chroot.install YOUR_LINUX_USERNAME core`. Add the apps later as root with `bash install.sh system apps`. Chromium can take a long time to build.

Finish the Gentoo installation normally. Do not start X in the chroot. After booting, log in as your user on a free TTY. Start the system D-Bus service and ensure your seat and Xorg work on your chosen init system.

```bash
~/.local/bin/heritage-doctor
startx "$HOME/.local/bin/heritage-session"
```

Plain `startx` also works when Heritage installed your .xinitrc. For GPUs that have trouble with GLX try `HERITAGE_PICOM=picom-xrender startx "$HOME/.local/bin/heritage-session"`. Inspect ~/.local/state/heritage/session.log and Xorg's log if startup fails.

## Other installation paths

* Root can run `bash install.sh system` separately. From a writable copy as the desktop user, run `bash install.sh user`. Add `--xinitrc` only if you want to back up and replace the current .xinitrc. A user reinstall includes the tracked personal pack. Rebuild from a fresh clone when upgrading a changed patch.
* As root, `bash login.install --theme` asks Portage for LightDM and the GTK greeter and installs an X session entry, theme and greeter drop-in. Omitting --theme registers the session without the greeter theme. This optional step writes system files. Review any existing paths in login.install first. It does not activate a display manager. Keep your current login until the session works. Use the LightDM GTK greeter if you choose to enable it.
* As root, `bash optional.install fetch` requests app-misc/fetch from an already configured GURU repository. See [areofyl/fetch](https://github.com/areofyl/fetch) for upstream requirements. The st shortcut runs fetch -l gentoo when the Portage package is present. Exit fetch to reach the interactive shell. `bash optional.install steam` requests games-util/steam-launcher from a configured provider. It can be unavailable, masked or require multilib and license review. Neither repository is configured automatically.
* In your running desktop, optionally run `bash associations.install` as the user to set available XFE, Xfi, Xfw and Ark MIME defaults. This saves existing config MIME lists first. XFE's own file associations may also need editing in its preferences.
* To restore a user installation, run `bash rollback.sh /absolute/path/to/printed/backup` from a TTY after leaving the session. This overwrites later edits to managed files. It leaves packages, optional login files, MIME changes, logs and source directories alone.

## Desktop

The dock uses a reflective smoked glass strip and a raised violet orb. The six launchers are XFE, Chromium, GIMP, st, Ark and Steam. Shortcuts depend on the programs being installed. Running tasks use wmctrl. The right side shows network state, sound controls, battery percentage where available, Larry and the clock. Right-click the panel or a desktop shortcut for the menu. The dock is intended for the primary monitor.

Super+D opens the profile launcher. Super+E opens XFE. Super+Enter starts st. Super+L locks, Super+Shift+E ends the WM session. Save first. Edit ~/.config/heritage/profile.ini or supply ~/.face for a personal avatar. The launcher opens System Settings and Power. Suspend, shutdown and reboot require a working login1 service and authorization. The network editor assumes NetworkManager. The sound button uses pavucontrol.

Larry claims the freedesktop notification service on the session bus. Avoid running a competing notification daemon. Click the face to review notifications, pin a message or ask for keyboard tips. History is in memory for this session, with up to 80 messages and three pinned shortcuts shown. This is basic text notification support without action buttons, persistent history or AI assistance. The slideshow reads ~/.local/share/heritage/Wallpaper and ~/Pictures/Wallpapers every ten minutes by default. Changes take effect at the next rotation. Enable WebP decoding in the image backend used by feh for the personal set.

## Scope and checks

The design was rebuilt from surviving assets and configuration. The lost prototype could not be compared pixel by pixel. Glass frames apply to floating windows. GTK 3 receives the widget theme. FOX/XFE and Qt/Ark keep their own interiors. Blue folder art is used on desktop shortcuts and in the launcher. The panel offers direct controls rather than a general system tray. The login option uses the GTK greeter. The lock screen is plain i3lock. st uses its installed colors. Multi-monitor positioning, compositor behavior, app-specific themes and hardware power controls need a real session test.

Run `bash install.sh check` as a non-root user for the renderer, patch syntax, scripts, profile and isolated deployment/restore test using a stand-in binary. `python3 tests/notifications.py` tests message handling with a stub transport. The included GitHub Actions workflow builds upstream SXWM and tries the GTK shell on Xvfb. A successful run uploads a screenshot named session-test. The test runs with a temporary home and the included personal files. Review the workflow log before installing.

The patch derives from the supplied Vista SXWM project and depends on upstream SXWM. Preview system icons include KDE Breeze artwork (Uri Herrera and contributors, LGPL-3.0-or-later, https://invent.kde.org/frameworks/breeze-icons). Check upstream and original project licenses before redistribution. No new blanket license is assigned to third-party material.
