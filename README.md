# Gentoo Heritage

A Black Glass desktop for **Gentoo amd64, OpenRC and X11**. Patched SXWM draws the window frames and application icons. The Heritage shell brings together a searchable launcher, a full-width dock, Larry’s notification inbox, rotating wallpapers and System Settings.

![Gentoo Heritage with the glass launcher, System Settings, st and a network notification](preview/Heritage-C-Shell.webp)

*1280 × 800 capture from a [running X11 test session](https://github.com/Dequanjae/gentoo-heritage/actions/runs/53277103521) with Picom and software GLX. The account and notification are test data.*

[Installation and recovery](docs/install.md) · [Desktop guide](docs/desktop.md) · [Performance results](docs/renderer.md) · [GitHub Actions](https://github.com/Dequanjae/gentoo-heritage/actions)

## Install

Start from a working Gentoo terminal as your **regular desktop user**. You’ll need Git, Python 3, sudo or doas, and a working graphics driver. The reference system uses the amd64 glibc desktop profile with OpenRC and elogind.

```bash
git clone https://github.com/Dequanjae/gentoo-heritage.git
cd gentoo-heritage
bash install.sh
```

1. Choose **1** to install or update the desktop. To check the Portage plan first, choose **8** and rerun the installer afterward.
2. Press Enter for core alone, or enter **1 2** for core and Flatpak support. Leave the browser prompt at its default to skip Chromium.
3. Review the package plan and any license prompts. The installer builds the shell, SXWM and Fetch under your account and backs up managed files before deployment.
4. From a free TTY, start Heritage.

```bash
startx "$HOME/.local/bin/heritage-session"
```

The installer leaves EFI, the bootloader and graphical login activation alone. See the [installation guide](docs/install.md) for chroot setup, the XRender compositor fallback and recovery.

## Update an existing installation

Save local edits, then run these commands inside your checkout.

```bash
git fetch origin
git switch main
git pull --ff-only origin main
bash install.sh
```

Choose **1** to pick up libXrandr and the locking packages, then restart Heritage. Choose **3** for a user-only rebuild when dependencies are current. **9** checks installed tools. **10** restores a previous user deployment and leaves system packages in place.

## Software

| Selection | What you get |
| --- | --- |
| Core | SXWM, Heritage Shell, Xorg, Picom, st, Fetch, slock, xss-lock, D-Bus and elogind |
| Flatpak support | Flatpak, XDG Desktop Portal and its GTK backend |
| Optional apps | Chromium and Steam from Flathub, Photon Studio from a vendor Flatpak bundle, Amethyst Mod Manager from its developer’s Flatpak repository |
| AppImage | Hermes Desktop from a local x64 AppImage or an opt-in Canary download |
| Development | CMake, Ninja and GDB |

Use **4** to add or update individual apps. Hermes works without Flatpak. [App sources and permissions](docs/install.md#native-and-portable-applications)

Choose your own file manager and set it as the default folder handler for **Super+E**. Core also leaves the text editor, archive manager, image viewer and media player up to you.

## Using the desktop

| Shortcut | Action |
| --- | --- |
| Super+D or Super+R | Open the launcher and search installed apps |
| Super+Enter | Start st with Fetch |
| Super+B | Open the browser |
| Super+E | Open Home |
| Super+L | Lock the screen |
| Super+Shift+E | End the session immediately. Save your work first. |

Click the clock for **System Settings** or Larry’s face for notifications. Add WebP or SVG wallpapers to `~/Pictures/Wallpapers`. Personalize the launcher in `~/.config/heritage/profile.ini` or supply `~/.face`.

**Display** lists active outputs and lets you set the primary monitor. With one active display, preview supported resolutions, refresh rates and rotation. Choose **Keep** within 15 seconds or the shell requests the previous mode. [Display limits](docs/install.md#display-controls)

**Locking** defaults to ten minutes of inactivity. Test Super+L locally. Type your password and press Enter on the plain slock screen. Verify suspend and resume with your own elogind session before relying on automatic locking.

## How it runs

The C shell uses Xlib for input and windows, Clay for layout, XRender for drawing and Xft for text. It requires XRender 0.10 or later and a 32-bit ARGB visual. Both SXWM and the shell track monitor changes through libXrandr. The optional portal backend uses GTK. The shell runs without GTK.

SXWM redraws individual title-bar buttons and uploads only the visible frame edges. The dock reuses its glass and orb artwork. Large image uploads use standard X11 by default. [Benchmarks and optional MIT-SHM](docs/renderer.md#optional-shared-pixmaps)

Bundled artwork uses WebP. NanoSVG handles SVG, and the native loader converts external PNG icons to lossless WebP in `~/.cache/shell`. Original files stay untouched.

## Verification

Run `bash install.sh check` for local tests. The [X11 workflow](https://github.com/Dequanjae/gentoo-heritage/actions/runs/53277103521) builds both programs and tests interaction, rendering, virtual mode changes and rollback. The [Gentoo workflow](https://github.com/Dequanjae/gentoo-heritage/actions/runs/53277103492) checks Portage dependency plans and kernel protection. Physical NVIDIA performance, monitor hotplug, password authentication and suspend still need testing on real hardware.
-DEquanaje
