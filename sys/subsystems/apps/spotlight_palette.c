#include "spotlight_palette.h"
#include "window_manager.h"
#include "panel_manager.h"
#include "kstring.h"

extern void gfx_draw_filled_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
extern void gfx_draw_string(uint32_t x, uint32_t y, const char* text, uint32_t color);
extern void cockpit_set_view(int v);
extern void cockpit_cycle_icon_theme(void);
extern void cockpit_load_theme_file(const char* vfs_path);
extern void dp_shell_run_command(const char* cmd);
extern void lock_system_display(void);

typedef struct {
    const char* category; /* "MODULE", "VFS FILE", "SETTING", "SHELL" */
    const char* title;
    const char* subtitle;
    uint32_t    accent;
    int         act_type; /* 0=cockpit_view, 1=vfs_view, 2=setting, 3=shell_cmd, 4=win_spawn */
    int         act_arg;
} SpotlightItem;

static const SpotlightItem g_sp_items[] = {
    { "MODULE",   "1. Ethernet, WireGuard VPN & TCP Tarpit",      "Configure NICs, tun0 10.0.0.1 & DNS Guard",       0xFF38BDF8, 0, 2 },
    { "MODULE",   "2. Wireless & Isolated Bluetooth Shield",      "Scan Wi-Fi radios & hardware Mic Kill-Switch",   0xFF2DD4BF, 0, 3 },
    { "MODULE",   "3. Cryptography & Hardware Keyring",           "Seal AES-256-XTS Slot 10 & Vault Keys",          0xFFC084FC, 0, 4 },
    { "MODULE",   "4. Firewall Rules, Port Auditor & HIPS",       "Live socket auditor & YARA/HIPS rules",          0xFFFB7185, 0, 5 },
    { "MODULE",   "5. Dual-Persona Command Shell (510+ Cmds)",    "Linux POSIX + Win32 NT Command Environment",     0xFF34D399, 0, 6 },
    { "MODULE",   "6. Octopi Package Center & Origin-Lock",       "Isolated .deb/.pkg & Ring 3 Driver Wrapper",     0xFFFBBF24, 0, 7 },
    { "MODULE",   "7. Sandboxed VFS File Explorer (Dolphin)",     "Browse /home/operator, AES Overlay & Trash",     0xFF60A5FA, 0, 8 },
    { "MODULE",   "8. Secure Policy & YAML Editor",               "Atomic config save with Ed25519 signature",      0xFFA78BFA, 0, 9 },
    { "MODULE",   "9. Zero-Telemetry Encrypted Tunnel Chat",      "X25519 + ChaCha20-Poly1305 E2E Messaging",       0xFF22D3EE, 0, 10 },
    { "MODULE",   "10. Global Timezone & Stratum-2 NTP Map",      "World timezone selector & RTC clock sync",       0xFF2DD4BF, 0, 11 },
    { "MODULE",   "11. Users, RBAC & Lockdown Policy",            "UID 5000/5001 privileges & auto-lock timer",     0xFFFACC15, 0, 12 },
    { "MODULE",   "12. Telemetry Dials & SSD Shadow Backup",      "16-core CPU, PMM RAM, Watchdog & Snapshots",     0xFF818CF8, 0, 13 },
    { "MODULE",   "13. Power, Login Wallpaper & Screensaver",     "ACPI S3/S4 sleep & Matrix/Starfield saver",      0xFFFBBF24, 0, 14 },
    { "MODULE",   "14. Input, Pointer & Global Themes Studio",    "Cursor size, travel speed & OOB asset loader",   0xFF38BDF8, 0, 15 },
    { "MODULE",   "15. Audit Logs & TLS 1.3 SIEM Forwarder",      "Tamper-evident Ring 0 ledger & SIEM export",     0xFFFB7185, 0, 16 },
    { "MODULE",   "16. Storage Pools, RAID Mirrors & SMART",      "PCIe NVMe, AHCI SATA & ZFS/RAID health",         0xFF34D399, 0, 17 },
    { "MODULE",   "17. PipeWire Audio & Mic Kill-Switch",         "48kHz HDA graph, volume & mic privacy cut",      0xFF22D3EE, 0, 18 },
    { "MODULE",   "18. Bare-Metal UEFI Installer Wizard",         "16GB RAM gate & GPT dual-persona deployment",    0xFF10B981, 0, 19 },
    { "MODULE",   "19. Universal .deb / .msi / .dll Unpacker",    "Extract archives & bind Origin-Lock tags",       0xFFC084FC, 0, 20 },
    { "MODULE",   "20. USB4 / Thunderbolt & Port Guard",          "xHCI DMA isolation & per-port VBUS kill",        0xFF2DD4BF, 0, 21 },
    { "MODULE",   "21. Context Function Library (408 Actions)",   "System-wide right-click menu & custom hooks",    0xFF10B981, 0, 22 },
    { "VFS FILE", "/home/operator/incident_report.pdf",           "Sandboxed VFS Document (412 KB | Read-Only)",    0xFF60A5FA, 1, 8 },
    { "VFS FILE", "/home/operator/security_policy.yaml",          "Ring 0 Hardened Policy (Open in YAML Editor)",   0xFFA78BFA, 1, 9 },
    { "VFS FILE", "/var/log/telemetry.json",                      "Signed Hardware & PMM Telemetry Snapshot",       0xFF38BDF8, 1, 16 },
    { "VFS FILE", "/vfs/themes/obsidian.theme",                   "Candy/Sweet Obsidian Vector Icon Theme",         0xFF2DD4BF, 2, 1 },
    { "SETTING",  "Tile All Windows in Active Workspace",         "Auto-arrange floating windows into clean grid",  0xFF38BDF8, 2, 2 },
    { "SETTING",  "Cycle Global Candy/Sweet Icon Theme",          "Switch between 6 built-in vector icon palettes", 0xFFFBBF24, 2, 3 },
    { "SETTING",  "Lock Screen & Scrub Volatile RAM",             "Engage Ring 0 lockscreen immediately",           0xFFFB7185, 2, 4 },
    { "SHELL",    "uname -a  (Kernel & SMP Architecture)",        "Run in Dual-Persona Command Shell",              0xFF34D399, 3, 0 },
    { "SHELL",    "ps aux    (Ring 3 Isolated Enclaves)",         "Inspect active POSIX & Win32 processes",         0xFF34D399, 3, 1 },
    { "SHELL",    "netstat -tuln (Loopback & Tunnel Sockets)",    "Run socket audit in Dual-Persona Shell",         0xFF34D399, 3, 2 }
};

