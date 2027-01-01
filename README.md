# Gentoo Heritage

A Black Glass desktop for **Gentoo amd64, OpenRC and X11**. Patched SXWM draws the glass window frames and application icons. The C shell uses Xlib, Clay, XRender and Xft, with Picom for blur.

![Running Heritage session with the launcher, title-bar icons, Settings and Larry](preview/Heritage-C-Shell.png)

**Experimental renderer** · [Stable desktop on main](https://github.com/Dequanjae/gentoo-heritage/tree/main) · [Comparison and limitations](docs/renderer.md)

## Install

From a working Gentoo terminal, run as your **regular desktop user** with Git, Python 3 and sudo or doas available.

~~~bash
git clone --branch dev/xrender-xft https://github.com/Dequanjae/gentoo-heritage.git
cd gentoo-heritage
bash install.sh
~~~

Choose **1** to install or update. Press Enter twice for core only with no browser, or select several groups together. For example, **2 4** adds applications and development tools. Review the package list before continuing.

| Goal | Menu choice |
| --- | --- |
| Preview packages offline or check Portage dependencies | 7 or 8 |
| Install additional packages without rebuilding | 2 |
| Rebuild and deploy after a Git update | 3 |
| Set file associations or register a tested login session | 4 or 5 |
| Install from a Gentoo chroot as root | 6 |
| Check installed tools or restore a desktop backup | 9 or 10 |
| Test the project or build without deploying | 11 or 12 |

## First login

From a free TTY, test the desktop before registering a login manager.

~~~bash
startx "$HOME/.local/bin/heritage-session"
~~~

**Super+D** opens the launcher, **Super+E** opens XFE and **Super+Enter** starts st. Save your work before using **Super+Shift+E** to end the session.

The installer leaves boot settings and display manager activation alone. Configure your graphics driver separately. Steam needs a repository that provides its launcher.

[Installation and recovery](docs/install.md) · [Desktop guide](docs/desktop.md) · [Tests](https://github.com/Dequanjae/gentoo-heritage/actions)
