<div align="center">

<img src="clevo-keyboard.svg" width="128" height="128" alt="Clevo Keyboard Backlight Icon" />

# Clevo Keyboard Backlight Control for Linux

**A fast, lightweight desktop app and Linux driver to control your laptop's keyboard backlight colors and brightness.**

[![Linux Kernel](https://img.shields.io/badge/Kernel-7.3%2B%20%7C%206.x-brightgreen.svg?logo=linux&logoColor=white)](https://kernel.org)
[![Ubuntu / Debian / Mint](https://img.shields.io/badge/Ubuntu%20%2F%20Debian%20%2F%20Mint-24.04%2B-orange.svg?logo=ubuntu&logoColor=white)](dist_packages/deb/)
[![Fedora / RHEL / openSUSE](https://img.shields.io/badge/Fedora%20%2F%20RHEL%20%2F%20openSUSE-40%2B-blue.svg?logo=fedora&logoColor=white)](dist_packages/rpm/)
[![Arch Linux](https://img.shields.io/badge/Arch%20Linux-PKGBUILD-1793d1.svg?logo=archlinux&logoColor=white)](dist_packages/arch/)
[![Native C + GTK4](https://img.shields.io/badge/App-C%20%2B%20GTK4%20(~51%20KB)-4a86cf.svg)](clevo-keyboard-gui.c)
[![License: GPL-3.0](https://img.shields.io/badge/License-GPL--3.0-blue.svg)](LICENSE)

[Download & Install](#-install) • [Features](#-highlights) • [Supported Laptops](#-will-it-work-on-my-laptop) • [Controls](#-keyboard-shortcuts--command-line) • [Uninstall](#-uninstall) • [Under the Hood](#-under-the-hood)

</div>

---

## What It Does

Many Linux laptops built on **Clevo** motherboards (including **Acer Aspire 7**, **TUXEDO**, **Sager**, **XMG**, and **NovaCustom**) lost working keyboard backlight controls on newer Linux kernels.

This project fixes that with two pieces working together:
1. **A modern Linux driver** that restores hardware backlight support and physical `Fn` keys on **Kernel 7.3+** (and 6.x).
2. **A tiny native control app (~51 KB)** written in **C** that opens instantly and lets you pick colors, adjust brightness, or turn the lights on and off—with a live keyboard preview.

---

## Preview

<p align="center">
  <img src="screenshot.png" alt="Clevo Keyboard Backlight Control running on Ubuntu with GNOME dock icon" width="820" />
</p>

---

## Highlights

- **Tiny & Instant**: Built in **pure C + GTK4**—no Python, no Electron, no heavy runtime. Opens in milliseconds and barely uses any memory.
- **Feels Native Everywhere**: Matches light and dark mode automatically across **GNOME (Ubuntu), KDE Plasma, Cinnamon (Linux Mint), XFCE, MATE, LXQt, Sway, and Hyprland**.
- **15 Built-in Colors + Brightness Slider**: Includes quick brightness presets (`Off`, `25%`, `50%`, `75%`, `100%`) and instant power toggle. Also supports white-only backlit keyboards.
- **Physical `Fn` Keys Stay in Sync**: Press your laptop's backlight keys anytime and the app updates live.
- **Safe by Design**: Only uses official factory lighting commands (static colors and brightness). No risky experimental firmware writes.
- **Clean Removal**: Uninstalling actually turns off the lights, unloads the driver, and cleans up every config file—nothing left behind.

---

## Will It Work on My Laptop?

This works on laptops using **Clevo** or **Uniwill** motherboards, including:
- **Acer Aspire 7** series (e.g., A715-79G Clevo base) — **✅ Tested & verified** *(built and tested daily on this laptop)*
- **Clevo** chassis (`NH50`, `NH55`, `NH58`, `NP50`, `PB50`, `PB51`, `PB71`, `PC50`, `PC70`, `PD50`, `PD70`, `X170`, etc.)
- **TUXEDO Computers** (Polaris, Stellaris, Aura, Pulse, InfinityBook)
- **Sager, Schenker XMG, & NovaCustom** laptops

---

## Install

### Option 1: Ready-to-Install Package (Easiest)

Download the files from [Releases](https://github.com/shrey457/Clevo-Keyboard-Linux/releases/latest) (or clone this repo) and run the command for your Linux distro:

| Your Linux Distro | Install Command |
|---|---|
| **Ubuntu / Debian / Pop!_OS / Linux Mint** | `sudo apt install ./dist_packages/deb/clevo-keyboard-1.1.0.deb` |
| **Fedora / RHEL / CentOS** | `sudo dnf install ./dist_packages/rpm/clevo-keyboard-1.1.0-1.x86_64.rpm` |
| **openSUSE** | `sudo zypper install ./dist_packages/rpm/clevo-keyboard-1.1.0-1.x86_64.rpm` |
| **Arch Linux / Manjaro** | `cd dist_packages/arch && makepkg -si` |
| **Any Linux (`x86_64` standalone app)** | `./dist_packages/standalone/clevo-keyboard-gui` |

> **Note:** On Ubuntu, double-clicking a `.deb` file shows a standard "Potentially unsafe" / "Unknown publisher" notice because it isn't from the Snap Store. That's normal for all local `.deb` packages—installing with `sudo apt install` above works cleanly.

### Option 2: Automatic Installer Script

```bash
git clone https://github.com/shrey457/Clevo-Keyboard-Linux.git
cd Clevo-Keyboard-Linux
sudo ./kb.sh
```

The installer detects your distro, installs the needed tools, builds the driver so it survives kernel updates (**DKMS**), sets up non-root permissions (so you never need `sudo` to change colors), and installs the app.

> **Tip:** Reboot once after the first install if your physical `Fn` backlight keys don't respond right away.

---

## Keyboard Shortcuts & Command Line

### Laptop `Fn` Hotkeys (Work Even Without Opening the App)

| Keys | What It Does |
|---|---|
| <kbd>Fn</kbd> + <kbd>/</kbd> | Switch to the next color |
| <kbd>Fn</kbd> + <kbd>*</kbd> | Turn backlight On / Off |
| <kbd>Fn</kbd> + <kbd>-</kbd> / <kbd>+</kbd> | Dim / brighten (20% steps) |

### Shortcuts Inside the App

| Keys | What It Does |
|---|---|
| <kbd>Space</kbd> or <kbd>0</kbd> | Turn backlight On / Off |
| <kbd>↑</kbd> / <kbd>→</kbd> / <kbd>+</kbd> / <kbd>=</kbd> | Brighter (~10%) |
| <kbd>↓</kbd> / <kbd>←</kbd> / <kbd>-</kbd> | Dimmer (~10%) |
| <kbd>C</kbd> | Next color |
| <kbd>Esc</kbd> or <kbd>Ctrl</kbd> + <kbd>Q</kbd> | Close window *(keeps your backlight on)* |

### Command Line (Optional — Great for Scripts & Shortcuts)

```bash
clevo-keyboard-gui --status               # Show current color, brightness, and driver status
clevo-keyboard-gui --color cyan           # Set a color by name
clevo-keyboard-gui --color "#ff6600"      # Or use any custom hex color
clevo-keyboard-gui --brightness 200       # Set brightness (0 to 255)
clevo-keyboard-gui --on                   # Turn on (add --brightness N if you want)
clevo-keyboard-gui --off                  # Turn off
```

**Available color names:** `blue`, `red`, `magenta`, `green`, `cyan`, `yellow`, `white`, `orange`, `skyblue`, `limegreen`, `pink`, `aquamint`, `ambergold`, `violet`, `crimson`.

---

## Uninstall

Want everything completely gone? Uninstalling turns off the keyboard LEDs, unloads all driver modules, and removes all config files, icons, and shortcuts:

```bash
# Ubuntu / Debian / Linux Mint
sudo apt remove --purge clevo-keyboard

# Fedora / openSUSE
sudo dnf remove clevo-keyboard

# Arch Linux / Manjaro
sudo pacman -R clevo-keyboard-dkms

# If installed with kb.sh
sudo ./kb.sh --uninstall
```

---

## Build from Source (For Developers)

```bash
# Ubuntu / Debian / Linux Mint / Pop!_OS
sudo apt install build-essential pkg-config libgtk-4-dev

# Fedora / RHEL / CentOS
sudo dnf install gcc make pkgconf-pkg-config gtk4-devel

# Arch Linux / Manjaro
sudo pacman -S gcc pkgconf gtk4

# openSUSE
sudo zypper in gcc make pkg-config gtk4-devel
```

```bash
make gui       # Build native GUI + CLI app (./clevo-keyboard-gui, ~51 KB stripped)
make gui-cli   # Build zero-GUI CLI-only tool (./clevo-keyboard-ctl, ~25 KB)
make all       # Build Linux kernel modules
make dist      # Rebuild .deb, .rpm, standalone binary, and sync Arch PKGBUILD
```

---

## Under the Hood

For anyone curious about the engineering side:

- **Kernel 7.3+ Driver Port (`src/clevo_acpi.c`, `src/clevo_keyboard.h`)**: Migrated off the removed `struct acpi_driver` / `module_acpi_driver()` API to a modern `platform_driver` with `.acpi_match_table` (`CLV0001:00`) and `acpi_dev_install_notify_handler()`, adding direct kernel-space brightness stepping and toggling (`clevo_keyboard_step_brightness` / `clevo_keyboard_toggle_brightness`).
- **Kernel Safety & Memory Fixes**: Resolved ACPI buffer leaks on `NULL` result paths (`clevo_acpi.c`, `clevo_wmi.c`), initialized `event_value` in `clevo_wmi_notify()` to prevent dispatching uninitialized stack data, and added a buffer-length bounds check (`> 0x0f`) plus leak fix in `clevo_leds.h`.
- **Single-File Pure C + GTK4 App (`clevo-keyboard-gui.c`)**:
  - Talks directly to Linux `sysfs` via POSIX `open`/`read`/`write`—CLI flags execute *before* initializing GTK or connecting to Wayland/X11.
  - Coalesces slider drag events (`30 ms` debounce), caches `kbd_backlight_mode` to skip redundant EC writes, and syncs hardware changes via `GFileMonitor` (with a fallback poll paused whenever the window isn't mapped).
  - Cross-DE dark/light detection via the FreeDesktop XDG Desktop Portal (`org.freedesktop.appearance` `color-scheme`) over D-Bus—no Libadwaita dependency required.
  - Proper reverse-DNS `io.github.shrey457.ClevoKeyboard` desktop ID + AppStream MetaInfo XML (passes `appstreamcli validate --pedantic`) for crisp Wayland/GNOME dock icons and clean software-center metadata.
- **Universal OEM Matching (`src/tuxedo_keyboard.c`)**: Defaults `force_load=1` so rebranded Clevo/Acer/Sager boards bind automatically without custom DMI table patches.

---

## License & Credits

- Licensed under the **GNU General Public License v3.0** ([LICENSE](LICENSE)).
- Kernel module base adapted from TUXEDO Computers GmbH [`tuxedo-keyboard`](https://github.com/tuxedocomputers/tuxedo-keyboard).
