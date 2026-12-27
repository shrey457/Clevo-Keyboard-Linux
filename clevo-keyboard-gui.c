/*
 * Clevo Keyboard Backlight Control (Native C / GTK4 Edition)
 * Fast, lightweight controller for Clevo, Acer, Tuxedo, and OEM laptops on Linux.
 * Works across GNOME, KDE Plasma, Cinnamon, XFCE, MATE, LXQt, Sway, and Hyprland
 * (both Wayland and X11) with zero Python and zero Libadwaita dependency.
 *
 * Build GUI + CLI:
 *   gcc -O2 -Wall -Wextra -std=c11 clevo-keyboard-gui.c -o clevo-keyboard-gui \
 *       $(pkg-config --cflags --libs gtk4) -lm
 *
 * Build CLI-only (zero GUI dependencies):
 *   gcc -O2 -Wall -Wextra -std=c11 -DCLI_ONLY clevo-keyboard-gui.c -o clevo-keyboard-ctl
 *
 * License: GPL-3.0-or-later
 */

#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define APP_ID      "io.github.shrey457.ClevoKeyboard"
#define APP_VERSION "1.1.0"
#define MAX_ZONES   8
#define PATH_CAP    512

typedef struct {
    const char *hex;
    const char *slug;
    const char *name;
    uint8_t r, g, b;
} ClevoColor;

static const ClevoColor CLEVO_COLORS[15] = {
    { "#0000ff", "blue",      "Blue",       0x00, 0x00, 0xff },
    { "#ff0000", "red",       "Red",        0xff, 0x00, 0x00 },
    { "#ff00ff", "magenta",   "Magenta",    0xff, 0x00, 0xff },
    { "#00ff00", "green",     "Green",      0x00, 0xff, 0x00 },
    { "#00ffff", "cyan",      "Cyan",       0x00, 0xff, 0xff },
    { "#ffff00", "yellow",    "Yellow",     0xff, 0xff, 0x00 },
    { "#ffffff", "white",     "White",      0xff, 0xff, 0xff },
    { "#ffa500", "orange",    "Orange",     0xff, 0xa5, 0x00 },
    { "#0080ff", "skyblue",   "Sky Blue",   0x00, 0x80, 0xff },
    { "#80ff00", "limegreen", "Lime Green", 0x80, 0xff, 0x00 },
    { "#ff1493", "pink",      "Pink",       0xff, 0x14, 0x93 },
    { "#00ff80", "aquamint",  "Aqua Mint",  0x00, 0xff, 0x80 },
    { "#ffd700", "ambergold", "Amber Gold", 0xff, 0xd7, 0x00 },
    { "#8000ff", "violet",    "Violet",     0x80, 0x00, 0xff },
    { "#dc143c", "crimson",   "Crimson",    0xdc, 0x14, 0x3c },
};

/* ─── Safe POSIX SysFS Backend ────────────────────────────────────────────── */

typedef struct {
    char rgb_zones[MAX_ZONES][PATH_CAP];
    size_t rgb_count;
    char white_zone[PATH_CAP];
    int white_max_brightness;
    char mode_file[PATH_CAP];
    bool has_white;
    bool has_mode;
    bool mode_is_static;
    int last_err;
} SysfsBackend;

static bool read_text_file(const char *path, char *buf, size_t cap) {
    if (!path || !path[0] || cap < 2)
        return false;

    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return false;

    ssize_t n = read(fd, buf, cap - 1);
    close(fd);
    if (n <= 0)
        return false;

    buf[n] = '\0';
    while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r' ||
                     buf[n - 1] == ' '  || buf[n - 1] == '\t'))
        buf[--n] = '\0';
    return true;
}

static bool write_text_file(const char *path, const char *text, int *out_errno) {
    if (!path || !path[0]) {
        if (out_errno) *out_errno = ENOENT;
        return false;
    }

    int fd = open(path, O_WRONLY | O_CLOEXEC);
    if (fd < 0) {
        if (out_errno) *out_errno = errno;
        return false;
    }

    size_t len = strlen(text);
    size_t off = 0;
    while (off < len) {
        ssize_t w = write(fd, text + off, len - off);
        if (w < 0) {
            if (errno == EINTR)
                continue;
            int e = errno;
            close(fd);
            if (out_errno) *out_errno = e;
            return false;
        }
        off += (size_t)w;
    }

    if (close(fd) < 0) {
        if (out_errno) *out_errno = errno;
        return false;
    }
    if (out_errno) *out_errno = 0;
    return true;
}

static bool parse_uint_str(const char *s, int *out) {
    if (!s || !s[0])
        return false;
    char *end = NULL;
    errno = 0;
    long v = strtol(s, &end, 10);
    if (errno != 0 || end == s || *end != '\0' || v < 0 || v > 65535)
        return false;
    *out = (int)v;
    return true;
}

static int clamp_u8(int v) {
    if (v < 0) return 0;
    if (v > 255) return 255;
    return v;
}

static void backend_refresh(SysfsBackend *b) {
    memset(b, 0, sizeof(*b));
    b->white_max_brightness = 2;

    glob_t g;
    if (glob("/sys/class/leds/rgb:kbd_backlight*", 0, NULL, &g) == 0) {
        for (size_t i = 0; i < g.gl_pathc && b->rgb_count < MAX_ZONES; i++) {
            int written = snprintf(b->rgb_zones[b->rgb_count], PATH_CAP, "%s", g.gl_pathv[i]);
            if (written > 0 && written < PATH_CAP)
                b->rgb_count++;
        }
        globfree(&g);
    }

    const char *white_path = "/sys/class/leds/white:kbd_backlight";
    if (access(white_path, F_OK) == 0) {
        snprintf(b->white_zone, PATH_CAP, "%s", white_path);
        b->has_white = true;

        char max_path[PATH_CAP];
        char buf[32];
        int n = snprintf(max_path, sizeof(max_path), "%s/max_brightness", b->white_zone);
        if (n > 0 && (size_t)n < sizeof(max_path) && read_text_file(max_path, buf, sizeof(buf))) {
            int max_v = 0;
            if (parse_uint_str(buf, &max_v) && max_v > 0)
                b->white_max_brightness = max_v;
        }
    }

    static const char *const mode_patterns[] = {
        "/sys/devices/platform/tuxedo_keyboard*/kbd_backlight_mode",
        "/sys/devices/platform/clevo_keyboard*/kbd_backlight_mode",
        "/sys/devices/platform/*/kbd_backlight_mode",
    };

    for (size_t p = 0; p < sizeof(mode_patterns) / sizeof(mode_patterns[0]) && !b->has_mode; p++) {
        if (glob(mode_patterns[p], 0, NULL, &g) == 0) {
            if (g.gl_pathc > 0) {
                int w = snprintf(b->mode_file, PATH_CAP, "%s", g.gl_pathv[0]);
                if (w > 0 && w < PATH_CAP)
                    b->has_mode = true;
            }
            globfree(&g);
        }
    }

    if (b->has_mode) {
        char buf[32];
        int mode = -1;
        if (read_text_file(b->mode_file, buf, sizeof(buf)) && parse_uint_str(buf, &mode))
            b->mode_is_static = (mode == 0);
    }
}