#define SP_TOTAL_ITEMS ((int)(sizeof(g_sp_items) / sizeof(g_sp_items[0])))

static bool g_sp_open = false;
static char g_sp_query[48] = "";
static int  g_sp_qlen = 0;
static int  g_sp_sel = 0;
static int  g_sp_matches[8];
static int  g_sp_match_cnt = 0;
static bool g_sp_prev_lbtn = false;

static char sp_lower(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }

static int sp_fuzzy_score(const char* query, const char* title, const char* cat) {
    if (!query || !query[0]) return 100;
    /* Substring match gets highest score */
    for (int i = 0; title[i]; i++) {
        int j = 0;
        while (query[j] && title[i + j] && sp_lower(query[j]) == sp_lower(title[i + j])) j++;
        if (!query[j]) return 200 - i;
    }
    for (int i = 0; cat[i]; i++) {
        int j = 0;
        while (query[j] && cat[i + j] && sp_lower(query[j]) == sp_lower(cat[i + j])) j++;
        if (!query[j]) return 160;
    }
    /* Subsequence fuzzy match (e.g. "vpn", "usb", "cfg", "ntp") */
    int qi = 0;
    for (int i = 0; title[i] && query[qi]; i++) {
        if (sp_lower(title[i]) == sp_lower(query[qi])) qi++;
    }
    return (!query[qi]) ? (120 - qi) : 0;
}

static void sp_rebuild_matches(void) {
    int scores[8];
    g_sp_match_cnt = 0;
    for (int i = 0; i < SP_TOTAL_ITEMS; i++) {
        int sc = sp_fuzzy_score(g_sp_query, g_sp_items[i].title, g_sp_items[i].category);
        if (sc <= 0) continue;
        int pos = g_sp_match_cnt;
        while (pos > 0 && scores[pos - 1] < sc) {
            if (pos < 8) { scores[pos] = scores[pos - 1]; g_sp_matches[pos] = g_sp_matches[pos - 1]; }
            pos--;
        }
        if (pos < 8) { scores[pos] = sc; g_sp_matches[pos] = i; if (g_sp_match_cnt < 8) g_sp_match_cnt++; }
    }
    if (g_sp_sel >= g_sp_match_cnt) g_sp_sel = (g_sp_match_cnt > 0) ? (g_sp_match_cnt - 1) : 0;
}
static void sp_execute_selected(void) {
    if (g_sp_match_cnt <= 0 || g_sp_sel < 0 || g_sp_sel >= g_sp_match_cnt) { g_sp_open = false; return; }
    const SpotlightItem* it = &g_sp_items[g_sp_matches[g_sp_sel]];
    g_sp_open = false;
    pm_push_notification("Spotlight Action", it->title, it->accent);

    if (it->act_type == 0 || it->act_type == 1) {
        cockpit_set_view(it->act_arg);
    } else if (it->act_type == 2) {
        if (it->act_arg == 1) cockpit_load_theme_file("/vfs/themes/obsidian.theme");
        else if (it->act_arg == 2) wm_tile_workspace();
        else if (it->act_arg == 3) cockpit_cycle_icon_theme();
        else if (it->act_arg == 4) lock_system_display();
    } else if (it->act_type == 3) {
        cockpit_set_view(6);
        const char* cmds[3] = { "uname -a", "ps aux", "netstat -tuln" };
        dp_shell_run_command(cmds[it->act_arg % 3]);
    }
}

