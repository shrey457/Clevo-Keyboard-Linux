#!/usr/bin/env bash
# ==============================================================================
# Clevo Keyboard Backlight Installer & Driver Manager
# Compatible with Linux Kernel 7.3+ (Ubuntu 26.10, Fedora, Arch, openSUSE)
# ==============================================================================

set -e

if [ "$EUID" -ne 0 ]; then
  echo "[-] This script requires root privileges. Please run with: sudo $0 $@"
  exit 1
fi

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PACKAGE_NAME="$(sed -n 's/^PACKAGE_NAME=["'\'']\?\([^"'\''\n]*\)["'\'']\?/\1/p' "$SCRIPT_DIR/dkms.conf" 2>/dev/null || echo "clevo-keyboard")"
PACKAGE_VER="$(sed -n 's/^PACKAGE_VERSION=["'\'']\?\([^"'\''\n]*\)["'\'']\?/\1/p' "$SCRIPT_DIR/dkms.conf" 2>/dev/null || echo "1.1.0")"
DKMS_DEST="/usr/src/${PACKAGE_NAME}-${PACKAGE_VER}"

# ── Uninstall Option ────────────────────────────────────────────────────────
if [ "$1" == "--uninstall" ] || [ "$1" == "-u" ]; then
  echo "[*] Uninstalling Clevo / Tuxedo keyboard drivers..."
  
  # Close running GUI app if open
  pkill -x clevo-keyboard-gui >/dev/null 2>&1 || true

  # Turn off keyboard backlight LEDs before unloading drivers
  for f in /sys/class/leds/*kbd_backlight*/brightness; do
    [ -w "$f" ] && echo 0 > "$f" 2>/dev/null || true
  done

  # Unload kernel modules in reverse dependency order
  modprobe -r tuxedo_io uniwill_wmi clevo_wmi clevo_acpi tuxedo_keyboard 2>/dev/null || true
  for m in tuxedo_io uniwill_wmi clevo_wmi clevo_acpi tuxedo_keyboard; do
    rmmod "$m" 2>/dev/null || true
  done

  # Remove DKMS module (both current and legacy) and any stray installed .ko files
  dkms remove -m "$PACKAGE_NAME" -v "$PACKAGE_VER" --all 2>/dev/null || true
  if command -v dkms >/dev/null 2>&1 && dkms status -m tuxedo-keyboard 2>/dev/null | grep -q .; then
    for kv in $(dkms status -m tuxedo-keyboard 2>/dev/null | awk -F'[,/ ]+' '{print $2}' | sort -u); do
      [ -n "$kv" ] && dkms remove -m tuxedo-keyboard -v "$kv" --all 2>/dev/null || true
    done
  fi
  for m in tuxedo_io uniwill_wmi clevo_wmi clevo_acpi tuxedo_keyboard; do
    rm -f /lib/modules/*/updates/dkms/"${m}".ko* /lib/modules/*/extra/"${m}".ko* 2>/dev/null || true
  done
  depmod -a 2>/dev/null || true
  rm -rf "$DKMS_DEST" "/var/lib/dkms/$PACKAGE_NAME" /usr/src/tuxedo-keyboard-*

  # Remove system configurations
  rm -f /etc/modules-load.d/tuxedo.conf
  rm -f /etc/modprobe.d/tuxedo_keyboard.conf
  rm -f /etc/udev/rules.d/99-clevo-backlight.rules
  rm -f /lib/udev/rules.d/99-clevo-backlight.rules

  # Remove GUI files, icons, and both current & legacy desktop entries
  rm -f /usr/local/bin/clevo-keyboard-gui
  rm -f /usr/bin/clevo-keyboard-gui
  rm -f /usr/share/applications/clevo-keyboard-gui.desktop
  rm -f /usr/share/applications/io.github.shrey457.ClevoKeyboard.desktop
  rm -f /usr/share/metainfo/io.github.shrey457.ClevoKeyboard.metainfo.xml
  rm -f /usr/share/icons/hicolor/scalable/apps/clevo-keyboard.svg
  rm -f /usr/share/icons/hicolor/scalable/apps/io.github.shrey457.ClevoKeyboard.svg
  rm -f /usr/share/icons/hicolor/scalable/status/clevo-keyboard-tray-symbolic.svg
  gtk-update-icon-cache -q -t -f /usr/share/icons/hicolor 2>/dev/null || true
  update-desktop-database -q /usr/share/applications 2>/dev/null || true

  udevadm control --reload-rules 2>/dev/null || true
  udevadm trigger 2>/dev/null || true
  echo "[+] Uninstallation complete (driver unloaded, configs removed)."
  exit 0
fi

# ── Dependency Installation ────────────────────────────────────────────────
install_packages() {
  echo "[*] Detecting Linux distribution and installing dependencies..."
  if [ -f /etc/arch-release ]; then
    echo "    Detected: Arch Linux / Manjaro"
    pacman -Sy --noconfirm git dkms base-devel linux-headers gtk4 pkgconf
  elif [ -f /etc/debian_version ]; then
    echo "    Detected: Debian / Ubuntu / Linux Mint / Pop!_OS"
    apt update && apt install -y git dkms build-essential linux-headers-$(uname -r) pkg-config libgtk-4-dev
  elif [ -f /etc/redhat-release ]; then
    echo "    Detected: Fedora / RHEL / CentOS"
    dnf -y install git dkms kernel-headers kernel-devel gcc make pkgconf-pkg-config gtk4-devel
  elif [ -f /etc/os-release ] && grep -qi "suse" /etc/os-release; then
    echo "    Detected: openSUSE"
    zypper in -y git dkms kernel-headers kernel-devel gcc make pkg-config gtk4-devel
  else
    echo "[!] Unrecognized distribution. Ensure gcc, make, pkg-config, dkms, kernel headers, and gtk4 dev headers are installed."
  fi
}

echo "=================================================================="
echo "  Clevo Keyboard Backlight & Kernel 7.3+ Driver Installer"
echo "=================================================================="

# 1. Install required packages
install_packages

# 2. Prepare Source Directory
if [ ! -f "$SCRIPT_DIR/Makefile" ] || [ ! -d "$SCRIPT_DIR/src" ]; then
  echo "[-] Error: Installer must be run from within the clevo-keyboard directory."
  exit 1
fi

echo "[*] Cleaning any stale build artifacts..."
make -C "$SCRIPT_DIR" clean >/dev/null 2>&1 || true

# 3. Clean any existing DKMS registrations
echo "[*] Registering driver with DKMS for kernel auto-updates..."
dkms remove -m "$PACKAGE_NAME" -v "$PACKAGE_VER" --all 2>/dev/null || true
dkms remove -m tuxedo-keyboard -v 3.2.10 --all 2>/dev/null || true
rm -rf "$DKMS_DEST" /usr/src/tuxedo-keyboard-3.2.10

# 4. Copy current patched source tree to /usr/src
mkdir -p "$DKMS_DEST"
cp -rf "$SCRIPT_DIR"/Makefile "$SCRIPT_DIR"/dkms.conf "$SCRIPT_DIR"/src "$DKMS_DEST"/

# 5. Build and install DKMS module
echo "[*] Compiling module against kernel $(uname -r)..."
dkms add -m "$PACKAGE_NAME" -v "$PACKAGE_VER"
dkms build -m "$PACKAGE_NAME" -v "$PACKAGE_VER"
dkms install -m "$PACKAGE_NAME" -v "$PACKAGE_VER" --force

# 6. Configure Autoloading on boot
echo "[*] Configuring module autoloading in /etc/modules-load.d/tuxedo.conf..."
mkdir -p /etc/modules-load.d
cat << 'EOF' > /etc/modules-load.d/tuxedo.conf
clevo_acpi
clevo_wmi
tuxedo_keyboard
tuxedo_io
uniwill_wmi
EOF

# 7. Configure Modprobe options (force_load=1 for non-Tuxedo Clevo/Acer/OEM laptops)
echo "[*] Setting default modprobe options in /etc/modprobe.d/tuxedo_keyboard.conf..."
mkdir -p /etc/modprobe.d
cat << 'EOF' > /etc/modprobe.d/tuxedo_keyboard.conf
options tuxedo_keyboard force_load=1
EOF

# 8. Configure Udev rules (allows users to adjust lighting without sudo)
echo "[*] Setting up udev rules for non-root backlight access..."
mkdir -p /etc/udev/rules.d
if [ -f "$SCRIPT_DIR/99-clevo-backlight.rules" ]; then
  cp -f "$SCRIPT_DIR/99-clevo-backlight.rules" /etc/udev/rules.d/99-clevo-backlight.rules
else
  cat << 'EOF' > /etc/udev/rules.d/99-clevo-backlight.rules
# Clevo / Tuxedo keyboard backlight SysFS permissions for desktop users
SUBSYSTEM=="leds", KERNEL=="*kbd_backlight*", ACTION=="add", RUN+="/bin/sh -c 'chmod 0666 /sys%p/brightness /sys%p/multi_intensity 2>/dev/null || true'"
SUBSYSTEM=="platform", DRIVERS=="clevo_keyboard|tuxedo_keyboard", ACTION=="add", RUN+="/bin/sh -c 'chmod 0666 /sys%p/kbd_backlight_mode 2>/dev/null || true'"
EOF
fi
udevadm control --reload-rules 2>/dev/null || true
udevadm trigger 2>/dev/null || true

# 9. Build & Install Native C/GTK4 Application and Desktop Launcher
echo "[*] Installing Clevo Keyboard Control (native C/GTK4)..."
if [ -f "$SCRIPT_DIR/clevo-keyboard-gui.c" ] && command -v gcc >/dev/null 2>&1 && pkg-config --exists gtk4 2>/dev/null; then
  echo "    Compiling native C11/GTK4 binary..."
  make -C "$SCRIPT_DIR" gui
  strip "$SCRIPT_DIR/clevo-keyboard-gui" 2>/dev/null || true
  cp -f "$SCRIPT_DIR/clevo-keyboard-gui" /usr/local/bin/clevo-keyboard-gui
  chmod 755 /usr/local/bin/clevo-keyboard-gui
elif [ -f "$SCRIPT_DIR/clevo-keyboard-gui" ] && [ -x "$SCRIPT_DIR/clevo-keyboard-gui" ]; then
  cp -f "$SCRIPT_DIR/clevo-keyboard-gui" /usr/local/bin/clevo-keyboard-gui
  chmod 755 /usr/local/bin/clevo-keyboard-gui
elif [ -f "$SCRIPT_DIR/clevo-keyboard-gui.c" ] && command -v gcc >/dev/null 2>&1; then
  echo "[!] GTK4 dev headers not found; compiling CLI-only native binary..."
  make -C "$SCRIPT_DIR" gui-cli
  cp -f "$SCRIPT_DIR/clevo-keyboard-ctl" /usr/local/bin/clevo-keyboard-gui
  chmod 755 /usr/local/bin/clevo-keyboard-gui
else
  echo "[-] Error: gcc and gtk4 development headers are required to build clevo-keyboard-gui."
  exit 1
fi

if [ -f "$SCRIPT_DIR/clevo-keyboard.svg" ]; then
  mkdir -p /usr/share/icons/hicolor/scalable/apps
  cp -f "$SCRIPT_DIR/clevo-keyboard.svg" /usr/share/icons/hicolor/scalable/apps/io.github.shrey457.ClevoKeyboard.svg
  chmod 644 /usr/share/icons/hicolor/scalable/apps/io.github.shrey457.ClevoKeyboard.svg
  ln -sf io.github.shrey457.ClevoKeyboard.svg /usr/share/icons/hicolor/scalable/apps/clevo-keyboard.svg
fi

if [ -f "$SCRIPT_DIR/clevo-keyboard-tray-symbolic.svg" ]; then
  mkdir -p /usr/share/icons/hicolor/scalable/status
  cp -f "$SCRIPT_DIR/clevo-keyboard-tray-symbolic.svg" /usr/share/icons/hicolor/scalable/status/clevo-keyboard-tray-symbolic.svg
  chmod 644 /usr/share/icons/hicolor/scalable/status/clevo-keyboard-tray-symbolic.svg
fi
gtk-update-icon-cache -q -t -f /usr/share/icons/hicolor 2>/dev/null || true

mkdir -p /usr/share/applications
rm -f /usr/share/applications/clevo-keyboard-gui.desktop
if [ -f "$SCRIPT_DIR/io.github.shrey457.ClevoKeyboard.desktop" ]; then
  cp -f "$SCRIPT_DIR/io.github.shrey457.ClevoKeyboard.desktop" /usr/share/applications/io.github.shrey457.ClevoKeyboard.desktop
  sed -i 's|^Exec=clevo-keyboard-gui$|Exec=/usr/local/bin/clevo-keyboard-gui|' /usr/share/applications/io.github.shrey457.ClevoKeyboard.desktop
else
  cat << 'EOF' > /usr/share/applications/io.github.shrey457.ClevoKeyboard.desktop
[Desktop Entry]
Name=Clevo Keyboard Backlight
GenericName=Keyboard Lighting Control
Comment=Configure RGB keyboard lighting, colors, and brightness
Exec=/usr/local/bin/clevo-keyboard-gui
Icon=io.github.shrey457.ClevoKeyboard
Terminal=false
Type=Application
Categories=Settings;HardwareSettings;Utility;
Keywords=clevo;tuxedo;keyboard;backlight;rgb;lighting;
StartupNotify=true
StartupWMClass=io.github.shrey457.ClevoKeyboard
EOF
fi
chmod 644 /usr/share/applications/io.github.shrey457.ClevoKeyboard.desktop
if [ -f "$SCRIPT_DIR/io.github.shrey457.ClevoKeyboard.metainfo.xml" ]; then
  mkdir -p /usr/share/metainfo
  cp -f "$SCRIPT_DIR/io.github.shrey457.ClevoKeyboard.metainfo.xml" /usr/share/metainfo/io.github.shrey457.ClevoKeyboard.metainfo.xml
  chmod 644 /usr/share/metainfo/io.github.shrey457.ClevoKeyboard.metainfo.xml
fi
update-desktop-database -q /usr/share/applications 2>/dev/null || true

# 10. Load kernel modules into running system
echo "[*] Loading kernel modules..."
modprobe -r clevo_acpi clevo_wmi tuxedo_io uniwill_wmi 2>/dev/null || true
modprobe -r tuxedo_keyboard 2>/dev/null || true
modprobe tuxedo_keyboard force_load=1 2>/dev/null || true
modprobe clevo_acpi 2>/dev/null || true
modprobe clevo_wmi 2>/dev/null || true
modprobe tuxedo_io 2>/dev/null || true
modprobe uniwill_wmi 2>/dev/null || true

# Apply permissions on active sysfs nodes immediately (directories need +x to be searchable)
chmod -R a+rX /sys/devices/platform/tuxedo_keyboard* 2>/dev/null || true
chmod a+rw /sys/class/leds/*kbd_backlight*/* 2>/dev/null || true
chmod a+rw /sys/devices/platform/tuxedo_keyboard*/kbd_backlight_mode 2>/dev/null || true
chmod a+rw /sys/devices/platform/clevo_keyboard*/kbd_backlight_mode 2>/dev/null || true

echo "=================================================================="
echo "  [+] Installation Successful!"
echo "  - Drivers installed via DKMS for Linux Kernel $(uname -r)"
echo "  - Launch the GUI anytime from your Application Menu or:"
echo "      clevo-keyboard-gui"
echo "  - CLI commands:"
echo "      clevo-keyboard-gui --color cyan"
echo "      clevo-keyboard-gui --brightness 150"
echo "      clevo-keyboard-gui --off"
echo "      clevo-keyboard-gui --on"
echo "=================================================================="
exit 0