static bool backend_has_device(const SysfsBackend *b) {
    return b->rgb_count > 0 || b->has_white;
}

static bool backend_is_module_loaded(void) {
    FILE *f = fopen("/proc/modules", "re");
    if (!f)
        return false;

    char line[256];
    bool loaded = false;
    while (fgets(line, sizeof(line), f)) {
        if (strncmp(line, "tuxedo_keyboard ", 16) == 0 ||
            strncmp(line, "clevo_acpi ", 11) == 0 ||
            strncmp(line, "clevo_wmi ", 10) == 0) {
            loaded = true;
            break;
        }
    }
    fclose(f);
    return loaded;
}

static bool backend_get_brightness(const SysfsBackend *b, int *out_val) {
    char path[PATH_CAP];
    char buf[32];

    if (b->rgb_count > 0) {
        int n = snprintf(path, sizeof(path), "%s/brightness", b->rgb_zones[0]);
        if (n > 0 && (size_t)n < sizeof(path) && read_text_file(path, buf, sizeof(buf))) {
            int v = 0;
            if (parse_uint_str(buf, &v)) {
                *out_val = clamp_u8(v);
                return true;
            }
        }
    } else if (b->has_white) {
        int n = snprintf(path, sizeof(path), "%s/brightness", b->white_zone);
        if (n > 0 && (size_t)n < sizeof(path) && read_text_file(path, buf, sizeof(buf))) {
            int v = 0;
            if (parse_uint_str(buf, &v)) {
                int scaled = (v * 255 + b->white_max_brightness / 2) / b->white_max_brightness;
                *out_val = clamp_u8(scaled);
                return true;
            }
        }
    }

    *out_val = 255;
    return false;
}

static bool backend_set_brightness(SysfsBackend *b, int value) {
    value = clamp_u8(value);
    char val_str[16];
    snprintf(val_str, sizeof(val_str), "%d", value);

    bool ok = backend_has_device(b);
    b->last_err = ok ? 0 : ENODEV;

    for (size_t i = 0; i < b->rgb_count; i++) {
        char path[PATH_CAP];
        int n = snprintf(path, sizeof(path), "%s/brightness", b->rgb_zones[i]);
        if (n <= 0 || (size_t)n >= sizeof(path)) {
            ok = false;
            continue;
        }
        int err = 0;
        if (!write_text_file(path, val_str, &err)) {
            ok = false;
            b->last_err = err;
        }
    }

    if (b->has_white) {
        int mapped = (value * b->white_max_brightness + 127) / 255;
        char w_str[16];
        char path[PATH_CAP];
        snprintf(w_str, sizeof(w_str), "%d", mapped);
        int n = snprintf(path, sizeof(path), "%s/brightness", b->white_zone);
        int err = 0;
        if (n <= 0 || (size_t)n >= sizeof(path) || !write_text_file(path, w_str, &err)) {
            ok = false;
            b->last_err = err ? err : ENAMETOOLONG;
        }
    }

    return ok;
}

static bool backend_get_color(const SysfsBackend *b, uint8_t *r, uint8_t *g, uint8_t *bl) {
    if (b->rgb_count == 0) {
        *r = *g = *bl = 0xff;
        return false;
    }

    char path[PATH_CAP];
    char buf[64];
    int n = snprintf(path, sizeof(path), "%s/multi_intensity", b->rgb_zones[0]);
    if (n > 0 && (size_t)n < sizeof(path) && read_text_file(path, buf, sizeof(buf))) {
        int ir = 0, ig = 0, ib = 0;
        if (sscanf(buf, "%d %d %d", &ir, &ig, &ib) == 3) {
            *r = (uint8_t)clamp_u8(ir);
            *g = (uint8_t)clamp_u8(ig);
            *bl = (uint8_t)clamp_u8(ib);
            return true;
        }
    }

    *r = *g = *bl = 0xff;
    return false;
}

static bool backend_ensure_static_mode(SysfsBackend *b) {
    if (!b->has_mode || b->mode_is_static)
        return true;

    char buf[32];
    int mode = -1;
    if (read_text_file(b->mode_file, buf, sizeof(buf)) && parse_uint_str(buf, &mode) && mode == 0) {
        b->mode_is_static = true;
        return true;
    }

    int err = 0;
    if (write_text_file(b->mode_file, "0", &err)) {
        b->mode_is_static = true;
        return true;
    }
    return false;
}

static bool backend_set_color(SysfsBackend *b, uint8_t r, uint8_t g, uint8_t bl) {
    if (b->rgb_count == 0) {
        b->last_err = ENODEV;
        return false;
    }

    /* Only write Mode 0 (static) when not already static to avoid extra EC/ACPI calls */
    backend_ensure_static_mode(b);

    char val[32];
    snprintf(val, sizeof(val), "%u %u %u", (unsigned)r, (unsigned)g, (unsigned)bl);

    bool ok = true;
    b->last_err = 0;
    for (size_t i = 0; i < b->rgb_count; i++) {
        char path[PATH_CAP];
        int n = snprintf(path, sizeof(path), "%s/multi_intensity", b->rgb_zones[i]);
        int err = 0;
        if (n <= 0 || (size_t)n >= sizeof(path) || !write_text_file(path, val, &err)) {
            ok = false;
            b->last_err = err ? err : ENAMETOOLONG;
        }
    }
    return ok;
}

static bool parse_hex_rgb(const char *s, uint8_t *r, uint8_t *g, uint8_t *bl) {
    if (!s)
        return false;
    if (*s == '#')
        s++;
    if (strlen(s) != 6)
        return false;
    for (int i = 0; i < 6; i++) {
        if (!isxdigit((unsigned char)s[i]))
            return false;
    }
    unsigned int rv = 0, gv = 0, bv = 0;
    if (sscanf(s, "%2x%2x%2x", &rv, &gv, &bv) != 3)
        return false;
    *r = (uint8_t)rv;
    *g = (uint8_t)gv;
    *bl = (uint8_t)bv;
    return true;
}

static bool resolve_color_arg(const char *arg, uint8_t *r, uint8_t *g, uint8_t *bl) {
    if (!arg || !arg[0])
        return false;

    char norm[64];
    size_t j = 0;
    for (size_t i = 0; arg[i] && j + 1 < sizeof(norm); i++) {
        unsigned char c = (unsigned char)arg[i];
        if (c == ' ' || c == '-' || c == '_')
            continue;
        norm[j++] = (char)tolower(c);
    }
    norm[j] = '\0';

    for (size_t i = 0; i < sizeof(CLEVO_COLORS) / sizeof(CLEVO_COLORS[0]); i++) {
        if (strcmp(norm, CLEVO_COLORS[i].slug) == 0) {
            *r = CLEVO_COLORS[i].r;
            *g = CLEVO_COLORS[i].g;
            *bl = CLEVO_COLORS[i].b;
            return true;
        }
    }
    return parse_hex_rgb(arg, r, g, bl);
}

