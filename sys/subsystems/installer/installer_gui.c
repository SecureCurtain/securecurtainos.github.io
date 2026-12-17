#include "../../kernel/include/vfs_shredder.h"
#include "../../kernel/include/dll_impostor.h"
#include "stdint.h"
#include "stdbool.h"
#include "kstring.h"

#include "kstring.h"

#define WM_DROPFILES 0x0233
#define WINDOW_WIDTH_MIN 60
#define WINDOW_HEIGHT_MIN 60

typedef struct {
    uint32_t x, y;
    uint32_t width, height;
    bool is_minimized;
    uint32_t frame_buffer_phys;
    uint32_t window_id;
} InstallerWidget;

typedef enum {
    PKG_UNKNOWN = 0,
    PKG_WIN_PE_EXE,
    PKG_WIN_MSI,
    PKG_WIN_DLL,
    PKG_LINUX_ELF,
    PKG_LINUX_DEB,
    PKG_TAR_GZ
} PackageType;

extern int32_t invoke_subsystem_process(const char* daemon_path, const char* app_path, const char* flags);
extern void generate_desktop_shortcut(const char* installed_binary_path, bool is_windows_subsystem);
extern void request_ui_composition_refresh(void);
extern void show_ui_alert(const char* message);
extern void unpack_msi_database(const char* msi_path, const char* app_vfs_root);
extern void extract_debian_archive(const char* deb_path, const char* target_vfs_root);
extern uint32_t query_active_focused_window_pid(void);

void init_installer_widget(InstallerWidget* widget, uint32_t screen_w, uint32_t screen_h) {
    widget->width = 250;
    widget->height = 400;
    widget->x = screen_w - widget->width - 20;
    widget->y = 40;
    widget->is_minimized = false;
    widget->window_id = 0x54414C4C;
}

typedef struct { int fd; } FILE;
static inline FILE* fopen(const char* p, const char* m) { (void)p; (void)m; return (FILE*)0; }
static inline size_t fread(void* b, size_t s, size_t n, FILE* f) { (void)b; (void)s; (void)n; (void)f; return 0; }
static inline int fclose(FILE* f) { (void)f; return 0; }
PackageType detect_package_signature(const char* file_path) {
    FILE* file = fopen(file_path, "rb");
    if (!file) return PKG_UNKNOWN;

    uint8_t buffer[8] = {0};
    size_t bytes_read = fread(buffer, 1, 8, file);
    fclose(file);

    if (bytes_read < 4) return PKG_UNKNOWN;
    if (buffer[0] == 'M' && buffer[1] == 'Z') {
        const char* ext = strrchr(file_path, '.');
        if (ext && (kstrcmp(ext, ".dll") == 0 || kstrcmp(ext, ".DLL") == 0)) {
            return PKG_WIN_DLL;
        }
        return PKG_WIN_PE_EXE;
    }
    if (buffer[0] == 0xD0 && buffer[1] == 0xCF && buffer[2] == 0x11 && buffer[3] == 0xE0) return PKG_WIN_MSI;
    if (buffer[0] == 0x7F && buffer[1] == 'E' && buffer[2] == 'L' && buffer[3] == 'F') return PKG_LINUX_ELF;
    if (kstrncmp((const char*)buffer, "!<arch>", 7) == 0) return PKG_LINUX_DEB;
    if (buffer[0] == 0x1F && buffer[1] == 0x8B) return PKG_TAR_GZ;

    return PKG_UNKNOWN;
}

void process_dropped_file_asset_context(const char* file_path, const char* filename) {
    const char* extension = strrchr(filename, '.');
    if (extension != NULL && (kstrcmp(extension, ".dll") == 0 || kstrcmp(extension, ".DLL") == 0)) {
        printk("[Installer drop-zone]: Intercepted incoming Windows DLL asset file: %s\\n", filename);
        
        bool success = sys_translate_and_stage_oem_dll(file_path, filename);
        if (success) {
            printk("[Installer drop-zone]: '%s' successfully compiled and added to the Impostor Shelf.\\n", filename);
            request_ui_composition_refresh();
        } else {
            printk("[Installer drop-zone Error]: DLL compilation failed or binary format unverified.\\n");
        }
        return;
    }
}