void spotlight_toggle(void) {
    g_sp_open = !g_sp_open;
    if (g_sp_open) { g_sp_query[0] = 0; g_sp_qlen = 0; g_sp_sel = 0; sp_rebuild_matches(); }
}

bool spotlight_is_open(void) { return g_sp_open; }

void spotlight_render_overlay(void) {
    if (!g_sp_open) return;
    uint32_t bx = 540, by = 180, bw = 840, bh = 540;

    /* Backdrop & Frosted-Glass Spotlight Card */
    gfx_draw_filled_rect(bx - 6, by - 6, bw + 12, bh + 12, 0x88000000);
    gfx_draw_filled_rect(bx, by, bw, bh, 0xF50B1526);
    gfx_draw_filled_rect(bx, by, bw, 3,  0xFF38BDF8);
    gfx_draw_string(bx + 22, by + 14, "SPOTLIGHT COMMAND PALETTE  (Ctrl+Space  |  Up/Down + Enter  |  Esc)", 0xFF38BDF8);

    /* Live Fuzzy Search Input Box */
    gfx_draw_filled_rect(bx + 20, by + 46, bw - 40, 48, 0xFF111827);
    gfx_draw_filled_rect(bx + 20, by + 92, bw - 40, 2,  0xFF38BDF8);
    char qline[72];
    ksnprintf(qline, sizeof(qline), ">  %s_", g_sp_query[0] ? g_sp_query : "Type to fuzzy-search modules, VFS files, settings, or shell...");
    gfx_draw_string(bx + 36, by + 61, qline, g_sp_query[0] ? 0xFFFFFFFF : 0xFF64748B);

    /* Top 7 Ranked Fuzzy Matches */
    int show = (g_sp_match_cnt > 7) ? 7 : g_sp_match_cnt;
    if (show == 0) {
        gfx_draw_string(bx + 36, by + 130, "No matching modules, files, or commands.", 0xFF94A3B8);
    }
    for (int r = 0; r < show; r++) {
        const SpotlightItem* it = &g_sp_items[g_sp_matches[r]];
        uint32_t ry = by + 110U + (uint32_t)(r * 56U);
        bool sel = (r == g_sp_sel);
        gfx_draw_filled_rect(bx + 20, ry, bw - 40, 50, sel ? 0xCC1E3A8A : 0x771E293B);
        if (sel) gfx_draw_filled_rect(bx + 20, ry, 4, 50, it->accent);

        /* Category Pill */
        gfx_draw_filled_rect(bx + 32, ry + 11, 108, 28, 0xFF0F172A);
        gfx_draw_string(bx + 42, ry + 17, it->category, it->accent);

        /* Title & Subtitle */
        gfx_draw_string(bx + 154, ry + 7,  it->title,    sel ? 0xFFFFFFFF : 0xFFE2E8F0);
        gfx_draw_string(bx + 154, ry + 28, it->subtitle, sel ? 0xFFBAE6FD : 0xFF94A3B8);
    }
}

bool spotlight_handle_key(uint8_t sc, char ch) {
    if (!g_sp_open) return false;
    if (sc == 0x01) { g_sp_open = false; return true; } /* Esc */
    if (sc == 0x48) { if (g_sp_sel > 0) g_sp_sel--; return true; } /* Up */
    if (sc == 0x50) { if (g_sp_sel + 1 < g_sp_match_cnt && g_sp_sel < 6) g_sp_sel++; return true; } /* Down */
    if (ch == '\n' || sc == 0x1C) { sp_execute_selected(); return true; } /* Enter */
    if (ch == '\b' || sc == 0x0E) {
        if (g_sp_qlen > 0) { g_sp_query[--g_sp_qlen] = 0; g_sp_sel = 0; sp_rebuild_matches(); }
        return true;
    }
    if (ch >= 32 && ch <= 126 && g_sp_qlen < 42) {
        g_sp_query[g_sp_qlen++] = ch; g_sp_query[g_sp_qlen] = 0;
        g_sp_sel = 0; sp_rebuild_matches();
        return true;
    }
    return true;
}

bool spotlight_handle_mouse(int32_t mx, int32_t my, bool lbtn) {
    bool pressed = (lbtn && !g_sp_prev_lbtn);
    g_sp_prev_lbtn = lbtn;
    if (!g_sp_open || !pressed) return false;

    int32_t bx = 540, by = 180, bw = 840, bh = 540;
    if (mx < bx || mx > bx + bw || my < by || my > by + bh) { g_sp_open = false; return true; }
    int show = (g_sp_match_cnt > 7) ? 7 : g_sp_match_cnt;
    for (int r = 0; r < show; r++) {
        int32_t ry = by + 110 + r * 56;
        if (my >= ry && my <= ry + 50) { g_sp_sel = r; sp_execute_selected(); return true; }
    }
    return true;
}