static void print_usage(const char *prog) {
    printf("Usage: %s [OPTIONS]\n\n"
           "Clevo Keyboard Backlight Control (v%s)\n\n"
           "Options:\n"
           "  -v, --version            Show version\n"
           "  -h, --help               Show this help\n"
           "      --status             Show current hardware state\n"
           "      --color VALUE        Set color by name (e.g. cyan) or #RRGGBB\n"
           "      --brightness 0-255   Set brightness level (clamped to 0..255)\n"
           "      --on                 Turn backlight on (uses --brightness or 255)\n"
           "      --off                Turn backlight off\n",
           prog, APP_VERSION);
}

static int run_cli(int argc, char **argv, bool *ran_cli) {
    bool do_status = false;
    bool do_on = false;
    bool do_off = false;
    bool has_brt = false;
    int brt_val = 255;
    const char *color_arg = NULL;

    *ran_cli = false;

    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (strcmp(a, "-h") == 0 || strcmp(a, "--help") == 0) {
            print_usage(argv[0]);
            *ran_cli = true;
            return 0;
        } else if (strcmp(a, "-v") == 0 || strcmp(a, "--version") == 0) {
            printf("clevo-keyboard-gui %s\n", APP_VERSION);
            *ran_cli = true;
            return 0;
        } else if (strcmp(a, "--cli") == 0) {
            *ran_cli = true;
        } else if (strcmp(a, "--status") == 0) {
            do_status = true;
            *ran_cli = true;
        } else if (strcmp(a, "--on") == 0) {
            do_on = true;
            *ran_cli = true;
        } else if (strcmp(a, "--off") == 0) {
            do_off = true;
            *ran_cli = true;
        } else if (strcmp(a, "--color") == 0 && i + 1 < argc) {
            color_arg = argv[++i];
            *ran_cli = true;
        } else if (strcmp(a, "--brightness") == 0 && i + 1 < argc) {
            const char *vs = argv[++i];
            char *end = NULL;
            errno = 0;
            long v = strtol(vs, &end, 10);
            if (errno != 0 || end == vs || *end != '\0') {
                fprintf(stderr, "[-] Invalid brightness value: '%s' (expected integer 0-255)\n", vs);
                *ran_cli = true;
                return 1;
            }
            brt_val = clamp_u8((int)v);
            has_brt = true;
            *ran_cli = true;
        } else {
            fprintf(stderr, "[-] Unknown or incomplete option: '%s'\n", a);
            print_usage(argv[0]);
            *ran_cli = true;
            return 1;
        }
    }

    if (!*ran_cli)
        return 0;

    SysfsBackend b;
    backend_refresh(&b);

    if (do_status) {
        int brt = 0;
        uint8_t r = 255, g = 255, bl = 255;
        bool has_brt_read = backend_get_brightness(&b, &brt);
        bool has_col_read = backend_get_color(&b, &r, &g, &bl);
        printf("=== Clevo Keyboard Backlight ===\n");
        printf("Driver Loaded: %s\n", backend_is_module_loaded() ? "yes" : "no");
        printf("Device Found:  %s\n", backend_has_device(&b) ? "yes" : "no");
        printf("Brightness:    %d / 255%s\n", brt, has_brt_read ? "" : " (unavailable)");
        printf("Active Color:  #%02x%02x%02x%s\n", r, g, bl, has_col_read ? "" : " (unavailable)");
        return 0;
    }

    int rc = 0;

    if (color_arg) {
        uint8_t r = 0, g = 0, bl = 0;
        if (!resolve_color_arg(color_arg, &r, &g, &bl)) {
            fprintf(stderr, "[-] Unknown color '%s'. Valid options: ", color_arg);
            for (size_t i = 0; i < 15; i++)
                fprintf(stderr, "%s%s", i ? ", " : "", CLEVO_COLORS[i].slug);
            fprintf(stderr, ", or #RRGGBB\n");
            return 1;
        }
        if (backend_set_color(&b, r, g, bl)) {
            printf("[+] Color set to #%02x%02x%02x.\n", r, g, bl);
        } else {
            fprintf(stderr, "[-] Failed to set color: %s\n", strerror(b.last_err ? b.last_err : EIO));
            rc = 1;
        }
    }

    if (do_off) {
        if (backend_set_brightness(&b, 0)) {
            printf("[+] Backlight turned off.\n");
        } else {
            fprintf(stderr, "[-] Failed to turn off backlight: %s\n", strerror(b.last_err ? b.last_err : EIO));
            rc = 1;
        }
    } else if (do_on) {
        int target = has_brt ? brt_val : 255;
        if (backend_set_brightness(&b, target)) {
            printf("[+] Backlight turned on (%d / 255).\n", target);
        } else {
            fprintf(stderr, "[-] Failed to turn on backlight: %s\n", strerror(b.last_err ? b.last_err : EIO));
            rc = 1;
        }
    } else if (has_brt) {
        if (backend_set_brightness(&b, brt_val)) {
            printf("[+] Brightness set to %d / 255.\n", brt_val);
        } else {
            fprintf(stderr, "[-] Failed to set brightness: %s\n", strerror(b.last_err ? b.last_err : EIO));
            rc = 1;
        }
    }

    return rc;
}

/* ─── Pure GTK4 Cross-Desktop GUI (Wayland + X11, No Libadwaita) ──────────── */

#ifndef CLI_ONLY

#include <gtk/gtk.h>
#include <gdk/gdkkeysyms.h>
#include <math.h>

#define CLEVO_PI   3.14159265358979323846
#define CLEVO_PI_2 1.57079632679489661923

static const char *find_color_name(uint8_t r, uint8_t g, uint8_t bl) {
    for (size_t i = 0; i < sizeof(CLEVO_COLORS) / sizeof(CLEVO_COLORS[0]); i++) {
        if (CLEVO_COLORS[i].r == r && CLEVO_COLORS[i].g == g && CLEVO_COLORS[i].b == bl)
            return CLEVO_COLORS[i].name;
    }
    return NULL;
}

typedef struct {
    const char *label;
    double units;
} KeyCap;

