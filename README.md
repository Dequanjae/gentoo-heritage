# Gentoo Heritage

Experimental X11 desktop for Gentoo. The window manager is [SXWM](https://github.com/uint23/sxwm), built at revision `f121814` with the included C titlebar patch. Heritage Shell is a native GTK 3 application written in C. Picom supplies compositing. This repository builds from source and requires network access.

**Check the Verify Heritage workflow on your GitHub commit before relying on this session.** The local development environment could not run X11 or build upstream SXWM. Keep an existing working login and TTY available. The workflow tests Ubuntu/Xvfb, not Portage or your GPU.

![Offline appearance preview](preview/Heritage-Preview-v3.jpg)

## Private all-in-one edition

This repository tracks the entire personal folder, including your wallpapers, icon crops and converted cursors. Keep the repository private. Open Preview.html locally after extracting the complete ZIP. Click the orb for search, the clock for wallpaper settings, or Larry for help. Double-click desktop folders. The preview uses a sample profile and simulated windows. Native apps and power commands do not run in the browser. The image above is a layout illustration with launcher and help open. The installed profile uses ~/.face or your profile.ini avatar and falls back to the Gentoo logo. Only expanded Larry uses the full cow. For a real session screenshot, check the session-test artifact after a successful GitHub Actions run.

## Native Heritage Shell

The session starts one long-running `heritage-shell` process. GTK 3, GDK X11, Cairo and GIO provide the UI, rendering and session services. The shell runs without Python, PyGObject or Pycairo. Installation and rollback still use Python 3. Bash starts Picom, the shell and the patched SXWM. External tools include feh, wmctrl, xdotool, i3lock and the configured apps.

Build just the executable with `bash build-shell.sh`. The full user installer builds both native binaries in a temporary directory. After upgrading, log out and start a fresh session. An existing custom SXWM configuration is preserved. If it references the old launcher, replace its Super+D binding with the following line.

```text
bind : mod + d : "$HOME/.local/bin/heritage-shell menu"
```

Run `heritage-shell menu`, `settings`, `power`, `show` or `help` as subcommands in the running session. These send D-Bus requests to the dock. The HTTPS handler and browser fallbacks run via `heritage-browser`. Settings, wallpaper folders, icon paths and notification service names are unchanged. Existing Python files left by previous installations are not executed by the stock configuration.

## Development installer

Branch `dev/c-shell`. Test from a regular account in a **user-owned checkout**. Keep your working TTY, existing login and previous branch. Do not run a second install during an active emerge. Reaching Portage's confirmation prompt only establishes that a plan resolved.

### On an already booted Gentoo machine

```bash
git clone -b dev/c-shell https://github.com/Dequanjae/gentoo-heritage.git
cd gentoo-heritage
sudo bash install.sh preflight core
bash install.sh
```

For an existing checkout switch branches instead. If Git is missing, install dev-vcs/git first. The interactive wizard invokes sudo or doas only for system packages. It asks before new configuration, uses Portage confirmation prompts, compiles the pinned SXWM patch as your user and offers to create a missing .xinitrc. Select core and none to minimize dependencies. It never activates a display manager. If you lack sudo and doas, run the system command separately as root, then user setup as yourself.

### Non-wizard commands

```bash
bash install.sh plan complete --browser firefox
sudo bash install.sh preflight complete --browser firefox
sudo bash install.sh system core
bash install.sh user
~/.local/bin/heritage-doctor
startx "$HOME/.local/bin/heritage-session"
```

Start X only after boot, from an available TTY. For compatibility try `HERITAGE_PICOM=picom-xrender startx "$HOME/.local/bin/heritage-session"`. Use `bash install.sh user --xinitrc` to explicitly replace and back up .xinitrc. Otherwise it is left alone.

The plan command lists direct atoms. Preflight reads the system and runs pretend resolution, including a temporary configuration trial. It writes a diagnostic log but does not apply settings or install packages. A successful trial can depend on approving the displayed changes. The system command repeats preflight and resolves the actual configuration again after decisions. The full Portage plan is in the log. Review the real emerge prompt before each merge.

| Mode | Packages requested by system mode |
| --- | --- |
| core | X11, GTK 3, Picom, XFE, st, feh, Rofi, i3lock, shell tools and build dependencies |
| apps | Ark, GIMP, ARandR, pavucontrol, nm-applet, LXAppearance |
| gaming | Steam launcher if available in configured repositories |
| development | CMake, Ninja alternative and GDB |
| login | LightDM and GTK greeter packages only |
| complete (alias all) | Core followed by all four optional groups |
| browser | Only the named browser, e.g. `sudo bash install.sh system browser --browser firefox` |
| fetch | Optional app-misc/fetch from an already configured provider |

In the wizard each selection includes core. When specifying a group directly it is standalone, unless you add `--with-core`. Browser choices are `none` (default), `firefox` (binary), `chrome`, `vivaldi`, or `flatpak`. Flatpak mode installs the runtime and the wizard offers Chromium via an existing user Flathub remote. For separate system mode run `flatpak install --user flathub org.chromium.Chromium` as your desktop user if you have that remote. None leaves existing browsers usable. Set your HTTPS default to choose between installed browsers. The launcher, dock and Super+B use the same helper with a native browser and Flatpak fallback. Existing optional icons remain in place even without the corresponding programs.

### Portage policy and hardware

- On stable amd64, only the reported XFE and FOX 1.6 testing keyword exceptions and FOX png/truetype settings can be proposed automatically. Exact version license proposals are shown individually. Each requires approval. No global keyword, repository or make.conf edits. Explicitly disabled flags and unsafe file layouts require manual review. Unrecognized Portage messages, package masks, additional USE or keyword changes and third-party repositories require manual action. The parser uses English text and can miss changes on other Portage versions.
- Dedicated paths are /etc/portage/package.accept_keywords/heritage, package.use/heritage and package.license/heritage. Existing files are copied under /var/backups/gentoo-heritage before changes. An .absent marker means the original did not exist. To revert, inspect the changes and restore only the affected file or remove newly added entries. User rollback never changes system packages or Portage.
- Preflight reports the profile, architecture, OpenRC and services, display controllers, bound drivers, X/input flags, GPU module, RAM, disk, network probes and existing configs. Hardware and connectivity warnings are advisory, particularly inside a chroot. For the target machine check VIDEO_CARDS=nvidia, INPUT_DEVICES=libinput and x11-drivers/nvidia-drivers X dist-kernel. Review D-Bus, elogind, seat permissions, NetworkManager, audio and Xorg driver setup independently. The installer does not configure services, graphics drivers, kernel, EFI, bootloader or disks. Emerge invocations exclude sys-kernel and sys-boot. Review the plan if those exclusions block a dependency.
- Logs live under /var/log/gentoo-heritage and ~/.local/state/heritage. Exit 0 means success, 1 a required step failed, 2 incomplete optional stages (also used for invalid CLI usage by argparse). Rerun the same command after resolving the reported problem. A wizard exit 2 can still mean successful core deployment. For individual retries use the failed group, e.g. `sudo bash install.sh system apps`. Logs may contain private paths. Inspect before sharing.

### Recovery and optional features

The build uses a fresh staging directory. The renderer, shell scripts, native builds and linked libraries are checked before deployment. The user installer snapshots managed files under ~/.local/state/heritage/backups, verifies each copy and attempts recovery on errors. Run `bash rollback.sh /absolute/path/to/backup` from a TTY, newest first. Review later edits first. The installer keeps existing local assets, profile settings and customized sxwmrc; review proposed replacements in the backup's incoming folder. Merge the heritage-browser keybinding manually if your customized sxwmrc still invokes Chromium. Managed binaries and runtime scripts are updated. System package changes are separate.

After a successful TTY session you may run `sudo bash login.install --theme` to register the optional greeter and session. Backups go under /var/backups/heritage-login.*. Enabling a login manager is always manual. Run `bash associations.install` separately as your desktop user if you want to change MIME defaults.

### Chroot alternative

Inside the mounted target as root, with /proc, /sys, /dev, DNS, home and a regular user ready, use `bash chroot.install USER core` or `bash chroot.install USER all`. This copies sources into the user's ~/.local/src, uses runuser for compilation and preserves an existing .xinitrc. It does not run X in the chroot. Use authenticated Git access for private repositories.

### Validation

Run `bash install.sh check` as a regular user. It uses Portage fixtures and a stand-in binary in disposable directories. The Gentoo workflow tests dependency plans in fresh amd64 OpenRC containers. The core job uses the dummy X driver. A separate NVIDIA probe checks for kernel exclusions on a kernel-free stage and reports an expected block as a warning. Optional jobs are advisory. Ubuntu/Xvfb separately exercises the patched session. Neither replaces a real RTX 3060, EFISTUB and OpenRC boot test. Check both workflows on your exact commit before relying on the installer.

## Desktop

The dock uses a reflective smoked glass strip and a raised violet orb. The six launchers are XFE, Browser, GIMP, st, Ark and Steam. Shortcuts depend on the programs being installed. Running tasks use wmctrl. The right side shows network state, sound controls, battery percentage where available, Larry and the clock. Right-click the panel or a desktop shortcut for the menu. The dock is intended for the primary monitor.

Super+D opens the profile launcher. Super+E opens XFE. Super+Enter starts st. Super+L locks, Super+Shift+E ends the WM session. Save first. Edit ~/.config/heritage/profile.ini or supply ~/.face for a personal avatar. The launcher opens System Settings and Power. Suspend, shutdown and reboot require a working login1 service and authorization. The network editor assumes NetworkManager. The sound button uses pavucontrol.

Larry claims the freedesktop notification service on the session bus. Avoid running a competing notification daemon. Click the face to review notifications, pin a message or ask for keyboard tips. History is in memory for this session, with up to 80 messages and three pinned shortcuts shown. This is basic text notification support without action buttons, persistent history or AI assistance. The slideshow reads ~/.local/share/heritage/Wallpaper and ~/Pictures/Wallpapers every ten minutes by default. Changes take effect at the next rotation. Enable WebP decoding in the image backend used by feh for the personal set.

## Scope and checks

The design was rebuilt from surviving assets and configuration. The lost prototype could not be compared pixel by pixel. Glass frames apply to floating windows. GTK 3 receives the widget theme. FOX/XFE and Qt/Ark keep their own interiors. Blue folder art is used on desktop shortcuts and in the launcher. The panel offers direct controls rather than a general system tray. The login option uses the GTK greeter. The lock screen is plain i3lock. st uses its installed colors. Multi-monitor positioning, compositor behavior, app-specific themes and hardware power controls need a real session test.

Run `bash install.sh check` as a non-root user for the renderer, patch syntax, scripts and isolated deployment/restore tests using stand-in binaries. The session test exercises notifications over D-Bus. The included GitHub Actions workflow builds upstream SXWM and tries the GTK shell on Xvfb. A successful run uploads a screenshot named session-test. The test runs with a temporary home and the included personal files. Review the workflow log before installing.

The patch derives from the supplied Vista SXWM project and depends on upstream SXWM. Preview system icons include KDE Breeze artwork (Uri Herrera and contributors, LGPL-3.0-or-later, https://invent.kde.org/frameworks/breeze-icons). Check upstream and original project licenses before redistribution. No new blanket license is assigned to third-party material.
