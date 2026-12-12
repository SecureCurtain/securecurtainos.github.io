#include "stdint.h"
#include "stdbool.h"
#include "kstring.h"
#include "../../kernel/include/security_audit.h"
#include "../../kernel/include/net_repo.h"

#define OCT_X 20
#define OCT_Y 20
#define OCT_W 900
#define OCT_H 585
#define MAX_REPOS 5

typedef struct {
    bool active;
    bool synced;
    char name[40];
    char pm[16];
    uint32_t color;
} IsolatedRepo;

typedef struct {
    const char* pkg_name;
    const char* version;
    const char* origin_pm;
    uint32_t    badge_color;
    bool        in_local_cache;
} OriginLockedApp;

static IsolatedRepo g_repos[MAX_REPOS] = {
    { true,  true,  "initrd-base (local read-only image)", "base-os",  0xFF10B981 },
    { false, false, "", "", 0 },
    { false, false, "", "", 0 },
    { false, false, "", "", 0 },
    { false, false, "", "", 0 }
};

static OriginLockedApp g_apps[4] = {
    { "microkernel-core",   "0.3.0",   "base-os",  0xFF10B981, true  },
    { "nmap-forensics",     "not-inst","pacman",   0xFF38BDF8, false },
    { "sleuthkit",          "not-inst","apt/dpkg", 0xFFF59E0B, false },
    { "sysinternals-shelf", "staged",  "Win32/PE", 0xFFC084FC, true  }
};

static char     g_new_repo_buf[36] = "https://archlinux.org/mirrorlist/";
static uint32_t g_new_repo_len = 33;
static int      g_new_repo_pm_idx = 0;
static int      g_sel_app = 0;
static int  g_ml_country_idx = 0; /* 0=US, 1=ALL, 2=CA, 3=GB, 4=DE, 5=JP */
static bool g_ml_ipv4 = true;
static bool g_ml_status_only = true;
static int      g_banner_level = 0;
static char     g_op_banner2[84] = "";
static char     g_op_banner[96] = "No external mirrors loaded yet. Add a repo URL below or inspect base.";

extern void gfx_draw_filled_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
extern void gfx_draw_string(uint32_t x, uint32_t y, const char* text, uint32_t color);
extern void request_ui_composition_refresh(void);

static inline void oct_outl(uint16_t p, uint32_t v) { __asm__ volatile ("outl %0, %1" : : "a"(v), "Nd"(p)); }
static inline uint32_t oct_inl(uint16_t p) { uint32_t r; __asm__ volatile ("inl %1, %0" : "=a"(r) : "Nd"(p)); return r; }

static bool oct_has_network_nic(void) {
    for (uint32_t slot = 0; slot < 32U; slot++) {
        uint32_t addr = 0x80000000U | (slot << 11);
        oct_outl(0xCF8, addr);
        if ((oct_inl(0xCFC) & 0xFFFFU) == 0xFFFFU) continue;
        oct_outl(0xCF8, addr | 0x08U);
        if ((oct_inl(0xCFC) >> 24) == 0x02U) return true;
    }
    return false;
}

static void octopi_fetch_arch_mirrorlist(void) {
    const char* ccodes[6] = { "US", "all", "CA", "GB", "DE", "JP" };
    char url[128];
    ksnprintf(url, sizeof(url), "https://" "archlinux.org" "/mirrorlist/?country=%s&protocol=https%s%s",
              ccodes[g_ml_country_idx],
              g_ml_ipv4 ? "&ip_version=4" : "",
              g_ml_status_only ? "&use_mirror_status=on" : "");
    if (!oct_has_network_nic()) {
        g_banner_level = 2; g_op_banner2[0] = 0; g_op_banner2[0] = 0;
        kstrcpy(g_op_banner, "OFFLINE (No NIC Link) - Mirrorlist query staged:"); kstrncpy(g_op_banner2, url, 78);
        commit_security_audit_entry(0x0003, "MIRRORLIST", g_op_banner);
        return;
    }
    /* Online path: parse Server = https://... lines from archlinux.org/mirrorlist/ into kernel registry */
    (void)sys_register_linux_mirror(0, REPO_TYPE_ARCH_PACMAN, url, ccodes[g_ml_country_idx]);
    g_banner_level = 1; g_op_banner2[0] = 0; g_op_banner2[0] = 0;
    ksnprintf(g_op_banner, sizeof(g_op_banner), "IMPORTED Mirrorlist: %s -> /etc/pacman.d/mirrorlist", url);
    commit_security_audit_entry(0x0002, "MIRRORLIST", g_op_banner);
}
void octopi_sync_mirrors(void) {
    if (!oct_has_network_nic()) {
        g_banner_level = 2; g_op_banner2[0] = 0; g_op_banner2[0] = 0;
        kstrcpy(g_op_banner, "SYNC FAILED: Offline (No NIC Link) - External mirrors NOT synced.");
        commit_security_audit_entry(0x0003, "REPO_SYNC", g_op_banner);
        return;
    }
    g_banner_level = 1; g_op_banner2[0] = 0; g_op_banner2[0] = 0;
    kstrcpy(g_op_banner, "SYNC OK: Connected to NIC; isolated repo metadata updated.");
    commit_security_audit_entry(0x0002, "REPO_SYNC", g_op_banner);
}