static const KeyCap KB_ROW_0[] = {
    {"Esc",1.2},{"F1",1.0},{"F2",1.0},{"F3",1.0},{"F4",1.0},{"F5",1.0},{"F6",1.0},
    {"F7",1.0},{"F8",1.0},{"F9",1.0},{"F10",1.0},{"F11",1.0},{"F12",1.0},{"Del",1.2}
};
static const KeyCap KB_ROW_1[] = {
    {"~",1.0},{"1",1.0},{"2",1.0},{"3",1.0},{"4",1.0},{"5",1.0},{"6",1.0},
    {"7",1.0},{"8",1.0},{"9",1.0},{"0",1.0},{"-",1.0},{"+",1.0},{"Bksp",1.8}
};
static const KeyCap KB_ROW_2[] = {
    {"Tab",1.5},{"Q",1.0},{"W",1.0},{"E",1.0},{"R",1.0},{"T",1.0},{"Y",1.0},
    {"U",1.0},{"I",1.0},{"O",1.0},{"P",1.0},{"[",1.0},{"]",1.0},{"\\",1.3}
};
static const KeyCap KB_ROW_3[] = {
    {"Caps",1.7},{"A",1.0},{"S",1.0},{"D",1.0},{"F",1.0},{"G",1.0},{"H",1.0},
    {"J",1.0},{"K",1.0},{"L",1.0},{";",1.0},{"'",1.0},{"Enter",2.1}
};
static const KeyCap KB_ROW_4[] = {
    {"Shift",2.2},{"Z",1.0},{"X",1.0},{"C",1.0},{"V",1.0},{"B",1.0},{"N",1.0},
    {"M",1.0},{",",1.0},{".",1.0},{"/",1.0},{"Shift",2.6}
};
static const KeyCap KB_ROW_5[] = {
    {"Ctrl",1.3},{"Fn",1.1},{"Super",1.1},{"Alt",1.2},{"—",6.2},
    {"Alt",1.2},{"Ctrl",1.3},{"__L",1.0},{"__UD",1.0},{"__R",1.0}
};

typedef struct {
    const KeyCap *keys;
    size_t count;
} KeyRow;

static const KeyRow KB_ROWS[] = {
    { KB_ROW_0, sizeof(KB_ROW_0) / sizeof(KB_ROW_0[0]) },
    { KB_ROW_1, sizeof(KB_ROW_1) / sizeof(KB_ROW_1[0]) },
    { KB_ROW_2, sizeof(KB_ROW_2) / sizeof(KB_ROW_2[0]) },
    { KB_ROW_3, sizeof(KB_ROW_3) / sizeof(KB_ROW_3[0]) },
    { KB_ROW_4, sizeof(KB_ROW_4) / sizeof(KB_ROW_4[0]) },
    { KB_ROW_5, sizeof(KB_ROW_5) / sizeof(KB_ROW_5[0]) },
};

typedef struct {
    SysfsBackend backend;
    GtkWidget *window;
    GtkWidget *canvas;
    GtkWidget *power_btn;
    GtkWidget *slider;
    GtkWidget *brt_label;
    GtkWidget *color_label;
    GtkWidget *status_label;
    GtkWidget *error_revealer;
    GtkWidget *error_label;
    GtkWidget *color_buttons[15];

    uint8_t cur_r, cur_g, cur_b;
    int cur_brightness;
    int saved_brightness;
    int pending_brightness;
    bool block_ui_signals;

    guint write_timer_id;
    guint poll_timer_id;
    GFileMonitor *mon_brt;
    GFileMonitor *mon_col;
} AppState;

/* Works on GNOME, KDE Plasma 6, Cinnamon, XFCE, Sway, Hyprland via XDG Desktop Portal */
static void apply_portal_color_scheme(void) {
    GDBusConnection *bus = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, NULL);
    if (!bus)
        return;

    GVariant *res = g_dbus_connection_call_sync(
        bus,
        "org.freedesktop.portal.Desktop",
        "/org/freedesktop/portal/desktop",
        "org.freedesktop.portal.Settings",
        "Read",
        g_variant_new("(ss)", "org.freedesktop.appearance", "color-scheme"),
        G_VARIANT_TYPE("(v)"),
        G_DBUS_CALL_FLAGS_NONE,
        200,
        NULL,
        NULL);

    if (res) {
        GVariant *outer = NULL;
        g_variant_get(res, "(v)", &outer);
        if (outer) {
            guint32 scheme = 0;
            if (g_variant_is_of_type(outer, G_VARIANT_TYPE_UINT32)) {
                g_variant_get(outer, "u", &scheme);
            } else if (g_variant_is_of_type(outer, G_VARIANT_TYPE_VARIANT)) {
                GVariant *inner = g_variant_get_variant(outer);
                if (inner && g_variant_is_of_type(inner, G_VARIANT_TYPE_UINT32))
                    g_variant_get(inner, "u", &scheme);
                if (inner)
                    g_variant_unref(inner);
            }
            GtkSettings *settings = gtk_settings_get_default();
            if (settings) {
                if (scheme == 1)
                    g_object_set(settings, "gtk-application-prefer-dark-theme", TRUE, NULL);
                else if (scheme == 2)
                    g_object_set(settings, "gtk-application-prefer-dark-theme", FALSE, NULL);
            }
            g_variant_unref(outer);
        }
        g_variant_unref(res);
    }
    g_object_unref(bus);
}

static bool widget_is_dark_theme(GtkWidget *w) {
    GdkRGBA fg;
    gtk_widget_get_color(w, &fg);
    double lum = 0.2126 * fg.red + 0.7152 * fg.green + 0.0722 * fg.blue;
    return lum > 0.5;
}

static void rounded_rect_path(cairo_t *cr, double x, double y, double w, double h, double r) {
    if (r > w * 0.5) r = w * 0.5;
    if (r > h * 0.5) r = h * 0.5;
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -CLEVO_PI_2, 0.0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0.0, CLEVO_PI_2);
    cairo_arc(cr, x + r, y + h - r, r, CLEVO_PI_2, CLEVO_PI);
    cairo_arc(cr, x + r, y + r, r, CLEVO_PI, 1.5 * CLEVO_PI);
    cairo_close_path(cr);
}

