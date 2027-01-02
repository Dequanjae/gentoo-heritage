# Installation and recovery

Run `bash install.sh` from the repository. Each run performs one action. The script uses the Python modules in libexec, so keep the checkout together. Use `bash install.sh --help` for direct commands.

The reference target is amd64 glibc with the Gentoo 23.0 desktop profile, OpenRC, X11, NetworkManager and elogind. Have a working graphics driver and finish other emerge jobs first. For existing clones, save any local changes and update with the following commands.

~~~bash
git fetch origin
git switch dev/native-randr
git pull --ff-only origin dev/native-randr
bash install.sh
~~~

## Package selection

The desktop action always includes core. The packages-only, offline plan and preflight actions use just the groups you choose. Separate numbers with commas or spaces.

| Number | Group | Contents |
| --- | --- | --- |
| 1 | core | SXWM, C shell, st, Fetch, slock, xss-lock, libXrandr, elogind, Xorg, Picom, D-Bus, fonts and X11 helpers |
| 2 | apps | Flatpak, xdg-desktop-portal and the GTK backend |
| 4 | development | CMake, Ninja and GDB |
| 8 | complete | Groups 1, 2 and 4 |
| 9 | browser | Chromium via Flatpak, outside the desktop action |

## Native and portable applications

Portage excludes binary packages for `x11-terms/st`, `x11-misc/slock` and `x11-misc/xss-lock` during merges. Portage may leave already current builds in place. The user installation builds [Fetch](https://github.com/areofyl/fetch/tree/81eb71d960a7d899f0dc1544d56cb4bf62adfeec) from pinned source alongside the shell and SXWM. It checks the build before deployment. Super+Enter runs the private Fetch binary in st with `-l gentoo`. Exit Fetch to reach the shell. No global fetch binary is replaced.

For the desktop plus Flatpaks use menu action 1 and package groups `1 2`. Select apps at the final prompt. For packages-only, offline or chroot installs, install the apps as your desktop account after boot. Action 4 accepts individual choices or `all`. The direct equivalents are below.

~~~bash
bash install.sh apps chromium steam amethyst
bash install.sh apps photon
~~~

Chromium and Steam use Flathub. Steam is packaged by the community. Amethyst uses the developer's stable remote. Its [permissions](https://github.com/ChrisDKN/Amethyst-Mod-Manager/blob/main/flatpak/io.github.Amethyst.ModManager.yml) include home and the Steam Flatpak data directory. Review the prompts. No blanket permission overrides are applied. Start Steam and install a game before checking detection in Amethyst. Custom library paths must be accessible to both apps. Test Proton, mod deployment and NVIDIA graphics on your machine.

Download the Intel/AMD Linux Flatpak from [Photon Studio](https://www.tenzen.studio/photon/). Supply the path to the official Photon-Studio-*.flatpak file at the prompt or set `HERITAGE_PHOTON_BUNDLE` to its path. New versions require a fresh vendor download. Check the [publisher's instructions](https://www.tenzen.studio/install/linux/). No third-party install script is executed.

The session exports user and system Flatpak desktop entries before starting D-Bus. The Heritage portal profile selects the GTK backend, which brings GTK to the host. Core has no portal requirement. This setup provides common dialogs, without promising screen sharing. Restart your session after upgrading. If a selected app fails, the installer continues and lists a retry command. Check installed apps with `flatpak list --user --app`.

## Hermes Desktop AppImage

Use menu action 4, then option 5, or run `bash install.sh apps hermes` as your desktop account. No Flatpak or Flathub setup is needed. Enter the path of a trusted Nous Research Linux x86_64 AppImage, or type `canary` to download the full x64 bundle from the [official Canary page](https://hermes-assets.nousresearch.com/releases/canary/index.html). Enter skips Hermes. The preview shares data with Stable. Back up `~/.hermes` or your custom Hermes home first.

For repeat installs set `HERITAGE_HERMES_APPIMAGE` to an absolute file path. The installer checks the AppImage header, CPU architecture and transfer length. These checks do not authenticate a local file. It never runs the download during installation. If the release layout changes, use the local file option.

Open **Hermes Desktop** under All applications. The [upstream requirements](https://hermes-agent.nousresearch.com/docs/getting-started/installation/) include glibc 2.35+ on x86_64 and FUSE for normal mounting. Without FUSE, try `~/Applications/Gentoo-Heritage/Hermes-Desktop.AppImage --appimage-extract-and-run`. No sandbox flags or system packages are changed.

Rerun the command to update. To remove the app, close it and delete `~/Applications/Gentoo-Heritage/Hermes-Desktop.AppImage` and `heritage-hermes.desktop` under `$XDG_DATA_HOME/applications` (normally `~/.local/share/applications`). User data and bundles are separate from Heritage desktop rollback.

## Remaining host setup

- Configure a file manager for `inode/directory`. Folder shortcuts use `xdg-open`.
- **Screen locking** uses the Portage slock build with its managed permissions. The session starts `xss-lock -- slock`. Set `HERITAGE_LOCK_SECONDS` to 1–32767 seconds before starting Heritage to change the 600-second X11 idle timeout. This replaces the old heritage-locker hook. Avoid running another automatic locker in parallel.
- **Check locking locally** with `heritage-doctor`, Super+L, then wait for the idle timeout (or run `xset s activate` if installed). Type your password and press Enter to unlock each time. Check `loginctl session-status` and test suspend/resume while present. Sleep locking depends on elogind signals and may race suspend because stock slock does not acknowledge lock readiness to xss-lock. Inspect `~/.local/state/heritage/session.log` if locking fails.
- Settings uses optional `nmtui` for connections and `wpctl` for volume and mute. No native audio device picker ships yet.
- Configuration changes affect new deployments. Existing personal overrides, installed packages, archive associations and display-manager services stay intact. Review preserved custom shortcuts if you previously used Rofi or i3lock.

## Stages

The offline plan prints direct packages. Preflight asks Portage to resolve dependencies in pretend mode and writes a log. System installation repeats those checks, requests approval for scoped configuration and licenses, and asks before emerging packages. The menu elevates system steps with sudo or doas. User setup builds and validates the shell and SXWM in a staging directory, then backs up and deploys managed files. Choose to create a startx file only if needed.

For example, run individual stages for core plus applications with the same entry point.

~~~bash
bash install.sh plan core --add apps
sudo bash install.sh preflight core --add apps
sudo bash install.sh system core --add apps
bash install.sh user
bash install.sh apps
~~~

Inside a Gentoo chroot, mount the target home, create the regular desktop account, and choose action 6 as root. Core and complete are available. The chroot step copies sources into the account and runs the build as that user. It creates ~/.xinitrc only if absent.

After boot, test from a free TTY. The second command below is an alternative for XRender.

~~~bash
startx "$HOME/.local/bin/heritage-session"
HERITAGE_PICOM=picom-xrender startx "$HOME/.local/bin/heritage-session"
~~~


## Display controls

Use menu action 1 to install `x11-libs/libXrandr` and rebuild both programs. RandR 1.5 supplies logical monitor geometry. Older servers use the full X screen as one work area. The installer no longer requests Xinerama, xset or xrdb directly. Other packages may still pull them in.

The arrows on the Display page select active outputs and driver-advertised resolution/refresh pairs. A missing refresh rate means the server supplied no timing. Setting primary takes effect immediately. Multi-output layouts are observed as configured. The page does not enable disconnected outputs or rearrange displays.

Preview applies to a single active, unmirrored output at the origin and requires at least 640 × 480. Confirm within 15 seconds or choose Revert. Closing the settings window also requests rollback. Automatic rollback requires a running shell and the same output configuration. Avoid changing cables during a preview. If the display stays blank, switch to a TTY and restart the X session after saving work where possible. No changes are written to Xorg configuration.

## Recovery

Action 10 lists desktop backups newest first. Choose a number and review the confirmation. Restoring replaces later edits to managed files and removes files created by that deployment. It does not uninstall packages or revert system configuration. The installer also prints an exact rollback command for each deployment.

| Symptom | What to check |
| --- | --- |
| NVIDIA pulls in kernel packages | Verify the running kernel and driver separately. The installer excludes kernel and boot packages and leaves EFI, bootloader, partitions and make.conf untouched. |
| Optional stage failed | Exit 2 can mean a partial install. Check the failed package in the log and retry that group. Exit 1 indicates a required stage failed. |
| Desktop fails after an upgrade | Return to a TTY. Use the exact backup path printed by the installer with `bash install.sh rollback /absolute/path/to/backup`. Review later edits before confirming. |

System logs live under `/var/log/gentoo-heritage/`. User logs and deployment backups live under `~/.local/state/heritage/`. User rollback restores managed files only. Approved license changes use `/etc/portage/package.license/heritage`, with separate backups under `/var/backups/gentoo-heritage/`.
