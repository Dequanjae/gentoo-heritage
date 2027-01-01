# Gentoo Heritage

A Black Glass desktop for Gentoo Linux, built around [SXWM](https://github.com/uint23/sxwm), X11 and Picom. A violet Gentoo orb opens the launcher. Larry, the cow at the other end of the panel, keeps track of notifications.

**This branch runs a GTK-free C shell on X11.** [Clay v0.14](vendor/clay/README.md) lays out the launcher, dock controls, desktop shortcuts, menus, Larry, settings and power controls. The patched SXWM window manager and Picom compositor remain separate processes.

![Heritage running on X11 with the Clay launcher, System Settings, Black Glass dock and a notification from Larry](preview/Heritage-C-Shell.png)

*Captured at 1280 × 800 by the [Xvfb session test](https://github.com/Dequanjae/gentoo-heritage/actions/runs/53174975047) on [f4b85c5](https://github.com/Dequanjae/gentoo-heritage/commit/f4b85c5efb31af3c4986edef244807a24f85e459). This capture uses XRender. The test account is named runner. The network message is a test notification. Your profile, wallpaper, available applications and icons will vary.*

## Using the Clay launcher

Xlib creates the windows and handles input. Clay computes control positions, Cairo draws the glass and icons, and Pango measures and renders the text. The shell uses the same rectangles for painting and hit testing. The Clay header ships with the source.

GLib runs the event loop, GIO provides D-Bus and application discovery, and the standalone GdkPixbuf library decodes images. The build checks the shell linkage in CI and rejects GTK and GDK. Independent programs such as GIMP, LXAppearance and the optional LightDM GTK greeter can still install GTK. Leave those groups out if you want a minimal setup. Existing system libraries and user themes are left in place.

Type to search. Use Ctrl+A to select all, Shift+arrows to extend the selection and Ctrl+V to paste plain UTF-8 text up to 1 KiB. Move through results with the arrow keys, Page Up, Page Down or the scroll wheel. Tab and Shift+Tab cycle through shortcuts and controls. Enter activates the selection and Escape closes the launcher. These custom controls lack individual screen reader roles. The shell uses the first Xinerama screen, requires an ARGB visual and uses pixel dimensions without automatic HiDPI scaling.

The GLX configuration repaints the full frame to avoid stale pixels behind the glass. This can increase GPU work. XRender is also available.

## Desktop features

- SXWM shows a 16 px icon beside each window title when space permits. It follows changes to `_NET_WM_ICON` and falls back to matching Heritage or system artwork. Frames without a match keep the original text alignment.
- Picom blurs the backdrop using Dual Kawase on GLX or Gaussian blur on XRender. The launcher and orb use shaped edges.
- The glass launcher has a raised silver avatar, classic icon artwork and a compact favorites list. Shortcuts for optional apps stay visible. Launching a missing app displays a message.
- Click the clock to open the six-category Control centre. Choose Appearance to change the slideshow interval or Notifications & Larry to silence pop-ups. Click a compact notification to open Larry’s full inbox.
- One resident C process, `heritage-shell`, runs the dock, desktop shortcuts, searchable launcher, settings, power controls, notification inbox and wallpaper rotation.
- X11 client-list changes trigger task refreshes. Clock, battery, network status and wallpaper use timers. Python 3 handles installation and rollback.
- The installer checks Portage dependencies before compiling. It offers scoped XFE and FOX fixes, requests approval for licenses and separates optional applications from the core desktop.
- The installer builds both native binaries under your user account, backs up managed files and prints a rollback command.

## Try the C desktop

The target is **Gentoo amd64, glibc, OpenRC, X11** with the `default/linux/amd64/23.0/desktop` profile. Start with a working TTY, a configured graphics driver, network access and a regular account with sudo or doas. Finish any active emerge first.

### New checkout

```bash
git clone --branch dev/clay-shell https://github.com/Dequanjae/gentoo-heritage.git
cd gentoo-heritage
```

### Existing checkout

Save local changes before switching branches. From the repository directory run

```bash
git fetch origin
git switch dev/clay-shell
git pull --ff-only origin dev/clay-shell
```

If the C desktop dependencies are already installed, run `bash install.sh user` as your regular desktop user and restart the Heritage session. To compile just the shell without deploying, run `bash build-shell.sh`.

### Check, install and start

```bash
bash install.sh plan core
sudo bash install.sh preflight core
```

Preflight runs Portage in pretend mode and tests proposals against a temporary configuration. It writes a log without installing packages or applying configuration. If the core resolves, start the wizard **as your regular user**.

```bash
bash install.sh
```

Choose **Core** and **none** for the smallest installation. The wizard elevates only the system package stage. For a first test, keep your existing `.xinitrc` and launch from a free TTY.

```bash
startx "$HOME/.local/bin/heritage-session"
```

For the XRender compositor configuration, prefix the start command with `HERITAGE_PICOM=picom-xrender`. Only after a successful TTY test, optionally register the LightDM session with `sudo bash login.install --theme`. The installer leaves display manager activation to you.

## Package choices

| Mode | What it requests |
| --- | --- |
| `core` | Xorg, GLib, GdkPixbuf, librsvg, Pango, Cairo, XFE, st, Picom, feh, D-Bus, Rofi, i3lock, X11 utilities and build dependencies |
| `apps` | Ark, GIMP, ARandR, pavucontrol, NetworkManager applet and LXAppearance |
| `gaming` | Steam launcher if a configured repository provides it |
| `development` | CMake, Ninja and GDB |
| `login` | LightDM and GTK greeter packages |
| `complete` | Core plus all four optional groups |

The wizard includes core with any group. Direct system commands install the named group independently. For example, add applications later with `sudo bash install.sh system apps`. Browser choices are `firefox` (binary), `chrome`, `vivaldi`, `flatpak` (Chromium through an existing user Flathub remote) and `none`. The dock uses your default HTTPS handler or a detected browser. Optional icons remain visible even when the corresponding program is absent.

For manual stages, chroot installation, and package policy see the [detailed installer guide](https://github.com/Dequanjae/gentoo-heritage/blob/ebda52c303110af35978e794a62409828ef01ea4/README.md#development-installer).

## Using Heritage

| Shortcut | Action |
| --- | --- |
| Super + D | Open or close the profile launcher |
| Super + E | Browse files in XFE |
| Super + Enter | Open st |
| Super + B | Open the browser |
| Super + R | Run a command with Rofi |
| Super + L | Lock with i3lock |
| Super + Shift + E | End the SXWM session immediately. Save your work first |

- **Profile** — Set your display name and avatar in `~/.config/heritage/profile.ini` or supply `~/.face`.
- **Wallpapers** — Add images to `~/Pictures/Wallpapers`. The slideshow starts with Geese0.webp when available, then rotates every ten minutes by default. Bundled wallpapers live in `~/.local/share/heritage/Wallpaper`.
- **Larry** — Click his face for unread messages. Pin up to three visible shortcuts, silence pop-ups in Settings, or right-click the dock for Ask Larry. The inbox holds up to 80 messages in memory. Avoid competing notification daemons.
- **Power** — Suspend, restart and shutdown require login1 authorization, typically through elogind on OpenRC.
- **Custom keybindings** — If you preserved an older `~/.config/sxwmrc`, update Super+D to run `$HOME/.local/bin/heritage-shell menu` and Super+B to run `heritage-browser`.

## Troubleshooting and recovery

| Symptom | What to check |
| --- | --- |
| XFE is masked or FOX flags are missing | Review the suggested `~amd64` exceptions for XFE and FOX 1.6 and the FOX `png truetype` flags. The global stable keyword policy stays in place. |
| NVIDIA pulls in kernel packages | Verify the running kernel and driver separately. The installer excludes kernel and boot packages and leaves EFI, bootloader, partitions and make.conf untouched. |
| Optional stage failed | Exit 2 can mean a partial install. Check the failed package in the log and retry that group. Exit 1 indicates a required stage failed. |
| Desktop fails after an upgrade | Return to a TTY. Use the exact backup path printed by the installer with `bash rollback.sh /absolute/path/to/backup`. Review later edits before confirming. |

System logs live under `/var/log/gentoo-heritage/`. User logs and deployment backups live under `~/.local/state/heritage/`. User rollback restores managed files only. Approved Portage edits use dedicated `heritage` files under `/etc/portage/package.accept_keywords/`, `package.use/` and `package.license/`, with separate backups under `/var/backups/gentoo-heritage/`.

## Build and verification

The [C sources](https://github.com/Dequanjae/gentoo-heritage/tree/dev/clay-shell/shell) build with `bash build-shell.sh`. The window manager is built separately by `bash build-sxwm.sh` from SXWM revision `f121814` with the included Vista titlebar patch. Run `bash install.sh check` as a regular user for the installer, renderer and recovery tests.

- [Ubuntu/Xvfb](https://github.com/Dequanjae/gentoo-heritage/actions/runs/53174975047) compiled both programs, launched the session and tested the launcher with mouse and keyboard input, checked the rendered panel contrast on XRender and software GLX, and exercised notifications and settings.
- [Gentoo OpenRC](https://github.com/Dequanjae/gentoo-heritage/actions/runs/53173418661) resolved core with the dummy X driver. The stock repository lacked Steam. The NVIDIA probe hit the expected kernel exclusion on a kernel-free stage. Physical GPU operation, suspend and EFISTUB boot still require hardware testing.

## Assets and credits

This repository contains personal wallpapers, icons and cursors. Keep it private unless you have reviewed their redistribution rights. The bundled HTML preview is an older layout illustration. The screenshot above comes from a running session.

The patch derives from the supplied Vista SXWM project. Preview icons include [KDE Breeze artwork](https://invent.kde.org/frameworks/breeze-icons) by Uri Herrera and contributors, LGPL-3.0-or-later. Third-party materials retain their original licenses.
