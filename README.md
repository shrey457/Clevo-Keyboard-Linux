<div align="center">

<img src="clevo-keyboard.svg" width="128" height="128" alt="Clevo Keyboard Backlight Icon" />

# Clevo Keyboard Backlight Control for Linux

**Linux Kernel 7.3+ DKMS driver suite & ultra-lightweight native C11/GTK4 controller (~51 KB) for Clevo, Tuxedo, Acer, and Sager RGB backlit keyboards.**

[![Linux Kernel](https://img.shields.io/badge/Kernel-7.3%2B%20%7C%206.x-brightgreen.svg?logo=linux&logoColor=white)](https://kernel.org)
[![Ubuntu / Debian / Mint](https://img.shields.io/badge/Ubuntu%20%2F%20Debian%20%2F%20Mint-24.04%20%7C%2026.10-orange.svg?logo=ubuntu&logoColor=white)](dist_packages/deb/)
[![Fedora / RHEL / openSUSE](https://img.shields.io/badge/Fedora%20%2F%20RHEL%20%2F%20openSUSE-40%2B%20%7C%209%2B-blue.svg?logo=fedora&logoColor=white)](dist_packages/rpm/)
[![Arch Linux](https://img.shields.io/badge/Arch%20Linux-PKGBUILD-1793d1.svg?logo=archlinux&logoColor=white)](dist_packages/arch/)
[![Pure C11 + GTK4](https://img.shields.io/badge/GUI-C11%20%2B%20GTK4%20(~51%20KB)-4a86cf.svg)](clevo-keyboard-gui.c)
[![License: GPL-3.0](https://img.shields.io/badge/License-GPL--3.0-blue.svg)](LICENSE)

[Install](#-install) • [Features](#-features) • [Hardware Compatibility](#-hardware-compatibility) • [Shortcuts & CLI](#-shortcuts--cli) • [Build from Source](#-build-from-source) • [Uninstall](#-uninstall) • [Kernel 7.3+ Fix](#-technical-notes-kernel-73-fix)

</div>

---

## Why This Exists

Linux Kernel 6.2 deprecated and **Kernel 7.3+ removed** legacy ACPI driver interfaces (`struct acpi_driver` / `module_acpi_driver`), breaking older `tuxedo-keyboard` / `clevo-keyboard` drivers on Ubuntu 26.10+, Fedora 41+, and Arch Linux.

This repo pairs a **modern Kernel 7.3+ `platform_driver` port** with a **single-file pure C11 + GTK4 app** that compiles down to a **~51 KB stripped binary**—no Python, no PyQt6, no Libadwaita, no Electron.

---

## Features

- **Tiny & Fast Native C11 + GTK4 App**: Instant startup, minimal RAM footprint, single source file ([`clevo-keyboard-gui.c`](clevo-keyboard-gui.c)).
- **Works Across Desktop Environments**: Runs natively on **GNOME, KDE Plasma, Cinnamon, XFCE, MATE, LXQt, Sway, and Hyprland** (Wayland & X11). Auto-detects dark/light mode via the XDG Desktop Portal.
- **Real-Time Hardware Sync**: Event-driven `GFileMonitor` watches `sysfs` for physical `Fn`-key changes (with a `1000 ms` fallback poll paused when hidden/minimized).
- **Smooth & Safe Hardware Control**:
  - `30 ms` slider write coalescing (avoids flooding ACPI/EC while dragging).
  - Cached `kbd_backlight_mode` check (skips redundant Mode `0` writes).
  - Strict OEM Mode `0` static lighting only (no experimental EC writes or unsupported effects).
  - Supports both RGB (`rgb:kbd_backlight*`) and white-only (`white:kbd_backlight`) keyboards with rounded scaling.
- **Zero-GUI CLI Fast Path**: `--status`, `--color`, `--brightness`, `--on`, and `--off` run pure POSIX file I/O *before* initializing GTK. Optional `-DCLI_ONLY` build (`~25 KB`).
- **Native Wayland Dock Icon**: Proper reverse-DNS `io.github.shrey457.ClevoKeyboard` desktop entry + icon caching, using a crisp Adwaita-inspired RGB keyboard icon ([`clevo-keyboard.svg`](clevo-keyboard.svg)).

---

## Install

### Option 1: Pre-built Package (Fastest)

| Distribution | Command |
|---|---|
| **Ubuntu / Debian / Pop!_OS / Mint** | `sudo apt install ./dist_packages/deb/clevo-keyboard-1.1.0.deb` |
| **Fedora / RHEL / CentOS** | `sudo dnf install ./dist_packages/rpm/clevo-keyboard-1.1.0-1.x86_64.rpm` |
| **openSUSE** | `sudo zypper install ./dist_packages/rpm/clevo-keyboard-1.1.0-1.x86_64.rpm` |
| **Arch Linux / Manjaro** | `cd dist_packages/arch && makepkg -si` |
| **Standalone binary (`x86_64`)** | `./dist_packages/standalone/clevo-keyboard-gui` |

### Option 2: Automated Installer Script

```bash
git clone https://github.com/shrey457/Clevo-Keyboard-Linux.git
cd Clevo-Keyboard-Linux
sudo ./kb.sh
```

> [!TIP]
> After first install, reboot once if your firmware hasn't bound the new ACPI handler yet. Non-root access is configured automatically via [`99-clevo-backlight.rules`](99-clevo-backlight.rules).

---

## Hardware Compatibility

- **Acer Aspire 7 Series** (e.g., A715-79G Clevo base)
- **Clevo Chassis** (NH50, NH55, NH58, NP50, PB50, PB51, PB71, PC50, PC70, PD50, PD70, X170, etc.)
- **TUXEDO Computers** (Polaris, Stellaris, Aura, Pulse, InfinityBook)
- **Sager, Schenker XMG, & NovaCustom** laptops using Clevo/Uniwill motherboards

---

## Shortcuts & CLI

### Physical Laptop Hotkeys (Handled in Kernel)

| Hotkey | Action |
|---|---|
| <kbd>Fn</kbd> + <kbd>/</kbd> | Cycle through the 15 standard OEM colors |
| <kbd>Fn</kbd> + <kbd>*</kbd> | Toggle backlight On / Off (restores previous brightness) |
| <kbd>Fn</kbd> + <kbd>-</kbd> / <kbd>+</kbd> | Step brightness down / up (20% steps) |

### In-App Keyboard Shortcuts

| Shortcut | Action |
|---|---|
| <kbd>Space</kbd> or <kbd>0</kbd> | Toggle backlight On / Off |
| <kbd>↑</kbd> / <kbd>→</kbd> / <kbd>+</kbd> / <kbd>=</kbd> | Increase brightness (+26, ~10%) |
| <kbd>↓</kbd> / <kbd>←</kbd> / <kbd>-</kbd> | Decrease brightness (-26, ~10%) |
| <kbd>C</kbd> | Cycle to next color |
| <kbd>Esc</kbd> or <kbd>Ctrl</kbd> + <kbd>Q</kbd> | Close window (leaves backlight as-is) |

### Command Line Interface

```bash
clevo-keyboard-gui --status               # Check driver, device, brightness, color
clevo-keyboard-gui --color cyan           # Named OEM color
clevo-keyboard-gui --color "#ff6600"      # Custom #RRGGBB hex
clevo-keyboard-gui --brightness 200       # Clamped to 0..255
clevo-keyboard-gui --on                   # Turn on (optional --brightness N)
clevo-keyboard-gui --off                  # Turn off
```

Available color names: `blue`, `red`, `magenta`, `green`, `cyan`, `yellow`, `white`, `orange`, `skyblue`, `limegreen`, `pink`, `aquamint`, `ambergold`, `violet`, `crimson`.

---

## Build from Source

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
make gui       # Build GUI + CLI binary (./clevo-keyboard-gui)
make gui-cli   # Build zero-GUI CLI-only binary (./clevo-keyboard-ctl)
make all       # Build Linux kernel modules
make dist      # Rebuild .deb, .rpm, standalone binary, and sync Arch files
```

---

## Uninstall

Uninstalling cleanly shuts off the backlight LEDs, unloads all 5 kernel modules (`tuxedo_io`, `uniwill_wmi`, `clevo_wmi`, `clevo_acpi`, `tuxedo_keyboard`), removes DKMS registrations, deletes autoload/modprobe/udev/desktop files, and refreshes system caches:

```bash
# Ubuntu / Debian / Mint
sudo apt remove --purge clevo-keyboard

# Fedora / openSUSE
sudo dnf remove clevo-keyboard

# Arch Linux
sudo pacman -R clevo-keyboard-dkms

# If installed via kb.sh
sudo ./kb.sh --uninstall
```

---

## Technical Notes (Kernel 7.3+ Fix)

1. **Platform Driver Migration ([`src/clevo_acpi.c`](src/clevo_acpi.c))**: Migrated from removed `struct acpi_driver` to `platform_driver` with `.acpi_match_table` (`CLV0001:00`) and `acpi_dev_install_notify_handler()`.
2. **Direct Hotkey Stepping ([`src/clevo_keyboard.h`](src/clevo_keyboard.h))**: Added `clevo_keyboard_step_brightness()` and `clevo_keyboard_toggle_brightness()` directly in the kernel event dispatcher.
3. **Memory & Safety Fixes**:
   - Freed unused ACPI return buffers when `result == NULL` in `clevo_acpi.c` and `clevo_wmi.c`.
   - Initialized `event_value = 0` in `clevo_wmi_notify()` to avoid dispatching uninitialized stack data.
   - Added `result->buffer.length > 0x0f` bounds check and fixed an ACPI buffer leak in `clevo_leds.h`.
4. **Universal DMI Override ([`src/tuxedo_keyboard.c`](src/tuxedo_keyboard.c))**: Enabled `force_load=1` by default for OEM Clevo/Acer/Sager boards.

---

## License & Credits

- Licensed under the **GNU General Public License v3.0** ([LICENSE](LICENSE)).
- Kernel module base adapted from TUXEDO Computers GmbH [`tuxedo-keyboard`](https://github.com/tuxedocomputers/tuxedo-keyboard).
