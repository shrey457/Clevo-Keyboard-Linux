<div align="center">
  <img src="clevo-keyboard.svg" alt="Clevo Keyboard Backlight logo" width="128" />

  <h1>Clevo Keyboard Backlight</h1>

  <p>A patched Linux kernel driver and GTK4 app for controlling keyboard backlight colors and brightness on Clevo and Acer laptops. <em>(A standalone subset of <a href="https://github.com/shrey457/Acer-Control-Center">Acer Control Center</a>, which puts everything in one app.)</em></p>

  <p>
    <a href="https://github.com/shrey457/Clevo-Keyboard-Linux/releases/latest"><img src="https://img.shields.io/github/v/release/shrey457/Clevo-Keyboard-Linux?style=flat" alt="Latest release" /></a>
    <a href="https://github.com/shrey457/Clevo-Keyboard-Linux/releases"><img src="https://img.shields.io/github/downloads/shrey457/Clevo-Keyboard-Linux/total?style=flat" alt="Total downloads" /></a>
    <a href="https://github.com/shrey457/Clevo-Keyboard-Linux/stargazers"><img src="https://img.shields.io/github/stars/shrey457/Clevo-Keyboard-Linux?style=flat" alt="GitHub stars" /></a>
    <a href="https://github.com/shrey457/Clevo-Keyboard-Linux/commits"><img src="https://img.shields.io/github/last-commit/shrey457/Clevo-Keyboard-Linux?style=flat" alt="Last commit" /></a>
    <a href="LICENSE"><img src="https://img.shields.io/github/license/shrey457/Clevo-Keyboard-Linux?style=flat" alt="GPL-3.0 license" /></a>
  </p>

  <p>
    <img src="https://img.shields.io/badge/Linux-FCC624?style=flat&logo=linux&logoColor=black" alt="Linux" />
    <img src="https://img.shields.io/badge/C-A8B9CC?style=flat&logo=c&logoColor=black" alt="C" />
  </p>

  <p>
    <a href="#install">Install</a> &bull;
    <a href="#shortcuts">Shortcuts</a> &bull;
    <a href="#cli">CLI</a> &bull;
    <a href="#build-from-source">Build</a> &bull;
    <a href="https://github.com/shrey457/Clevo-Keyboard-Linux/releases/latest">Releases</a> &bull;
    <a href="https://github.com/shrey457/Clevo-Keyboard-Linux/issues">Report a Bug</a>
  </p>
</div>

<p align="center">
  <img src="screenshot.png" alt="Clevo Keyboard Backlight app running on Ubuntu" />
</p>

## Why I Made This

I dual-boot Windows 11 and Linux on my Acer Aspire 7 (`A715-79G`). On Windows the backlight just works out of the box, while newer Linux kernels broke keyboard backlight support on a lot of Clevo-based laptops. I patched up the `tuxedo-keyboard` DKMS driver so it works on Kernel 7.3+ and 6.x, then wrote a small C/GTK4 app so I could change colors, adjust brightness, or toggle the lights without digging into `sysfs` files manually.

If this brought your keyboard backlight back to life on Linux, please star the repo so other Acer and Clevo owners can find it.

> **Note:** This repo is basically a subset of my [Acer Control Center](https://github.com/shrey457/Acer-Control-Center) app. Acer Control Center has everything in one place (fan control, fan curves, keyboard backlighting, and battery charge limits). Only install this repo if you just want standalone keyboard backlight control, since both share the same kernel modules and shouldn't be installed at the same time.

## What It Does

* Live preview of your keyboard showing the current color and brightness.
* 15 built-in Clevo colors, brightness slider with presets (`Off`, `25%`, `50%`, `75%`, `100%`), and a power toggle. Also handles white-only backlights.
* Stays in sync with the physical `Fn` backlight keys.
* Closing the window leaves the backlight on.

It follows your system light or dark theme on GNOME, KDE, Cinnamon, XFCE, and Wayland compositors.

## Hardware

I built and tested this on my **Acer Aspire 7 (A715-79G)** running Ubuntu 26.10. Other Clevo and Uniwill laptops (TUXEDO, Sager, XMG, NovaCustom) with the same backlight interface should work as well, though I can't test every model myself.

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

On Ubuntu, double-clicking a local `.deb` triggers a warning about third-party packages. Installing with `sudo apt install` skips it.

### Automatic installer script

```bash
git clone [https://github.com/shrey457/Clevo-Keyboard-Linux.git](https://github.com/shrey457/Clevo-Keyboard-Linux.git)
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

I also wired up CLI flags so you can script it or toggle lights from a terminal:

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

## How I Built It

* I ported `src/clevo_acpi.c` and `src/clevo_keyboard.h` off the removed `acpi_driver` API to `platform_driver` with `.acpi_match_table` (`CLV0001:00`) and `acpi_dev_install_notify_handler()`, and added kernel-side brightness stepping and toggling.
* I fixed ACPI buffer leaks on `NULL` result paths (`clevo_acpi.c`, `clevo_wmi.c`), initialized `event_value` in `clevo_wmi_notify()`, and added a length bounds check in `clevo_leds.h`.
* `clevo-keyboard-gui.c` writes directly to `sysfs` via POSIX file descriptors, and CLI flags run before GTK initializes. Slider drags are debounced at 30 ms, `GFileMonitor` picks up `Fn` key changes, and I defaulted GTK4 to Cairo (`GSK_RENDERER=cairo`) so it doesn't spin up Vulkan or wake the dedicated GPU.
* I set `tuxedo_keyboard.c` to default to `force_load=1` so Acer, Clevo, and Sager boards bind without custom DMI patches.

## Support

If this saved you from digging through broken kernel modules or booting back into Windows, **drop a star on this repo**! If you test it on another Clevo, Uniwill, TUXEDO, Sager, XMG, or NovaCustom laptop (or run into a bug), open an issue in [Issues](https://github.com/shrey457/Clevo-Keyboard-Linux/issues).

## License & credits

* [GPL-3.0](LICENSE)
* Kernel driver base adapted from TUXEDO Computers' [`tuxedo-keyboard`](https://github.com/tuxedocomputers/tuxedo-keyboard).
