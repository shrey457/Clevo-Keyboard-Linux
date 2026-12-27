# Clevo Keyboard Backlight

Linux kernel driver and GTK4 desktop app for controlling keyboard backlight colors and brightness on Clevo and Acer laptops.

![Clevo Keyboard Backlight running on Ubuntu](screenshot.png)

## What it does

Newer Linux kernels broke keyboard backlight support on a lot of Clevo-based laptops. This repo ships a patched DKMS kernel driver (works on Kernel 7.3+ and 6.x) along with a C/GTK4 app to pick colors, set brightness, or toggle the lights.

- Live preview of the keyboard with current color and brightness.
- 15 built-in Clevo colors, brightness slider with presets (`Off`, `25%`, `50%`, `75%`, `100%`), and power toggle. Also handles white-only backlights.
- Stays in sync with the physical `Fn` backlight keys.
- Closing the window leaves the backlight on.

Follows your system light or dark theme on GNOME, KDE, Cinnamon, XFCE, and Wayland compositors.

## Hardware

Tested on an **Acer Aspire 7 (A715-79G)** running Ubuntu 26.10. Other Clevo and Uniwill laptops (TUXEDO, Sager, XMG, NovaCustom) with the same backlight interface should work as well.

## Install

Download a package from [Releases](https://github.com/shrey457/Clevo-Keyboard-Linux/releases/latest) (or clone the repo):

```bash
# Ubuntu / Debian / Mint
sudo apt install ./dist_packages/deb/clevo-keyboard-1.1.0.deb

# Fedora / RHEL / openSUSE
sudo dnf install ./dist_packages/rpm/clevo-keyboard-1.1.0-1.x86_64.rpm

# Arch / Manjaro
cd dist_packages/arch && makepkg -si

# Standalone binary (x86_64, no driver install)
./dist_packages/standalone/clevo-keyboard-gui
```

On Ubuntu, double-clicking a local `.deb` triggers a warning about third-party packages. Installing with `sudo apt install` avoids it.

### Automatic installer script

```bash
git clone https://github.com/shrey457/Clevo-Keyboard-Linux.git
cd Clevo-Keyboard-Linux
sudo ./kb.sh
```

This installs build dependencies, sets up DKMS so the driver survives kernel updates, adds udev rules so you don't need `sudo` to change colors, and installs the app. Reboot once after the first install if the `Fn` keys don't respond right away.

## Shortcuts

Laptop `Fn` keys (work even without the app open):

| Key | Action |
| :--- | :--- |
| `Fn` + `/` | Next color |
| `Fn` + `*` | Toggle backlight on/off |
| `Fn` + `-` / `+` | Dim / brighten (20% steps) |

Inside the app:

| Key | Action |
| :--- | :--- |
| `Space` or `0` | Toggle backlight on/off |
| `↑` / `→` / `+` / `=` | Brighter (~10%) |
| `↓` / `←` / `-` | Dimmer (~10%) |
| `C` | Next color |
| `Esc` or `Ctrl+Q` | Quit (leaves backlight on) |

## CLI

```bash
clevo-keyboard-gui --status
clevo-keyboard-gui --color cyan         # or "#ff6600"
clevo-keyboard-gui --brightness 200     # 0-255
clevo-keyboard-gui --on                 # optionally with --brightness N
clevo-keyboard-gui --off
```

Color names: `blue`, `red`, `magenta`, `green`, `cyan`, `yellow`, `white`, `orange`, `skyblue`, `limegreen`, `pink`, `aquamint`, `ambergold`, `violet`, `crimson`.

## Uninstall

Uninstalling turns off the keyboard LEDs, unloads the kernel modules, removes the DKMS entry, and cleans up configs and icons.

```bash
sudo apt purge clevo-keyboard          # Debian / Ubuntu / Mint
sudo dnf remove clevo-keyboard         # Fedora / openSUSE
sudo pacman -R clevo-keyboard-dkms     # Arch
sudo ./kb.sh --uninstall               # If installed with kb.sh
```

## Build from source

Install `gcc`, `make`, `pkg-config`, and GTK4 dev headers (`libgtk-4-dev` / `gtk4-devel` / `gtk4`), then:

```bash
make gui       # GUI + CLI (./clevo-keyboard-gui)
make gui-cli   # CLI only (./clevo-keyboard-ctl)
make all       # Kernel modules
make dist      # Rebuild .deb, .rpm, standalone binary, and sync Arch PKGBUILD
```

## Notes on how it works

- `src/clevo_acpi.c` and `src/clevo_keyboard.h` are ported off the removed `acpi_driver` API to `platform_driver` with `.acpi_match_table` (`CLV0001:00`) and `acpi_dev_install_notify_handler()`, adding kernel-side brightness stepping and toggling.
- Fixed ACPI buffer leaks on `NULL` result paths (`clevo_acpi.c`, `clevo_wmi.c`), initialized `event_value` in `clevo_wmi_notify()`, and added a length bounds check in `clevo_leds.h`.
- `clevo-keyboard-gui.c` writes directly to `sysfs` via POSIX file descriptors; CLI flags run before GTK initializes. Slider drags are debounced at 30 ms, `GFileMonitor` picks up `Fn` key changes, and GTK4 uses Cairo (`GSK_RENDERER=cairo`) by default so it doesn't spin up Vulkan or the dedicated GPU.
- `tuxedo_keyboard.c` defaults to `force_load=1` so Acer, Clevo, and Sager boards bind without custom DMI patches.

## License & credits

- [GPL-3.0](LICENSE)
- Kernel driver base adapted from TUXEDO Computers' [`tuxedo-keyboard`](https://github.com/tuxedocomputers/tuxedo-keyboard).
