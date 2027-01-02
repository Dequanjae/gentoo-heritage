# Gentoo Heritage

A Black Glass desktop for **Gentoo amd64, OpenRC and X11**. Open the launcher from the purple Gentoo orb, open folders with your default file manager, and check notifications with Larry.

The native C shell uses **XRender and Xft** by default. Xlib handles windows and input, Clay lays out controls, and Picom blurs the glass. Patched SXWM draws each window’s title bar and application icon.

The shell and SXWM share libwebp and NanoSVG. Bundled artwork ships as WebP. PNG app icons are converted on demand inside the C image loader using LodePNG and libwebp and cached in `~/.cache/shell`.

![Running Heritage session with the launcher, title-bar icons, Settings and Larry](preview/Heritage-C-Shell.webp)

[Desktop guide](docs/desktop.md) · [Installer and recovery](docs/install.md) · [Renderer benchmarks](docs/renderer.md) · [Tests](https://github.com/Dequanjae/gentoo-heritage/actions)

## Native X11 display controls

Open **System Settings → Display** to cycle through active outputs, see the resolution and refresh rate, and set the primary monitor. On one active display, preview a supported mode or rotation and choose **Keep** within 15 seconds. Settings apply to the current session. [Display limitations and recovery](docs/install.md#display-controls)

SXWM and Heritage use libXrandr for monitor changes. Xlib sets the cursor resources and idle timeout. The desktop no longer calls xset, xrdb or the xrandr utility at runtime.

## What comes with Heritage

**Core** builds patched SXWM and the C shell with the launcher, dock, Larry notifications, wallpaper slideshow, basic settings and power menu. Portage supplies Xorg, Picom, D-Bus, elogind, st, slock and xss-lock. Fetch builds under your user account.

**Optional** package group 2 adds Flatpak and the GTK portal backend. Choose each app separately. Group 4 adds CMake, Ninja and GDB.

**Bring your own** file manager, archive utility, editor, image viewer and media player. Super+E uses the default folder handler. The session starts from a TTY. Updates preserve applications you already installed.

## Fresh install

From a working Gentoo terminal, run as your **regular desktop user** with Git, Python 3 and sudo or doas available.

~~~bash
git clone --branch dev/native-randr https://github.com/Dequanjae/gentoo-heritage.git
cd gentoo-heritage
bash install.sh
~~~

Choose **1** and enter **1 2** for core plus Flatpak support. Select apps after the desktop deploys. For core alone, press Enter for the group and browser prompts. Package group 4 adds optional development tools.

| Application | Source |
| --- | --- |
| st | Portage source build on install or upgrade |
| slock and xss-lock | Portage source builds for manual and automatic locking |
| Fetch | Pinned C source built during user setup |
| Chromium and Steam | User Flathub remote |
| Photon Studio | [Tenzen Linux x64 Flatpak bundle](https://www.tenzen.studio/photon/) |
| Amethyst Mod Manager | [Developer's stable Flatpak repository](https://github.com/ChrisDKN/Amethyst-Mod-Manager) |
| Hermes Desktop | [Nous Research Linux x64 AppImage](https://hermes-assets.nousresearch.com/releases/canary/index.html) |

Use **4** later to add individual apps. The dock pins Browser and st. Installed apps appear under All applications. See [installation notes](docs/install.md) for bundle updates, portal requirements and Steam compatibility.

**Before first use**, choose a default file manager. Test **Super+L** and unlock with your account password. The plain slock screen has no text field. Automatic locking defaults to 10 minutes. Verify suspend and resume with elogind on your machine. Start from a TTY. No graphical login screen is configured.

For Hermes alone run `bash install.sh apps hermes`. Supply your trusted Linux x64 AppImage or type `canary` to download the preview. Back up `~/.hermes` before using Canary. This option works without Flatpak.

## Update an existing desktop

Save any local changes first. From the repository directory, run as your desktop user.

~~~bash
git fetch origin
git switch dev/native-randr
git pull --ff-only origin dev/native-randr
bash install.sh
~~~

Choose **1** to install the new core locking dependencies and redeploy. Use **3** only if all dependencies are already installed. Restart Heritage to load the new binaries and Flatpak environment. Choose **10** to restore a previous user deployment.

## Installer menu

| Goal | Menu choice |
| --- | --- |
| Preview packages offline or check Portage dependencies | 7 or 8 |
| Install additional packages without rebuilding | 2 |
| Rebuild and deploy after a Git update | 3 |
| Install or update user apps | 4 |
| Install from a Gentoo chroot as root | 6 |
| Check installed tools or restore a desktop backup | 9 or 10 |
| Test the project or build without deploying | 11 or 12 |

## First login

From a free TTY, start the desktop with the following command.

~~~bash
startx "$HOME/.local/bin/heritage-session"
~~~

**Super+D** opens the launcher, **Super+E** opens Home in your default file manager and **Super+Enter** starts st. Save your work before using **Super+Shift+E** to end the session.

The installer leaves boot settings and display manager activation alone. Configure your graphics driver separately.

## Renderer notes

The shell caches icons, the Gentoo orb, window buffers and launcher artwork. Hover updates repaint only the affected dock buttons. SXWM sends the visible frame edges and updates title-bar controls individually. Large uploads use regular X11 by default. Optional MIT-SHM support is documented in the renderer notes. The [Xvfb benchmarks](docs/renderer.md) compare synchronized redraw costs and client memory. Physical NVIDIA performance remains unverified.

The shell requires XRender 0.10 or later and a 32-bit ARGB visual. It runs without GTK, Cairo or Pango linked into the shell. Optional applications may still use those libraries. Complex scripts, right-to-left text and automatic font fallback have limited support.