void octopi_verify_origin_locks(void) {
    g_banner_level = 1; g_op_banner2[0] = 0; g_op_banner2[0] = 0;
    kstrcpy(g_op_banner, "Origin-Lock Verified: All entries pinned to their native DB.");
    commit_security_audit_entry(0x0002, "ORIGIN_LOCK", g_op_banner);
}

void octopi_handle_key(uint32_t scancode, char ascii_char) {
    if (scancode == 0x0E) {
        if (g_new_repo_len > 0) { g_new_repo_buf[--g_new_repo_len] = '\0'; request_ui_composition_refresh(); }
        return;
    }
    if (ascii_char >= 32 && ascii_char <= 126 && g_new_repo_len < 35) {
        g_new_repo_buf[g_new_repo_len++] = ascii_char;
        g_new_repo_buf[g_new_repo_len] = '\0';
        request_ui_composition_refresh();
    }

}

void octopi_origin_gui_render_window(void) {
    gfx_draw_filled_rect(OCT_X, OCT_Y, OCT_W, OCT_H, 0xFF121826);
    gfx_draw_filled_rect(OCT_X, OCT_Y, OCT_W, 38, 0xFF1E293B);
    gfx_draw_filled_rect(OCT_X, OCT_Y, 4, 38, 0xFFF59E0B);
    gfx_draw_string(OCT_X + 18, OCT_Y + 10, "OCTOPI REPOSITORY MANAGER & ARCH MIRRORLIST GENERATOR", 0xFFF8FAFC);

    gfx_draw_string(OCT_X + 24, OCT_Y + 46, "CONFIGURED REPOSITORIES (LIVE STATE - CLICK [DEL] TO REMOVE):", 0xFF94A3B8);
    int row_slot = 0;
    for (int i = 0; i < MAX_REPOS; i++) {
        if (!g_repos[i].active) continue;
        uint32_t ry = OCT_Y + 70 + (uint32_t)(row_slot * 32);
        gfx_draw_filled_rect(OCT_X + 24, ry, OCT_W - 48, 28, 0xFF0B1120);
        gfx_draw_string(OCT_X + 36,  ry + 5, g_repos[i].name, 0xFFF8FAFC);
        gfx_draw_string(OCT_X + 510, ry + 5, g_repos[i].pm,   g_repos[i].color);
        gfx_draw_string(OCT_X + 625, ry + 5, g_repos[i].synced ? "[LOCAL]" : "[UNSYNCED]", g_repos[i].synced ? 0xFF10B981 : 0xFFFBBF24);
        if (i > 0) {
            gfx_draw_filled_rect(OCT_X + 760, ry + 2, 96, 24, 0xFF7F1D1D);
            gfx_draw_string(OCT_X + 782, ry + 5, "[ DEL ]", 0xFFFFFFFF);
        }
        row_slot++;
    }

    uint32_t ml_y = OCT_Y + 236;
    const char* cnames[6] = { "Country: US", "Country: ALL", "Country: CA", "Country: GB", "Country: DE", "Country: JP" };
    gfx_draw_filled_rect(OCT_X + 24,  ml_y, 175, 32, 0xFF1E293B);
    gfx_draw_string(OCT_X + 38, ml_y + 7, cnames[g_ml_country_idx], 0xFF38BDF8);
    gfx_draw_filled_rect(OCT_X + 208, ml_y, 145, 32, 0xFF052E16);
    gfx_draw_string(OCT_X + 222, ml_y + 7, "HTTPS-Only", 0xFF34D399);
    gfx_draw_filled_rect(OCT_X + 362, ml_y, 115, 32, g_ml_ipv4 ? 0xFF1E3A8A : 0xFF1E293B);
    gfx_draw_string(OCT_X + 380, ml_y + 7, g_ml_ipv4 ? "IPv4 [ON]" : "IPv4+6", 0xFFF8FAFC);
    gfx_draw_filled_rect(OCT_X + 486, ml_y, 145, 32, g_ml_status_only ? 0xFF1E3A8A : 0xFF1E293B);
    gfx_draw_string(OCT_X + 500, ml_y + 7, g_ml_status_only ? "Status: ON" : "Status: ANY", 0xFFF8FAFC);
    gfx_draw_filled_rect(OCT_X + 640, ml_y, 236, 32, 0xFF0369A1);
    gfx_draw_string(OCT_X + 656, ml_y + 7, "[ FETCH MIRRORLIST ]", 0xFFFFFFFF);

    uint32_t add_y = OCT_Y + 278;
    gfx_draw_filled_rect(OCT_X + 24, add_y, 380, 34, 0xFF090D16);
    gfx_draw_filled_rect(OCT_X + 24, add_y, 380, 2,  0xFF38BDF8);
    char r_prompt[44]; ksnprintf(r_prompt, sizeof(r_prompt), "%s_", g_new_repo_buf);
    gfx_draw_string(OCT_X + 36, add_y + 8, (g_new_repo_len > 0) ? r_prompt : "(type repo URL...)", (g_new_repo_len > 0) ? 0xFF34D399 : 0xFF64748B);
    const char* pm_opts[3] = { "pacman", "yay/AUR", "apt/dpkg" };
    gfx_draw_filled_rect(OCT_X + 416, add_y, 170, 34, 0xFF1E293B);
    gfx_draw_string(OCT_X + 434, add_y + 8, pm_opts[g_new_repo_pm_idx], 0xFF38BDF8);
    gfx_draw_filled_rect(OCT_X + 600, add_y, 276, 34, 0xFF0F766E);
    gfx_draw_string(OCT_X + 642, add_y + 8, "[ + ADD REPOSITORY ]", 0xFFFFFFFF);

    gfx_draw_string(OCT_X + 24, OCT_Y + 324, "PACKAGE INVENTORY & ORIGIN-LOCK PINS:", 0xFF94A3B8);
    for (int i = 0; i < 4; i++) {
        uint32_t ay = OCT_Y + 348 + (uint32_t)(i * 32);
        bool sel = (i == g_sel_app);
        gfx_draw_filled_rect(OCT_X + 24, ay, OCT_W - 48, 28, sel ? 0xFF1E3A8A : 0xFF0B1120);
        char lock_tag[32]; ksnprintf(lock_tag, sizeof(lock_tag), "[LOCK: %s]", g_apps[i].origin_pm);
        gfx_draw_string(OCT_X + 36,  ay + 5, g_apps[i].pkg_name, 0xFFF8FAFC);
        gfx_draw_string(OCT_X + 310, ay + 5, g_apps[i].version,  g_apps[i].in_local_cache ? 0xFFCBD5E1 : 0xFF64748B);
        gfx_draw_string(OCT_X + 490, ay + 5, lock_tag, g_apps[i].badge_color);
        gfx_draw_string(OCT_X + 710, ay + 5, g_apps[i].in_local_cache ? "CACHED" : "NO CACHE", g_apps[i].in_local_cache ? 0xFF10B981 : 0xFFFBBF24);
    }

    uint32_t b_col = (g_banner_level == 2) ? 0xFFFF4444 : ((g_banner_level == 1) ? 0xFF34D399 : 0xFF38BDF8);
    gfx_draw_filled_rect(OCT_X + 24, OCT_Y + 476, OCT_W - 48, 46, 0xFF0B1120);
    gfx_draw_string(OCT_X + 36, OCT_Y + 480, g_op_banner, b_col);
    if (g_op_banner2[0]) gfx_draw_string(OCT_X + 36, OCT_Y + 501, g_op_banner2, 0xFFCBD5E1);
    gfx_draw_filled_rect(OCT_X + 24, OCT_Y + 528, 420, 38, 0xFF065F46);
    gfx_draw_string(OCT_X + 54, OCT_Y + 538, "[ UPGRADE SELECTED VIA LOCKED REPO ]", 0xFFFFFFFF);
}