static void draw_keyboard(GtkDrawingArea *area, cairo_t *cr, int width, int height, gpointer data) {
    AppState *st = (AppState *)data;
    bool is_dark = widget_is_dark_theme(GTK_WIDGET(area));

    const double ratio = 2.75;
    double avail_w = width > 24 ? (double)(width - 16) : 100.0;
    double avail_h = height > 16 ? (double)(height - 12) : 60.0;
    double kb_w, kb_h;
    if (avail_w / avail_h > ratio) {
        kb_h = avail_h;
        kb_w = kb_h * ratio;
    } else {
        kb_w = avail_w;
        kb_h = kb_w / ratio;
    }

    double kb_x = ((double)width - kb_w) * 0.5;
    double kb_y = ((double)height - kb_h) * 0.5;
    double brt = (double)st->cur_brightness / 255.0;
    double cr_c = (double)st->cur_r / 255.0;
    double cg_c = (double)st->cur_g / 255.0;
    double cb_c = (double)st->cur_b / 255.0;

    /* Silver aluminum chassis matching Adwaita input-keyboard & our Silver Tight icon */
    rounded_rect_path(cr, kb_x, kb_y + 3.0, kb_w, kb_h - 3.0, 10.0);
    cairo_set_source_rgb(cr, is_dark ? 0.30 : 0.44, is_dark ? 0.29 : 0.43, is_dark ? 0.33 : 0.46);
    cairo_fill(cr);

    rounded_rect_path(cr, kb_x, kb_y, kb_w, kb_h - 4.0, 10.0);
    if (is_dark)
        cairo_set_source_rgb(cr, 0.44, 0.43, 0.46);
    else
        cairo_set_source_rgb(cr, 0.62, 0.61, 0.60);
    cairo_fill(cr);

    if (brt > 0.01) {
        cairo_save(cr);
        rounded_rect_path(cr, kb_x + 4.0, kb_y + 4.0, kb_w - 8.0, kb_h - 12.0, 7.0);
        cairo_clip(cr);
        cairo_pattern_t *pat = cairo_pattern_create_radial(
            kb_x + kb_w * 0.5, kb_y + kb_h * 0.5, 4.0,
            kb_x + kb_w * 0.5, kb_y + kb_h * 0.5, kb_w * 0.56);
        cairo_pattern_add_color_stop_rgba(pat, 0.0, cr_c, cg_c, cb_c, 0.50 * brt);
        cairo_pattern_add_color_stop_rgba(pat, 0.7, cr_c, cg_c, cb_c, 0.24 * brt);
        cairo_pattern_add_color_stop_rgba(pat, 1.0, cr_c, cg_c, cb_c, 0.0);
        cairo_set_source(cr, pat);
        cairo_paint(cr);
        cairo_pattern_destroy(pat);
        cairo_restore(cr);
    }

    const double pad = 7.0;
    const double gap = 3.0;
    const size_t nrows = sizeof(KB_ROWS) / sizeof(KB_ROWS[0]);
    double inner_w = kb_w - 2.0 * pad;
    double inner_h = (kb_h - 4.0) - 2.0 * pad;
    double row_h = (inner_h - (double)(nrows - 1) * gap) / (double)nrows;

    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    double fsize = row_h * 0.30;
    if (fsize < 7.0) fsize = 7.0;
    cairo_set_font_size(cr, fsize);

    for (size_t ri = 0; ri < nrows; ri++) {
        double total_units = 0.0;
        for (size_t ki = 0; ki < KB_ROWS[ri].count; ki++)
            total_units += KB_ROWS[ri].keys[ki].units;

        double gaps = (double)(KB_ROWS[ri].count - 1) * gap;
        double unit_w = (inner_w - gaps) / total_units;
        double x = kb_x + pad;
        double y = kb_y + pad + (double)ri * (row_h + gap);

        for (size_t ki = 0; ki < KB_ROWS[ri].count; ki++) {
            double kw = KB_ROWS[ri].keys[ki].units * unit_w;

            /* Tight per-key RGB rim glow */
            if (brt > 0.01) {
                rounded_rect_path(cr, x - 0.9, y - 0.9, kw + 1.8, row_h + 1.8, 3.8);
                cairo_set_source_rgba(cr, cr_c, cg_c, cb_c, 0.88 * brt);
                cairo_fill(cr);
            }

            rounded_rect_path(cr, x, y, kw, row_h, 3.2);
            cairo_set_source_rgb(cr, 0.14, 0.12, 0.19);
            cairo_fill(cr);

            rounded_rect_path(cr, x, y, kw, row_h - 1.5, 3.0);
            cairo_set_source_rgb(cr, 0.24, 0.22, 0.27);
            cairo_fill(cr);

            const char *lbl = KB_ROWS[ri].keys[ki].label;
            double cy = y + (row_h - 1.5) * 0.5;
            double cx = x + kw * 0.5;
            double s = row_h * 0.14;
            cairo_set_source_rgba(cr, 0.92, 0.92, 0.94, 0.72);
            if (strcmp(lbl, "__L") == 0) {
                cairo_move_to(cr, cx - s, cy);
                cairo_line_to(cr, cx + s * 0.8, cy - s);
                cairo_line_to(cr, cx + s * 0.8, cy + s);
                cairo_close_path(cr);
                cairo_fill(cr);
            } else if (strcmp(lbl, "__R") == 0) {
                cairo_move_to(cr, cx + s, cy);
                cairo_line_to(cr, cx - s * 0.8, cy - s);
                cairo_line_to(cr, cx - s * 0.8, cy + s);
                cairo_close_path(cr);
                cairo_fill(cr);
            } else if (strcmp(lbl, "__UD") == 0) {
                cairo_move_to(cr, cx, cy - s * 1.45);
                cairo_line_to(cr, cx - s * 0.9, cy - s * 0.25);
                cairo_line_to(cr, cx + s * 0.9, cy - s * 0.25);
                cairo_close_path(cr);
                cairo_move_to(cr, cx, cy + s * 1.45);
                cairo_line_to(cr, cx - s * 0.9, cy + s * 0.25);
                cairo_line_to(cr, cx + s * 0.9, cy + s * 0.25);
                cairo_close_path(cr);
                cairo_fill(cr);
            } else {
                cairo_text_extents_t ext;
                cairo_text_extents(cr, lbl, &ext);
                cairo_move_to(cr, x + (kw - ext.width) * 0.5 - ext.x_bearing,
                              y + ((row_h - 1.5) - ext.height) * 0.5 - ext.y_bearing);
                cairo_show_text(cr, lbl);
            }

            x += kw + gap;
        }
    }
}

static void show_error(AppState *st, int err) {
    char msg[160];
    if (err == EACCES || err == EPERM)
        snprintf(msg, sizeof(msg), "Permission denied writing sysfs (check udev rules or re-run installer).");
    else if (err == ENODEV)
        snprintf(msg, sizeof(msg), "No Clevo backlight device found (is the kernel driver loaded?).");
    else
        snprintf(msg, sizeof(msg), "Hardware write failed: %s", strerror(err ? err : EIO));

    gtk_label_set_text(GTK_LABEL(st->error_label), msg);
    gtk_revealer_set_reveal_child(GTK_REVEALER(st->error_revealer), TRUE);
}

static void clear_error(AppState *st) {
    gtk_revealer_set_reveal_child(GTK_REVEALER(st->error_revealer), FALSE);
}

static void update_ui_labels(AppState *st) {
    char pct_buf[16];
    snprintf(pct_buf, sizeof(pct_buf), "%d%%", (st->cur_brightness * 100 + 127) / 255);
    gtk_label_set_text(GTK_LABEL(st->brt_label), pct_buf);

    gtk_button_set_label(GTK_BUTTON(st->power_btn), st->cur_brightness > 0 ? "Turn Off" : "Turn On");

    const char *name = find_color_name(st->cur_r, st->cur_g, st->cur_b);
    if (name) {
        gtk_label_set_text(GTK_LABEL(st->color_label), name);
    } else {
        char hex[16];
        snprintf(hex, sizeof(hex), "#%02X%02X%02X", st->cur_r, st->cur_g, st->cur_b);
        gtk_label_set_text(GTK_LABEL(st->color_label), hex);
    }

    for (size_t i = 0; i < 15; i++) {
        bool selected = (CLEVO_COLORS[i].r == st->cur_r &&
                         CLEVO_COLORS[i].g == st->cur_g &&
                         CLEVO_COLORS[i].b == st->cur_b);
        if (selected)
            gtk_widget_add_css_class(st->color_buttons[i], "clevo-selected");
        else
            gtk_widget_remove_css_class(st->color_buttons[i], "clevo-selected");
    }

    gtk_widget_queue_draw(st->canvas);
}