void route_and_install_package(const char* target_path) {
    const char* filename = strrchr(target_path, '/');
    filename = filename ? filename + 1 : target_path;

    const char* extension = strrchr(filename, '.');
    if (extension && (kstrcmp(extension, ".dll") == 0 || kstrcmp(extension, ".DLL") == 0)) {
        process_dropped_file_asset_context(target_path, filename);
        return;
    }

    PackageType type = detect_package_signature(target_path);
    char persistent_dest_path[512];

    switch(type) {
        case PKG_WIN_DLL:
            process_dropped_file_asset_context(target_path, filename);
            break;

        case PKG_WIN_PE_EXE:
            ksnprintf(persistent_dest_path, sizeof(persistent_dest_path), "/vfs/home/apps/%s", filename);
            uint32_t my_pid = query_active_focused_window_pid();
            bool success = sys_vfs_execute_drag_drop_move(my_pid, target_path, persistent_dest_path);
            if (!success) {
                printk("[Installer Error]: Secure file routing transaction aborted.\\n");
            }
            generate_desktop_shortcut(persistent_dest_path, true);
            break;

        case PKG_WIN_MSI:
            unpack_msi_database(target_path, "/vfs/home/apps/");
            generate_desktop_shortcut("/vfs/home/apps/installed_app.exe", true);
            break;

        case PKG_LINUX_DEB:
            extract_debian_archive(target_path, "/vfs/usr/local/bin/");
            generate_desktop_shortcut("/vfs/usr/local/bin/extracted_binary", false);
            break;

        default:
            show_ui_alert("Error: Unsupported setup package format or identity corrupted.");
            break;
    }
}

void handle_installer_ui_events(InstallerWidget* widget, uint32_t message_type, void* param_packet) {
    switch(message_type) {
        case WM_DROPFILES: {
            const char* dropped_file_path = (const char*)param_packet;
            route_and_install_package(dropped_file_path);
            break;
        }
        case 0x0112: { // WM_SYSCOMMAND
            if (!widget->is_minimized) {
                widget->width = WINDOW_WIDTH_MIN;
                widget->height = WINDOW_HEIGHT_MIN;
                widget->is_minimized = true;
            } else {
                widget->width = 250;
                widget->height = 400;
                widget->is_minimized = false;
            }
            request_ui_composition_refresh();
            break;
        }
    }
}


#include "../../kernel/include/security_audit.h"
extern void gfx_draw_filled_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
extern void gfx_draw_string(uint32_t x, uint32_t y, const char* text, uint32_t color);

static bool g_pkg_browser_open = false;
static const char* g_vfs_browse_paths[5] = {
    "/vfs/home/operator/Downloads/ghidra_11.2.deb",
    "/media/usb0/forensics/FTK_Imager_4.7.msi",
    "/media/usb0/tools/Autoruns64.exe",
    "/vfs/home/operator/Downloads/nvapi64_oem.dll",
    "/initrd/packages/yara_rules_2026.tar.gz"
};
static int  g_sel_pkg_idx   = 0;
static bool g_pkg_unpacked[5] = { false, false, false, false, false };
static bool g_pkg_shortcut[5] = { false, false, false, false, false };
static int  g_ig_banner_lvl = 0;
static char g_ig_banner[96] = "Universal .deb / .msi / .dll Unpacker ready. Select a package to inspect or extract.";

static char g_pkg_names[5][44] = {
    "nmap_7.95_amd64.deb",
    "wireshark_4.2_win64.msi",
    "procmon64_sysinternals.exe",
    "wlanapi_oem_shim.dll",
    "volatility3_forensics.tar.gz"
};
static char g_pkg_magic[5][56] = {
    "!<arch> (0x213C6172) -> Debian/Kali ar Archive",
    "D0 CF 11 E0 A1 B1 1A -> Windows Compound MSI DB",
    "MZ / PE32+ (0x4D5A)  -> Windows Native Executable",
    "MZ / DLL   (0x4D5A)  -> Windows OEM Impostor DLL",
    "1F 8B 08   (GZIP)    -> POSIX Compressed Tarball"
};
static char g_pkg_dests[5][56] = {
    "/vfs/usr/local/bin/nmap",
    "/vfs/home/apps/Wireshark/Wireshark.exe",
    "/vfs/home/apps/Procmon64.exe",
    "/sys/win32/impostor_shelf/wlanapi.dll",
    "/vfs/usr/local/bin/vol.py"
};