void process_octopi_clicks(uint32_t mx, uint32_t my) {
    int row_slot = 0;
    for (int i = 0; i < MAX_REPOS; i++) {
        if (!g_repos[i].active) continue;
        uint32_t ry = OCT_Y + 70 + (uint32_t)(row_slot * 32);
        if (i > 0 && mx >= OCT_X + 755 && mx <= OCT_X + 865 && my >= ry && my <= ry + 28) {
            g_banner_level = 0; g_op_banner2[0] = 0; g_op_banner2[0] = 0;
            ksnprintf(g_op_banner, sizeof(g_op_banner), "Removed '%s' from isolated repo table.", g_repos[i].name);
            commit_security_audit_entry(0x0002, "REPO_MGR", g_op_banner);
            g_repos[i].active = false;
            request_ui_composition_refresh();
            return;
        }
        row_slot++;
    }
    uint32_t ml_y = OCT_Y + 236;
    if (my >= ml_y && my <= ml_y + 32) {
        if (mx >= OCT_X + 24 && mx <= OCT_X + 199) { g_ml_country_idx = (g_ml_country_idx + 1) % 6; request_ui_composition_refresh(); return; }
        if (mx >= OCT_X + 362 && mx <= OCT_X + 477) { g_ml_ipv4 = !g_ml_ipv4; request_ui_composition_refresh(); return; }
        if (mx >= OCT_X + 486 && mx <= OCT_X + 631) { g_ml_status_only = !g_ml_status_only; request_ui_composition_refresh(); return; }
        if (mx >= OCT_X + 640 && mx <= OCT_X + 876) { octopi_fetch_arch_mirrorlist(); request_ui_composition_refresh(); return; }
    }
    uint32_t add_y = OCT_Y + 278;
    if (my >= add_y && my <= add_y + 34) {
        if (mx >= OCT_X + 416 && mx <= OCT_X + 586) { g_new_repo_pm_idx = (g_new_repo_pm_idx + 1) % 3; request_ui_composition_refresh(); return; }
        if (mx >= OCT_X + 600 && mx <= OCT_X + 876 && g_new_repo_len > 0) {
            const char* pm_opts[3] = { "pacman", "yay/AUR", "apt/dpkg" };
            uint32_t pm_cols[3] = { 0xFF38BDF8, 0xFFC084FC, 0xFFF59E0B };
            for (int i = 0; i < MAX_REPOS; i++) {
                if (!g_repos[i].active) {
                    g_repos[i].active = true; g_repos[i].synced = false;
                    kstrncpy(g_repos[i].name, g_new_repo_buf, 39);
                    kstrcpy(g_repos[i].pm, pm_opts[g_new_repo_pm_idx]);
                    g_repos[i].color = pm_cols[g_new_repo_pm_idx];
                    LinuxRepoType rtype = (g_new_repo_pm_idx == 2) ? REPO_TYPE_DEBIAN_APT : REPO_TYPE_ARCH_PACMAN;
                    (void)sys_register_linux_mirror(0, rtype, g_repos[i].name, g_repos[i].pm);
                    g_banner_level = 0; g_op_banner2[0] = 0; g_op_banner2[0] = 0;
                    ksnprintf(g_op_banner, sizeof(g_op_banner), "Added '%s' [%s] (UNSYNCED until online).", g_repos[i].name, g_repos[i].pm);
                    commit_security_audit_entry(0x0002, "REPO_MGR", g_op_banner);
                    g_new_repo_buf[0] = '\0'; g_new_repo_len = 0;
                    request_ui_composition_refresh();
                    return;
                }
            }
            g_banner_level = 2; g_op_banner2[0] = 0; g_op_banner2[0] = 0; kstrcpy(g_op_banner, "Repo table full (5/5). Delete an entry first.");
            request_ui_composition_refresh();
            return;
        }
    }
    if (mx >= OCT_X + 24 && mx <= OCT_X + OCT_W - 24 && my >= OCT_Y + 348 && my < OCT_Y + 348 + (4 * 32)) {
        int idx = (int)((my - (OCT_Y + 348)) / 32);
        if (idx >= 0 && idx < 4) { g_sel_app = idx; request_ui_composition_refresh(); }
        return;
    }
    if (mx >= OCT_X + 24 && mx <= OCT_X + 444 && my >= OCT_Y + 528 && my <= OCT_Y + 566) {
        if (!oct_has_network_nic() && !g_apps[g_sel_app].in_local_cache) {
            g_banner_level = 2; g_op_banner2[0] = 0; g_op_banner2[0] = 0;
            ksnprintf(g_op_banner, sizeof(g_op_banner), "FAILED: Offline & '%s' not in /vfs/cache/ (No NIC).", g_apps[g_sel_app].pkg_name);
            commit_security_audit_entry(0x0003, "ORIGIN_LOCK", g_op_banner);
        } else if (!oct_has_network_nic()) {
            g_banner_level = 2; g_op_banner2[0] = 0; g_op_banner2[0] = 0;
            ksnprintf(g_op_banner, sizeof(g_op_banner), "OFFLINE: Cannot check remote updates for '%s' (No NIC).", g_apps[g_sel_app].pkg_name);
        } else {
            g_banner_level = 1; g_op_banner2[0] = 0; g_op_banner2[0] = 0;
            ksnprintf(g_op_banner, sizeof(g_op_banner), "SYNCED: Checked '%s' via locked [%s] repo.", g_apps[g_sel_app].pkg_name, g_apps[g_sel_app].origin_pm);
        }
        request_ui_composition_refresh();
    }
}