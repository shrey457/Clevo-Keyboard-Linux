# Clevo Keyboard Driver & GUI Packages (v1.1.0)

Pre-built native packages and binaries supporting Linux Kernel 7.3+ across **GNOME, KDE Plasma, Cinnamon, XFCE, MATE, LXQt, Sway, and Hyprland** (Wayland & X11).

## Available Packages

| Distribution / Target | Package | Install Command |
|---|---|---|
| **Ubuntu / Debian / Pop!_OS / Mint** | `dist_packages/deb/clevo-keyboard-1.1.0.deb` | `sudo apt install ./dist_packages/deb/clevo-keyboard-1.1.0.deb` |
| **Fedora / RHEL / CentOS** | `dist_packages/rpm/clevo-keyboard-1.1.0-1.x86_64.rpm` | `sudo dnf install ./dist_packages/rpm/clevo-keyboard-1.1.0-1.x86_64.rpm` |
| **openSUSE** | `dist_packages/rpm/clevo-keyboard-1.1.0-1.x86_64.rpm` | `sudo zypper install ./dist_packages/rpm/clevo-keyboard-1.1.0-1.x86_64.rpm` |
| **Arch Linux / Manjaro** | `dist_packages/arch/PKGBUILD` | `cd dist_packages/arch && makepkg -si` |
| **Universal Native Binary (`x86_64`)** | `dist_packages/standalone/clevo-keyboard-gui` | `./dist_packages/standalone/clevo-keyboard-gui` |

## Highlights
- **Pure C11 + GTK4 (~51 KB stripped binary)** — zero Python, zero PyQt6, zero Libadwaita.
- **Cross-DE Dark/Light Theme Support** — detects system color scheme via XDG Desktop Portal.
- **15 Authentic Clevo OEM Colors + `#RRGGBB` CLI Support** — strict Mode `0` static lighting & brightness control.
- **Clean Uninstallation** — turns off backlight LEDs, unloads all 5 kernel modules, removes DKMS entries/configs/udev rules, and refreshes icon/desktop caches.
- **Zero-GUI CLI Fast Path** — `--status`, `--color`, `--brightness`, `--on`, `--off` run directly via POSIX sysfs I/O without starting GTK.