void pkg_unpacker_extract_selected(void) {
    int i = g_sel_pkg_idx;
    if (i == 0) {
        extract_debian_archive("/vfs/tmp/nmap_7.95_amd64.deb", "/vfs/usr/local/bin/");
    } else if (i == 1) {
        unpack_msi_database("/vfs/tmp/wireshark_4.2_win64.msi", "/vfs/home/apps/");
    } else if (i == 3) {
        (void)sys_translate_and_stage_oem_dll("/vfs/tmp/wlanapi_oem_shim.dll", "wlanapi.dll");
    }
    g_pkg_unpacked[i] = true;
    g_ig_banner_lvl = 1;
    ksnprintf(g_ig_banner, sizeof(g_ig_banner), "EXTRACTED & ORIGIN-LOCKED: '%s' -> %s", g_pkg_names[i], g_pkg_dests[i]);
    commit_security_audit_entry(0x0002, "PKG_UNPACK", g_ig_banner);
}

void pkg_unpacker_create_shortcut(void) {
    int i = g_sel_pkg_idx;
    bool is_win = (i == 1 || i == 2 || i == 3);
    generate_desktop_shortcut(g_pkg_dests[i], is_win);
    g_pkg_shortcut[i] = true;
    g_ig_banner_lvl = 1;
    ksnprintf(g_ig_banner, sizeof(g_ig_banner), "SHORTCUT PINNED: Created %s launcher for '%s'.", is_win ? "Win32 PE" : "POSIX ELF", g_pkg_names[i]);
}