static void sync_from_hardware(AppState *st) {
    int hw_brt = st->cur_brightness;
    uint8_t hr = st->cur_r, hg = st->cur_g, hb = st->cur_b;
    bool got_b = backend_get_brightness(&st->backend, &hw_brt);
    bool got_c = backend_get_color(&st->backend, &hr, &hg, &hb);

    bool changed = false;
    if (got_b && hw_brt != st->cur_brightness) {
        st->cur_brightness = hw_brt;
        if (hw_brt > 0)
            st->saved_brightness = hw_brt;
        st->block_ui_signals = true;
        gtk_range_set_value(GTK_RANGE(st->slider), (double)hw_brt);
        st->block_ui_signals = false;
        changed = true;
    }
    if (got_c && (hr != st->cur_r || hg != st->cur_g || hb != st->cur_b)) {
        st->cur_r = hr;
        st->cur_g = hg;
        st->cur_b = hb;
        changed = true;
    }
    if (changed)
        update_ui_labels(st);
}

static gboolean flush_brightness_cb(gpointer data) {
    AppState *st = (AppState *)data;
    st->write_timer_id = 0;

    if (!backend_set_brightness(&st->backend, st->pending_brightness))
        show_error(st, st->backend.last_err);
    else
        clear_error(st);

    return G_SOURCE_REMOVE;
}

static void schedule_brightness_write(AppState *st, int val) {
    st->pending_brightness = clamp_u8(val);
    if (st->write_timer_id != 0)
        g_source_remove(st->write_timer_id);
    st->write_timer_id = g_timeout_add(30, flush_brightness_cb, st);
}

static void apply_brightness_ui(AppState *st, int val, bool immediate) {
    val = clamp_u8(val);
    st->cur_brightness = val;
    if (val > 0)
        st->saved_brightness = val;

    st->block_ui_signals = true;
    gtk_range_set_value(GTK_RANGE(st->slider), (double)val);
    st->block_ui_signals = false;
    update_ui_labels(st);

    if (immediate) {
        if (st->write_timer_id != 0) {
            g_source_remove(st->write_timer_id);
            st->write_timer_id = 0;
        }
        if (!backend_set_brightness(&st->backend, val))
            show_error(st, st->backend.last_err);
        else
            clear_error(st);
    } else {
        schedule_brightness_write(st, val);
    }
}

static void apply_color_idx(AppState *st, size_t idx) {
    if (idx >= 15)
        return;
    const ClevoColor *c = &CLEVO_COLORS[idx];
    if (c->r == st->cur_r && c->g == st->cur_g && c->b == st->cur_b)
        return;

    st->cur_r = c->r;
    st->cur_g = c->g;
    st->cur_b = c->b;
    update_ui_labels(st);

    if (!backend_set_color(&st->backend, c->r, c->g, c->b))
        show_error(st, st->backend.last_err);
    else
        clear_error(st);
}

static void cycle_color(AppState *st) {
    size_t cur = 0;
    for (size_t i = 0; i < 15; i++) {
        if (CLEVO_COLORS[i].r == st->cur_r &&
            CLEVO_COLORS[i].g == st->cur_g &&
            CLEVO_COLORS[i].b == st->cur_b) {
            cur = i;
            break;
        }
    }
    apply_color_idx(st, (cur + 1) % 15);
}

static void toggle_power(AppState *st) {
    if (st->cur_brightness > 0) {
        st->saved_brightness = st->cur_brightness;
        apply_brightness_ui(st, 0, true);
    } else {
        apply_brightness_ui(st, st->saved_brightness > 0 ? st->saved_brightness : 255, true);
    }
}

static void on_slider_changed(GtkRange *range, gpointer data) {
    AppState *st = (AppState *)data;
    if (st->block_ui_signals)
        return;
    int val = clamp_u8((int)lround(gtk_range_get_value(range)));
    st->cur_brightness = val;
    if (val > 0)
        st->saved_brightness = val;
    update_ui_labels(st);
    schedule_brightness_write(st, val);
}

static void on_power_clicked(GtkButton *btn, gpointer data) {
    (void)btn;
    toggle_power((AppState *)data);
}

static void on_preset_clicked(GtkButton *btn, gpointer data) {
    AppState *st = (AppState *)data;
    int val = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "preset-val"));
    apply_brightness_ui(st, val, true);
}

static void on_color_clicked(GtkButton *btn, gpointer data) {
    AppState *st = (AppState *)data;
    size_t idx = (size_t)GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(btn), "color-idx"));
    apply_color_idx(st, idx);
}

static gboolean on_key_pressed(GtkEventControllerKey *ctrl, guint keyval,
                               guint keycode, GdkModifierType state, gpointer data) {
    (void)ctrl;
    (void)keycode;
    AppState *st = (AppState *)data;

    if ((state & GDK_CONTROL_MASK) && (keyval == GDK_KEY_q || keyval == GDK_KEY_Q)) {
        gtk_window_close(GTK_WINDOW(st->window));
        return TRUE;
    }

    switch (keyval) {
    case GDK_KEY_Up:
    case GDK_KEY_Right:
    case GDK_KEY_plus:
    case GDK_KEY_equal:
        apply_brightness_ui(st, st->cur_brightness + 26, true);
        return TRUE;
    case GDK_KEY_Down:
    case GDK_KEY_Left:
    case GDK_KEY_minus:
        apply_brightness_ui(st, st->cur_brightness - 26, true);
        return TRUE;
    case GDK_KEY_space:
    case GDK_KEY_0:
        toggle_power(st);
        return TRUE;
    case GDK_KEY_c:
    case GDK_KEY_C:
        cycle_color(st);
        return TRUE;
    case GDK_KEY_Escape:
        gtk_window_close(GTK_WINDOW(st->window));
        return TRUE;
    default:
        return FALSE;
    }
}

static gboolean poll_hw_cb(gpointer data) {
    AppState *st = (AppState *)data;
    if (st->write_timer_id == 0 && st->window && gtk_widget_get_mapped(st->window))
        sync_from_hardware(st);
    return G_SOURCE_CONTINUE;
}

static void on_file_changed(GFileMonitor *mon, GFile *file, GFile *other,
                            GFileMonitorEvent evt, gpointer data) {
    (void)mon;
    (void)file;
    (void)other;
    (void)evt;
    AppState *st = (AppState *)data;
    if (st->write_timer_id == 0)
        sync_from_hardware(st);
}

