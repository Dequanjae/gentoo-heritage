# Gentoo Heritage

A Black Glass desktop for Gentoo Linux, built around [SXWM](https://github.com/uint23/sxwm), X11 and Picom. A violet Gentoo orb opens the launcher. Larry, the cow at the other end of the panel, keeps track of notifications.

**This experimental branch uses [Clay v0.14](vendor/clay/README.md) for the C application launcher.** The previous GTK launcher remains available on [dev/c-shell](https://github.com/Dequanjae/gentoo-heritage/tree/dev/c-shell). The original Python desktop remains on main.

![Heritage running on X11 with the Clay launcher, System Settings, Black Glass dock and a notification from Larry](preview/Heritage-C-Shell.png)

*Captured at 1280 × 800 by the [Xvfb session test](https://github.com/Dequanjae/gentoo-heritage/actions/runs/53130274038) on [d31e6cc](https://github.com/Dequanjae/gentoo-heritage/commit/d31e6cca9d92a186eb7d229afcf85b067ad964c2). This capture uses software GLX. The test account is named runner. The network message is a test notification. Your profile, wallpaper, available applications and icons will vary.*

## Using the Clay launcher

Clay lays out the favorites, search field, profile and shortcuts. Cairo and Pango draw the interface using the same coordinates as the mouse controls. GTK 3 hosts the popup, handles text input and runs the rest of the shell. The Clay header ships with the source and needs no extra Portage package.

Type to search. Move through results with the arrow keys, Page Up, Page Down or the scroll wheel. Tab and Shift+Tab cycle through shortcuts and controls. Enter activates the selection and Escape closes the launcher. The custom rows lack individual screen reader controls in this version.

The GLX configuration repaints the full frame to avoid stale pixels behind the glass. This can increase GPU work. XRender is also available.

## Desktop features

- Picom blurs the backdrop using Dual Kawase on GLX or Gaussian blur on XRender. The launcher and orb use shaped edges.
- The glass launcher has a raised silver avatar, classic icon artwork and a compact favorites list. Shortcuts for optional apps stay visible. Launching a missing app displays a message.
- Click the clock to open the six-category Control centre. Choose Appearance to change the slideshow interval or Notifications & Larry to silence pop-ups. Click a compact notification to open Larry’s full inbox.
- One resident C process, `heritage-shell`, runs the dock, desktop shortcuts, searchable launcher, settings, power controls, notification inbox and wallpaper rotation.
- GTK 3, Cairo, GIO and X11 handle the interface. The shell no longer needs Python, PyGObject, Pycairo or xprop. Python 3 still handles installation and rollback.
- The installer checks Portage dependencies before compiling. It offers scoped XFE and FOX fixes, requests approval for licenses and separates optional applications from the core desktop.
- The installer builds both native binaries under your user account, backs up managed files and prints a rollback command.

## Try the C desktop

The target is **Gentoo amd64, glibc, OpenRC, X11** with the `default/linux/amd64/23.0/desktop` profile. Start with a working TTY, a configured graphics driver, network access and a regular account with sudo or doas. Finish any active emerge first.

### New checkout

```bash
git clone --branch dev/clay-launcher https://github.com/Dequanjae/gentoo-heritage.git
cd gentoo-heritage
```

### Existing checkout

Save local changes before switching branches. From the repository directory run

```bash
git fetch origin
git switch dev/clay-launcher
git pull --ff-only origin dev/clay-launcher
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
| `core` | Xorg, GTK 3, XFE, st, Picom, feh, D-Bus, Rofi, i3lock, X11 utilities and build dependencies |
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

The [C sources](https://github.com/Dequanjae/gentoo-heritage/tree/dev/clay-launcher/shell) build with `bash build-shell.sh`. The window manager is built separately by `bash build-sxwm.sh` from SXWM revision `f121814` with the included Vista titlebar patch. Run `bash install.sh check` as a regular user for the installer, renderer and recovery tests.

- [Ubuntu/Xvfb](https://github.com/Dequanjae/gentoo-heritage/actions/runs/53130274038) compiled both programs, launched the session and tested the launcher with mouse and keyboard input, checked the rendered panel contrast on XRender and software GLX, and exercised notifications and settings.
- [Gentoo OpenRC](https://github.com/Dequanjae/gentoo-heritage/actions/runs/53124992130) resolved core with the dummy X driver. The stock repository lacked Steam. The NVIDIA probe hit the expected kernel exclusion on a kernel-free stage. Physical GPU operation, suspend and EFISTUB boot still require hardware testing.

## Assets and credits

This repository contains personal wallpapers, icons and cursors. Keep it private unless you have reviewed their redistribution rights. The bundled HTML preview is an older layout illustration. The screenshot above comes from a running session.

The patch derives from the supplied Vista SXWM project. Preview icons include [KDE Breeze artwork](https://invent.kde.org/frameworks/breeze-icons) by Uri Herrera and contributors, LGPL-3.0-or-later. Third-party materials retain their original licenses.