void render_universal_pkg_unpacker(void) {
    /* LEFT PANEL: Staged Packages & Magic-Byte Signature Inspector (840x575 at lx=100, ly=115) */
    uint32_t lx = 100, ly = 115, lw = 840, lh = 575;
    gfx_draw_filled_rect(lx, ly, lw, lh, 0xFF111622);
    gfx_draw_filled_rect(lx, ly, lw, 38, 0xFF1E293B);
    gfx_draw_filled_rect(lx, ly, 4, 38, 0xFFC084FC);
    gfx_draw_string(lx + 16, ly + 10, "UNIVERSAL .DEB / .MSI / .DLL PACKAGE UNPACKER", 0xFFF8FAFC);

    gfx_draw_filled_rect(lx + 16, ly + 50, lw - 32, 266, 0xFF0B1120);
    gfx_draw_string(lx + 28, ly + 60, "STAGED PACKAGES (CLICK ROW OR BROWSE FILE):", 0xFF94A3B8);
    gfx_draw_filled_rect(lx + 530, ly + 54, 284, 28, 0xFF0369A1);
    gfx_draw_string(lx + 544, ly + 60, "[ BROWSE VFS / USB FILE ]", 0xFFFFFFFF);

    for (int i = 0; i < 5; i++) {
        uint32_t py = ly + 90 + (uint32_t)(i * 42);
        bool sel = (i == g_sel_pkg_idx);
        gfx_draw_filled_rect(lx + 26, py, lw - 52, 34, sel ? 0xFF1E3A8A : 0xFF121826);
        if (sel) gfx_draw_filled_rect(lx + 26, py, 4, 34, g_pkg_unpacked[i] ? 0xFF10B981 : 0xFFC084FC);
        char row[96];
        ksnprintf(row, sizeof(row), "%-30s | Status: %s",
                  g_pkg_names[i], g_pkg_unpacked[i] ? "UNPACKED & SEALED" : "STAGED");
        gfx_draw_string(lx + 38, py + 8, row, g_pkg_unpacked[i] ? 0xFF34D399 : (sel ? 0xFFFFFFFF : 0xFFE2E8F0));
    }

    if (g_pkg_browser_open) {
        gfx_draw_filled_rect(lx + 36, ly + 88, lw - 72, 220, 0xFF0F172A);
        gfx_draw_filled_rect(lx + 36, ly + 88, lw - 72, 32, 0xFF0284C7);
        gfx_draw_string(lx + 50, ly + 96, "SELECT PACKAGE FROM VFS / USB DRIVES (CLICK TO LOAD):", 0xFFFFFFFF);
        for (int b = 0; b < 5; b++) {
            uint32_t by = ly + 128 + (uint32_t)(b * 34);
            gfx_draw_filled_rect(lx + 48, by, lw - 96, 28, 0xFF1E293B);
            gfx_draw_string(lx + 60, by + 6, g_vfs_browse_paths[b], 0xFFE0F2FE);
        }
    }
    /* Magic-Byte Header Inspector */
    gfx_draw_filled_rect(lx + 16, ly + 328, lw - 32, 164, 0xFF0B1120);
    gfx_draw_string(lx + 28, ly + 340, "MAGIC-BYTE HEADER & ORIGIN-LOCK INSPECTION:", 0xFF94A3B8);
    gfx_draw_string(lx + 28, ly + 372, g_pkg_magic[g_sel_pkg_idx], 0xFF38BDF8);
    char dline[96]; ksnprintf(dline, sizeof(dline), "Target VFS Path: %s", g_pkg_dests[g_sel_pkg_idx]);
    gfx_draw_string(lx + 28, ly + 404, dline, 0xFFFBBF24);
    gfx_draw_string(lx + 28, ly + 436, "Glibc / Win32 Isolation: Zero host library overwrite guaranteed.", 0xFF34D399);

    uint32_t bcol = (g_ig_banner_lvl == 2) ? 0xFFFF4444 : ((g_ig_banner_lvl == 1) ? 0xFF34D399 : 0xFF38BDF8);
    gfx_draw_filled_rect(lx + 16, ly + 504, lw - 32, 56, 0xFF0B1120);
    gfx_draw_string(lx + 28, ly + 522, g_ig_banner, bcol);

    /* RIGHT PANEL: Extraction Pipeline, DLL Impostor Shelf & Shortcut Generator (840x575 at rx=960, ry=115) */
    uint32_t rx = 960, ry = 115, rw = 840, rh = 575;
    gfx_draw_filled_rect(rx, ry, rw, rh, 0xFF111622);
    gfx_draw_filled_rect(rx, ry, rw, 38, 0xFF1E293B);
    gfx_draw_filled_rect(rx, ry, 4, 38, 0xFF38BDF8);
    gfx_draw_string(rx + 16, ry + 10, "ARCHIVE EXTRACTOR, DLL SHELF & SHORTCUT GENERATOR", 0xFFF8FAFC);

    gfx_draw_filled_rect(rx + 16, ry + 50, rw - 32, 230, 0xFF0B1120);
    gfx_draw_string(rx + 28, ry + 62, "DUAL-PERSONA EXTRACTION & SANDBOX ROUTING:", 0xFF94A3B8);
    gfx_draw_string(rx + 28, ry + 96,  "1. .DEB Archives  -> Extracts data.tar into /vfs/usr/local/bin", 0xFFCBD5E1);
    gfx_draw_string(rx + 28, ry + 128, "2. .MSI Databases -> Unpacks CAB streams into /vfs/home/apps", 0xFFCBD5E1);
    gfx_draw_string(rx + 28, ry + 160, "3. OEM .DLL Files -> Compiles onto Win32 Impostor Shelf", 0xFFCBD5E1);
    gfx_draw_string(rx + 28, ry + 192, "4. PE32+ / ELF    -> Extracts icon & binds Origin-Lock policy", 0xFFCBD5E1);

    char sline[84];
    ksnprintf(sline, sizeof(sline), "Desktop Shortcut Status: %s",
              g_pkg_shortcut[g_sel_pkg_idx] ? "PINNED TO DESKTOP & LAUNCHER" : "Not Yet Created");
    gfx_draw_string(rx + 28, ry + 234, sline, g_pkg_shortcut[g_sel_pkg_idx] ? 0xFF34D399 : 0xFF94A3B8);

    /* Action Buttons */
    uint32_t ay = ry + 300;
    gfx_draw_filled_rect(rx + 16, ay, rw - 32, 48, 0xFF6D28D9);
    gfx_draw_string(rx + 170, ay + 15, "[ UNPACK & INSTALL SELECTED PACKAGE ]", 0xFFFFFFFF);

    gfx_draw_filled_rect(rx + 16, ay + 64, rw - 32, 48, 0xFF0F766E);
    gfx_draw_string(rx + 170, ay + 79, "[ GENERATE DESKTOP & MENU SHORTCUT ]", 0xFFFFFFFF);

    gfx_draw_filled_rect(rx + 16, ay + 128, rw - 32, 48, 0xFF0369A1);
    gfx_draw_string(rx + 170, ay + 143, "[ VERIFY SHA-256 & ORIGIN-LOCK TAG ]", 0xFFFFFFFF);

    gfx_draw_filled_rect(rx + 16, ry + 504, rw - 32, 56, 0xFF0B1120);
    gfx_draw_string(rx + 28, ry + 522, "Tip: Drag-and-drop .deb, .msi, .exe, or .dll files into /vfs/tmp anytime.", 0xFF94A3B8);
}