static void install_css(GdkDisplay *display) {
    char css[2400];
    int pos = snprintf(css, sizeof(css),
        ".clevo-section { border: 1px solid alpha(currentColor, 0.14); border-radius: 10px; "
        "  background-color: alpha(currentColor, 0.04); padding: 12px 14px; }"
        ".clevo-swatch-dot { min-width: 14px; min-height: 14px; border-radius: 99px; "
        "  border: 1px solid alpha(currentColor, 0.25); }"
        ".clevo-color-btn { padding: 7px 10px; border-radius: 8px; }"
        ".clevo-selected { outline: 2px solid @theme_selected_bg_color; outline-offset: -1px; "
        "  background-color: alpha(@theme_selected_bg_color, 0.18); }"
        ".clevo-title { font-weight: 700; font-size: 1.05em; }"
        ".clevo-section-title { font-weight: 600; }"
        ".clevo-dim { opacity: 0.68; }"
        ".clevo-small { font-size: 0.85em; }"
        ".clevo-status-ok { color: #2ec27e; }"
        ".clevo-status-warn { color: #e5a50a; }"
        ".clevo-error { background-color: alpha(#e01b24, 0.14); color: #e01b24; "
        "  border: 1px solid alpha(#e01b24, 0.35); border-radius: 8px; padding: 8px 12px; }");

    for (size_t i = 0; i < 15 && pos > 0 && (size_t)pos < sizeof(css); i++) {
        pos += snprintf(css + pos, sizeof(css) - (size_t)pos,
                        " .clevo-dot-%zu { background-color: %s; }", i, CLEVO_COLORS[i].hex);
    }

    GtkCssProvider *provider = gtk_css_provider_new();
#if GTK_CHECK_VERSION(4, 12, 0)
    gtk_css_provider_load_from_string(provider, css);
#else
    gtk_css_provider_load_from_data(provider, css, -1);
#endif
    gtk_style_context_add_provider_for_display(display, GTK_STYLE_PROVIDER(provider),
                                               GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(provider);
}

static void on_activate(GtkApplication *app, gpointer data) {
    AppState *st = (AppState *)data;
    if (st->window) {
        gtk_window_present(GTK_WINDOW(st->window));
        return;
    }

    apply_portal_color_scheme();

    backend_refresh(&st->backend);
    st->cur_r = 0x00;
    st->cur_g = 0xff;
    st->cur_b = 0xff;
    st->cur_brightness = 255;
    st->saved_brightness = 255;
    backend_get_brightness(&st->backend, &st->cur_brightness);
    backend_get_color(&st->backend, &st->cur_r, &st->cur_g, &st->cur_b);
    if (st->cur_brightness > 0)
        st->saved_brightness = st->cur_brightness;

    st->window = gtk_application_window_new(app);
    gtk_window_set_title(GTK_WINDOW(st->window), "Keyboard Backlight");
    gtk_window_set_default_size(GTK_WINDOW(st->window), 680, 560);
    gtk_window_set_default_icon_name(APP_ID);
    gtk_window_set_icon_name(GTK_WINDOW(st->window), APP_ID);
    gtk_widget_set_size_request(st->window, 560, 480);

    install_css(gtk_widget_get_display(st->window));

    /* Clean cross-DE header bar (works natively on GNOME, KDE, Cinnamon, XFCE, Sway, etc.) */
    GtkWidget *header = gtk_header_bar_new();
    GtkWidget *title_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkWidget *title_lbl = gtk_label_new("Keyboard Backlight");
    gtk_widget_add_css_class(title_lbl, "clevo-title");
    GtkWidget *sub_lbl = gtk_label_new("15 Standard Colors • Direct Control");
    gtk_widget_add_css_class(sub_lbl, "clevo-dim");
    gtk_widget_add_css_class(sub_lbl, "clevo-small");
    gtk_box_append(GTK_BOX(title_box), title_lbl);
    gtk_box_append(GTK_BOX(title_box), sub_lbl);
    gtk_header_bar_set_title_widget(GTK_HEADER_BAR(header), title_box);

    st->power_btn = gtk_button_new_with_label(st->cur_brightness > 0 ? "Turn Off" : "Turn On");
    gtk_widget_set_tooltip_text(st->power_btn, "Toggle backlight (Space)");
    g_signal_connect(st->power_btn, "clicked", G_CALLBACK(on_power_clicked), st);
    gtk_header_bar_pack_end(GTK_HEADER_BAR(header), st->power_btn);
    gtk_window_set_titlebar(GTK_WINDOW(st->window), header);

    GtkWidget *scroll = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);

    GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    gtk_widget_set_margin_start(content, 18);
    gtk_widget_set_margin_end(content, 18);
    gtk_widget_set_margin_top(content, 14);
    gtk_widget_set_margin_bottom(content, 16);

    /* Inline error banner (hidden unless a hardware write fails) */
    st->error_revealer = gtk_revealer_new();
    gtk_revealer_set_transition_type(GTK_REVEALER(st->error_revealer), GTK_REVEALER_TRANSITION_TYPE_SLIDE_DOWN);
    st->error_label = gtk_label_new("");
    gtk_label_set_wrap(GTK_LABEL(st->error_label), TRUE);
    gtk_label_set_xalign(GTK_LABEL(st->error_label), 0.0f);
    gtk_widget_add_css_class(st->error_label, "clevo-error");
    gtk_revealer_set_child(GTK_REVEALER(st->error_revealer), st->error_label);
    gtk_revealer_set_reveal_child(GTK_REVEALER(st->error_revealer), FALSE);
    gtk_box_append(GTK_BOX(content), st->error_revealer);

    /* Live Keyboard Preview */
    st->canvas = gtk_drawing_area_new();
    gtk_widget_set_size_request(st->canvas, -1, 185);
    gtk_widget_set_hexpand(st->canvas, TRUE);
    gtk_widget_set_vexpand(st->canvas, TRUE);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(st->canvas), draw_keyboard, st, NULL);
    gtk_box_append(GTK_BOX(content), st->canvas);

    /* Brightness Section */
    GtkWidget *brt_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_add_css_class(brt_card, "clevo-section");

    GtkWidget *brt_hdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *brt_title = gtk_label_new("Brightness");
    gtk_widget_add_css_class(brt_title, "clevo-section-title");
    gtk_widget_set_hexpand(brt_title, TRUE);
    gtk_label_set_xalign(GTK_LABEL(brt_title), 0.0f);
    st->brt_label = gtk_label_new("100%");
    gtk_widget_add_css_class(st->brt_label, "clevo-section-title");
    gtk_box_append(GTK_BOX(brt_hdr), brt_title);
    gtk_box_append(GTK_BOX(brt_hdr), st->brt_label);
    gtk_box_append(GTK_BOX(brt_card), brt_hdr);

    st->slider = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0.0, 255.0, 1.0);
    gtk_scale_set_draw_value(GTK_SCALE(st->slider), FALSE);
    gtk_widget_set_hexpand(st->slider, TRUE);
    gtk_range_set_value(GTK_RANGE(st->slider), (double)st->cur_brightness);
    g_signal_connect(st->slider, "value-changed", G_CALLBACK(on_slider_changed), st);
    gtk_box_append(GTK_BOX(brt_card), st->slider);

    GtkWidget *preset_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_set_homogeneous(GTK_BOX(preset_box), TRUE);
    static const struct { const char *lbl; int val; } presets[] = {
        { "Off", 0 }, { "25%", 64 }, { "50%", 128 }, { "75%", 192 }, { "100%", 255 }
    };
    for (size_t i = 0; i < 5; i++) {
        GtkWidget *pb = gtk_button_new_with_label(presets[i].lbl);
        g_object_set_data(G_OBJECT(pb), "preset-val", GINT_TO_POINTER(presets[i].val));
        g_signal_connect(pb, "clicked", G_CALLBACK(on_preset_clicked), st);
        gtk_box_append(GTK_BOX(preset_box), pb);
    }
    gtk_box_append(GTK_BOX(brt_card), preset_box);
    gtk_box_append(GTK_BOX(content), brt_card);

    /* 15 Standard Colors Section */
    GtkWidget *col_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_add_css_class(col_card, "clevo-section");

    GtkWidget *col_hdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *col_title = gtk_label_new("15 Standard Clevo Colors");
    gtk_widget_add_css_class(col_title, "clevo-section-title");
    gtk_widget_set_hexpand(col_title, TRUE);
    gtk_label_set_xalign(GTK_LABEL(col_title), 0.0f);
    st->color_label = gtk_label_new("Cyan");
    gtk_widget_add_css_class(st->color_label, "clevo-dim");
    gtk_box_append(GTK_BOX(col_hdr), col_title);
    gtk_box_append(GTK_BOX(col_hdr), st->color_label);
    gtk_box_append(GTK_BOX(col_card), col_hdr);

    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 8);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 8);
    gtk_grid_set_column_homogeneous(GTK_GRID(grid), TRUE);

    for (size_t i = 0; i < 15; i++) {
        GtkWidget *btn = gtk_button_new();
        gtk_widget_add_css_class(btn, "clevo-color-btn");
        gtk_widget_set_tooltip_text(btn, CLEVO_COLORS[i].hex);

        GtkWidget *hb = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        GtkWidget *dot = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        gtk_widget_add_css_class(dot, "clevo-swatch-dot");
        gtk_widget_set_valign(dot, GTK_ALIGN_CENTER);

        char cls[32];
        snprintf(cls, sizeof(cls), "clevo-dot-%zu", i);
        gtk_widget_add_css_class(dot, cls);

        GtkWidget *lbl = gtk_label_new(CLEVO_COLORS[i].name);
        gtk_label_set_xalign(GTK_LABEL(lbl), 0.0f);
        gtk_box_append(GTK_BOX(hb), dot);
        gtk_box_append(GTK_BOX(hb), lbl);
        gtk_button_set_child(GTK_BUTTON(btn), hb);

        g_object_set_data(G_OBJECT(btn), "color-idx", GUINT_TO_POINTER((guint)i));
        g_signal_connect(btn, "clicked", G_CALLBACK(on_color_clicked), st);
        gtk_grid_attach(GTK_GRID(grid), btn, (int)(i % 5), (int)(i / 5), 1, 1);
        st->color_buttons[i] = btn;
    }
    gtk_box_append(GTK_BOX(col_card), grid);
    gtk_box_append(GTK_BOX(content), col_card);

    /* Footer */
    GtkWidget *footer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    bool mod_ok = backend_is_module_loaded();
    st->status_label = gtk_label_new(mod_ok ? "● Driver active" : "○ Driver not loaded");
    gtk_widget_add_css_class(st->status_label, mod_ok ? "clevo-status-ok" : "clevo-status-warn");
    gtk_widget_add_css_class(st->status_label, "clevo-small");

    GtkWidget *hint = gtk_label_new("↑/↓ Brightness  •  Space Power  •  C Cycle  •  Esc Quit");
    gtk_widget_add_css_class(hint, "clevo-dim");
    gtk_widget_add_css_class(hint, "clevo-small");
    gtk_widget_set_hexpand(hint, TRUE);
    gtk_label_set_xalign(GTK_LABEL(hint), 1.0f);

    gtk_box_append(GTK_BOX(footer), st->status_label);
    gtk_box_append(GTK_BOX(footer), hint);
    gtk_box_append(GTK_BOX(content), footer);

    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), content);
    gtk_window_set_child(GTK_WINDOW(st->window), scroll);

    GtkEventController *keys = gtk_event_controller_key_new();
    g_signal_connect(keys, "key-pressed", G_CALLBACK(on_key_pressed), st);
    gtk_widget_add_controller(st->window, keys);

    /* Event-driven sysfs monitoring + gentle fallback poll only while mapped */
    if (st->backend.rgb_count > 0) {
        char p[PATH_CAP];
        snprintf(p, sizeof(p), "%s/brightness", st->backend.rgb_zones[0]);
        GFile *fb = g_file_new_for_path(p);
        st->mon_brt = g_file_monitor_file(fb, G_FILE_MONITOR_NONE, NULL, NULL);
        if (st->mon_brt)
            g_signal_connect(st->mon_brt, "changed", G_CALLBACK(on_file_changed), st);
        g_object_unref(fb);

        snprintf(p, sizeof(p), "%s/multi_intensity", st->backend.rgb_zones[0]);
        GFile *fc = g_file_new_for_path(p);
        st->mon_col = g_file_monitor_file(fc, G_FILE_MONITOR_NONE, NULL, NULL);
        if (st->mon_col)
            g_signal_connect(st->mon_col, "changed", G_CALLBACK(on_file_changed), st);
        g_object_unref(fc);
    }
    st->poll_timer_id = g_timeout_add(1000, poll_hw_cb, st);

    update_ui_labels(st);
    gtk_window_present(GTK_WINDOW(st->window));
}

