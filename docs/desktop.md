# Desktop guide

*Captured at 1280 × 800 by the [Xvfb session test](https://github.com/Dequanjae/gentoo-heritage/actions/runs/53277103521) on [7fe2ad3](https://github.com/Dequanjae/gentoo-heritage/commit/7fe2ad3c42f595a998854e8087a1b99d5cca277a). Picom uses the default GLX profile with software rendering. The test account is named runner. The network message is a test notification. Your profile, wallpaper, available applications and icons will vary.*

## Using the Clay launcher

Xlib creates the windows and handles input. Clay computes control positions, XRender composites the glass and icons, and Xft measures and draws the text. See the [renderer notes](renderer.md) for current text limitations. The shell uses the same rectangles for painting and hit testing. The Clay header ships with the source.

GLib runs the event loop, GIO provides D-Bus and application discovery, libwebp decodes WebP, and NanoSVG rasterizes SVG at the requested size. The build checks the shell linkage in CI and rejects GTK, GDK, Cairo and Pango. Independent programs such as the optional GTK portal backend can still install GTK. Choose core alone for the smallest host installation. Existing system libraries and user themes are left in place.

Type to search. Use Ctrl+A to select all, Shift+arrows to extend the selection and Ctrl+V to paste plain UTF-8 text up to 1 KiB. Move through results with the arrow keys, Page Up, Page Down or the scroll wheel. Tab and Shift+Tab cycle through shortcuts and controls. Enter activates the selection and Escape closes the launcher. These custom controls lack individual screen reader roles. The shell uses the primary active RandR monitor, requires an ARGB visual and uses pixel dimensions without automatic HiDPI scaling.

The GLX configuration repaints the full frame to avoid stale pixels behind the glass. This can increase GPU work. Picom can also use its XRender backend. The shell uses XRender with either compositor backend.

## Desktop features

- SXWM shows a 16 px icon beside each window title when space permits. It follows changes to `_NET_WM_ICON` and falls back to matching Heritage or system artwork. Frames without a match keep the original text alignment.
- Picom blurs the backdrop using Dual Kawase on GLX or Gaussian blur on XRender. The launcher and orb use shaped edges.
- The glass launcher has a raised silver avatar, classic icon artwork and a compact favorites list. Shortcuts for optional apps stay visible. Launching a missing app displays a message.
- Click the clock to open the six-category Control centre. Choose Appearance to change the slideshow interval or Notifications & Larry to silence pop-ups. Click a compact notification to open Larry’s full inbox.
- One resident C process, `heritage-shell`, runs the dock, desktop shortcuts, searchable launcher, settings, power controls, notification inbox and wallpaper rotation.
- X11 client-list changes trigger one task refresh per event batch. RandR updates move the dock, desktop shortcuts and Larry notifications to the primary display. Clock, battery, network status and wallpaper use timers. Python 3 handles installation and rollback.
- The installer checks Portage dependencies before compiling. It requests approval for licenses and separates optional applications from the core desktop.
- The installer builds SXWM, the shell and Fetch under your user account, backs up managed files and prints a rollback command.

## Using Heritage

| Shortcut | Action |
| --- | --- |
| Super + D | Open or close the profile launcher |
| Super + E | Open Home in your default file manager |
| Super + Enter | Open st with Fetch |
| Super + B | Open the browser |
| Super + R | Open Heritage application search |
| Super + L | Lock the screen with slock |
| Super + Shift + E | End the SXWM session immediately. Save your work first |

- **Profile** — Set your display name and avatar in `~/.config/heritage/profile.ini` or supply `~/.face`.
- **Wallpapers** — Add WebP or SVG images to `~/Pictures/Wallpapers`. The slideshow starts with Geese0.webp when available, then rotates every ten minutes by default. Bundled wallpapers live in `~/.local/share/heritage/Wallpaper`.
- **Larry** — Click his face for unread messages. Pin up to three visible shortcuts, silence pop-ups in Settings, or right-click the dock for Ask Larry. The inbox holds up to 80 messages in memory. Avoid competing notification daemons.
- **Power** — Suspend, restart and shutdown require login1 authorization, typically through elogind on OpenRC.
- **Custom keybindings** — If you preserved an older `~/.config/sxwmrc`, update Super+D to run `$HOME/.local/bin/heritage-shell menu` and Super+B to run `heritage-browser`.

## Build and verification

The [C sources](../shell) build with `bash install.sh build shell`. The window manager is built separately by `bash install.sh build sxwm` from SXWM revision `f121814` with the included Vista titlebar patch. Run `bash install.sh check` as a regular user for the installer, renderer and recovery tests.

- [Ubuntu/Xvfb](https://github.com/Dequanjae/gentoo-heritage/actions/runs/53277103521) compiled both programs, launched the session and tested the launcher with mouse and keyboard input, checked the rendered panel contrast on XRender and software GLX, and exercised notifications and settings. The lock test uses real xss-lock with a stand-in for slock and a simulated login1 service. It checks Super+L, two X11 screensaver activations and a sleep signal. Authentication and physical suspend require local testing.
- [Gentoo OpenRC](https://github.com/Dequanjae/gentoo-heritage/actions/runs/53277103492) resolved core with the dummy X driver. The NVIDIA check only exercises the package planner. Physical GPU operation, suspend and EFISTUB boot still require hardware testing.

## Assets and credits

This repository contains personal wallpapers, icons and cursors. Keep it private unless you have reviewed their redistribution rights. The [bundled HTML preview](../preview/index.html) is an older layout illustration. The [README screenshot](../README.md) comes from a running session.

The patch derives from the supplied Vista SXWM project. Preview icons include [KDE Breeze artwork](https://invent.kde.org/frameworks/breeze-icons) by Uri Herrera and contributors, LGPL-3.0-or-later. Third-party materials retain their original licenses.
