# Installation and recovery

Run `bash install.sh` from the repository. Each run performs one action. The script uses the Python modules in libexec, so keep the checkout together. Use `bash install.sh --help` for direct commands.

The reference target is amd64 glibc with the Gentoo 23.0 desktop profile, OpenRC, X11, NetworkManager and elogind. Have a working graphics driver and finish other emerge jobs first. For existing clones, save any local changes and update with the following commands.

~~~bash
git fetch origin
git switch main
git pull --ff-only origin main
bash install.sh
~~~

## Package selection

The desktop action always includes core. The packages-only, offline plan and preflight actions use just the groups you choose. Separate numbers with commas or spaces.

| Number | Group | Contents |
| --- | --- | --- |
| 1 | core | Xorg, SXWM and Clay build dependencies, XFE, st, Picom, libwebp with PNG support for cwebp, D-Bus, Rofi, i3lock and X11 utilities |
| 2 | apps | Ark, GIMP, ARandR, pavucontrol, NetworkManager applet and LXAppearance |
| 3 | gaming | Steam if the configured repositories provide it |
| 4 | development | CMake, Ninja and GDB |
| 5 | login | LightDM and GTK greeter packages only |
| 6 | fetch | Terminal information utility when available |
| 7 | appearance | LXAppearance only |
| 8 | complete | Groups 1 through 5 |
| 9 | browser | Browser only, outside the desktop action |

Browser options are none, Firefox binary, Google Chrome, Vivaldi and Chromium through Flatpak. Chromium needs an existing user Flathub remote. The dock honors a configured HTTPS handler or looks for an installed browser. Independent programs and the optional login greeter can install GTK. The Heritage shell itself has no GTK dependency.

## Stages

The offline plan prints direct packages. Preflight asks Portage to resolve dependencies in pretend mode and writes a log. System installation repeats those checks, requests approval for scoped configuration and licenses, and asks before emerging packages. The menu elevates system steps with sudo or doas. User setup builds and validates the shell and SXWM in a staging directory, then backs up and deploys managed files. Choose to create a startx file only if needed.

For example, run individual stages for core plus applications and Firefox with the same entry point.

~~~bash
bash install.sh plan core --add apps --browser firefox
sudo bash install.sh preflight core --add apps --browser firefox
sudo bash install.sh system core --add apps --browser firefox
bash install.sh user
~~~

Inside a Gentoo chroot, mount the target home, create the regular desktop account, and choose action 6 as root. Core and complete are available. The chroot step copies sources into the account and runs the build as that user. It creates ~/.xinitrc only if absent.

After boot, test from a free TTY. The second command below is an alternative for XRender.

~~~bash
startx "$HOME/.local/bin/heritage-session"
HERITAGE_PICOM=picom-xrender startx "$HOME/.local/bin/heritage-session"
~~~

Action 5 registers the session only after you confirm the TTY test. It optionally installs the greeter theme and backs up existing files under /var/backups/heritage-login.*. It never enables a display manager.

## Recovery

Action 10 lists desktop backups newest first. Choose a number and review the confirmation. Restoring replaces later edits to managed files and removes files created by that deployment. It does not uninstall packages or revert system configuration. The installer also prints an exact rollback command for each deployment.

| Symptom | What to check |
| --- | --- |
| XFE is masked or FOX flags are missing | Review the suggested `~amd64` exceptions for XFE and FOX 1.6 and the FOX `png truetype` flags. The global stable keyword policy stays in place. |
| NVIDIA pulls in kernel packages | Verify the running kernel and driver separately. The installer excludes kernel and boot packages and leaves EFI, bootloader, partitions and make.conf untouched. |
| Optional stage failed | Exit 2 can mean a partial install. Check the failed package in the log and retry that group. Exit 1 indicates a required stage failed. |
| Desktop fails after an upgrade | Return to a TTY. Use the exact backup path printed by the installer with `bash install.sh rollback /absolute/path/to/backup`. Review later edits before confirming. |

System logs live under `/var/log/gentoo-heritage/`. User logs and deployment backups live under `~/.local/state/heritage/`. User rollback restores managed files only. Approved Portage edits use dedicated `heritage` files under `/etc/portage/package.accept_keywords/`, `package.use/` and `package.license/`, with separate backups under `/var/backups/gentoo-heritage/`.