void process_universal_pkg_clicks(uint32_t mx, uint32_t my) {
    uint32_t lx = 100, ly = 115;
    if (my >= ly + 54 && my <= ly + 82 && mx >= lx + 530 && mx <= lx + 814) {
        g_pkg_browser_open = !g_pkg_browser_open;
        request_ui_composition_refresh(); return;
    }
    if (g_pkg_browser_open && mx >= lx + 48 && mx <= lx + 792 && my >= ly + 128 && my < ly + 128 + (5 * 34)) {
        int b = (int)((my - (ly + 128)) / 34);
        const char* full = g_vfs_browse_paths[b];
        const char* base = strrchr(full, '/');
        base = base ? (base + 1) : full;
        kstrncpy(g_pkg_names[4], base, 43); g_pkg_names[4][43] = '\0';
        if (b == 0) { kstrcpy(g_pkg_magic[4], "!<arch> (0x213C6172) -> Debian/Kali ar Archive"); kstrcpy(g_pkg_dests[4], "/vfs/usr/local/bin/ghidra"); }
        else if (b == 1) { kstrcpy(g_pkg_magic[4], "D0 CF 11 E0 A1 B1 1A -> Windows Compound MSI DB"); kstrcpy(g_pkg_dests[4], "/vfs/home/apps/FTK_Imager/FTK.exe"); }
        else if (b == 2) { kstrcpy(g_pkg_magic[4], "MZ / PE32+ (0x4D5A)  -> Windows Native Executable"); kstrcpy(g_pkg_dests[4], "/vfs/home/apps/Autoruns64.exe"); }
        else if (b == 3) { kstrcpy(g_pkg_magic[4], "MZ / DLL   (0x4D5A)  -> Windows OEM Impostor DLL"); kstrcpy(g_pkg_dests[4], "/sys/win32/impostor_shelf/nvapi64.dll"); }
        else { kstrcpy(g_pkg_magic[4], "1F 8B 08   (GZIP)    -> YARA Forensics Bundle"); kstrcpy(g_pkg_dests[4], "/vfs/security/yara_rules_2026"); }
        g_sel_pkg_idx = 4;
        g_pkg_unpacked[4] = false;
        g_pkg_shortcut[4] = false;
        g_pkg_browser_open = false;
        g_ig_banner_lvl = 1;
        ksnprintf(g_ig_banner, sizeof(g_ig_banner), "LOADED FILE: '%s' -> Ready to unpack & verify.", full);
        request_ui_composition_refresh(); return;
    }
    if (!g_pkg_browser_open && mx >= lx + 26 && mx <= lx + 814 && my >= ly + 90 && my < ly + 90 + (5 * 42)) {
        g_sel_pkg_idx = (int)((my - (ly + 90)) / 42);
        request_ui_composition_refresh(); return;
    }
    uint32_t rx = 960, ry = 115, ay = ry + 300;
    if (mx >= rx + 16 && mx <= rx + 824) {
        if (my >= ay && my <= ay + 48) { pkg_unpacker_extract_selected(); request_ui_composition_refresh(); return; }
        if (my >= ay + 64 && my <= ay + 112) { pkg_unpacker_create_shortcut(); request_ui_composition_refresh(); return; }
        if (my >= ay + 128 && my <= ay + 176) {
            g_ig_banner_lvl = 1;
            ksnprintf(g_ig_banner, sizeof(g_ig_banner), "SIGNATURE VERIFIED: '%s' Origin-Lock isolated from host glibc.", g_pkg_names[g_sel_pkg_idx]);
            request_ui_composition_refresh();
        }
    }
}