#endif /* CLI_ONLY */

int main(int argc, char **argv) {
    bool ran_cli = false;
    int cli_rc = run_cli(argc, argv, &ran_cli);
    if (ran_cli)
        return cli_rc;

#ifdef CLI_ONLY
    fprintf(stderr, "[-] Built in CLI-only mode. Run with --help for options.\n");
    return 1;
#else
    AppState st;
    memset(&st, 0, sizeof(st));

    /* Avoid loading Vulkan/LLVM/NVIDIA/Intel GPU shader stacks (~130+ MB RSS)
       for a simple backlight utility; also keeps hybrid dGPU asleep.
       Users can still override by setting GSK_RENDERER explicitly. */
    setenv("GSK_RENDERER", "cairo", 0);

    GtkApplication *app = gtk_application_new(APP_ID, G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(app, "activate", G_CALLBACK(on_activate), &st);
    int status = g_application_run(G_APPLICATION(app), argc, argv);

    if (st.write_timer_id != 0)
        g_source_remove(st.write_timer_id);
    if (st.poll_timer_id != 0)
        g_source_remove(st.poll_timer_id);
    if (st.mon_brt)
        g_object_unref(st.mon_brt);
    if (st.mon_col)
        g_object_unref(st.mon_col);
    g_object_unref(app);
    return status;
#endif
}
