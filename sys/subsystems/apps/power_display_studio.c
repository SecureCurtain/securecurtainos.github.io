#include "../js_runtime/sc_js_runtime.h"
#include "../../kernel/include/security_audit.h"
#include "../lockscreen/lock_screen.h"
#include "kstring.h"
#include "stdbool.h"
#include "stdint.h"

extern void gfx_draw_filled_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
extern void gfx_draw_string(uint32_t x, uint32_t y, const char* text, uint32_t color);
extern PowerConfig g_pm_settings;
extern void lock_system_display(void);
extern void request_ui_composition_refresh(void);
extern int32_t sys_power_management(uint32_t state);
extern uint64_t get_system_uptime_ms(void);
extern void cockpit_set_view(int v);

static int      g_cpu_gov_idx      = 0;
static int      g_right_tab        = 0; /* 0=Splash Screens, 1=Login Screen, 2=Lock Screen, 3=Screensavers */
static int      g_boot_splash_idx  = 0;
static int      g_post_splash_idx  = 0;
static bool     g_silent_boot      = true;
static int      g_login_bg_idx     = 0;
static int      g_lock_bg_idx      = 1;
static bool     g_lock_show_clock  = true;
static int      g_ss_mode_idx      = 0; /* 0=Tux vs Butterfly, 1=Matrix, 2=Starfield, 3=OLED, 4=Custom BMP */
static uint32_t g_ss_timeout_mins  = 5;
static bool     g_ss_lock_on_wake  = true;
static bool     g_ss_preview_live  = false;
static int      g_pd_banner_lvl    = 0;
static char     g_pd_banner[96]    = "Configure Boot/Login Splash Screens, Wallpapers, Screensavers, or jump to Themes.";

void init_power_display_studio(void) {
    if (g_pm_settings.minutes_to_lock == 0) {
        g_pm_settings.minutes_to_lock = 15;
        g_pm_settings.minutes_to_sleep = 30;
        g_pm_settings.minutes_to_hybrid = 60;
        g_pm_settings.minutes_to_hibernate = 120;
        g_pm_settings.minutes_to_poweroff = 240;
    }
    g_ss_preview_live = false;
}

void power_studio_apply_defaults(void) {
    g_pm_settings.minutes_to_lock = 15;
    g_pm_settings.minutes_to_sleep = 30;
    g_pm_settings.minutes_to_hybrid = 60;
    g_pm_settings.minutes_to_hibernate = 120;
    g_pm_settings.minutes_to_poweroff = 240;
    g_ss_timeout_mins = 5;
    g_ss_lock_on_wake = true;
    g_pd_banner_lvl = 1;
    kstrcpy(g_pd_banner, "APPLIED HARDENED PROFILE: 15m Lock, 30m S3 Sleep, 120m Hibernate, 5m Screensaver.");
    commit_security_audit_entry(0x0002, "POWER_POLICY", g_pd_banner);
}

void render_power_display_studio(void) {
    if (g_pm_settings.minutes_to_lock == 0) init_power_display_studio();

    /* LEFT PANEL: ACPI Power, Sleep (S3/S4) & Inactivity Guard */
    uint32_t lx = 100, ly = 115, lw = 780, lh = 575;
    gfx_draw_filled_rect(lx, ly, lw, lh, 0xFF111622);
    gfx_draw_filled_rect(lx, ly, lw, 38, 0xFF1E293B);
    gfx_draw_filled_rect(lx, ly, 4, 38, 0xFFFBBF24);
    gfx_draw_string(lx + 16, ly + 10, "ACPI POWER, SLEEP (S3/S4) & INACTIVITY GUARD", 0xFFF8FAFC);

    const char* labels[5] = {
        "Display Lock Timeout :", "Sleep Mode (S3)      :", "Hybrid Sleep         :",
        "AES-256 Hibernation  :", "Auto Power-Off       :"
    };
    uint32_t vals[5] = {
        g_pm_settings.minutes_to_lock, g_pm_settings.minutes_to_sleep,
        g_pm_settings.minutes_to_hybrid, g_pm_settings.minutes_to_hibernate, g_pm_settings.minutes_to_poweroff
    };

    for (uint32_t i = 0; i < 5; i++) {
        uint32_t ry = ly + 50 + (i * 54);
        gfx_draw_filled_rect(lx + 16, ry, lw - 32, 46, 0xFF0B1120);
        gfx_draw_string(lx + 28, ry + 13, labels[i], 0xFFE2E8F0);
        gfx_draw_filled_rect(lx + 340, ry + 7, 72, 32, 0xFF1E293B);
        gfx_draw_string(lx + 350, ry + 13, "[-15m]", 0xFF38BDF8);
        gfx_draw_filled_rect(lx + 424, ry + 17, 120, 12, 0xFF1E293B);
        gfx_draw_filled_rect(lx + 424, ry + 17, (vals[i] > 240 ? 240 : vals[i]) / 2, 12, 0xFF10B981);
        gfx_draw_filled_rect(lx + 556, ry + 7, 72, 32, 0xFF1E293B);
        gfx_draw_string(lx + 566, ry + 13, "[+15m]", 0xFF38BDF8);
        char vbuf[24]; ksnprintf(vbuf, sizeof(vbuf), "%3u m", vals[i]);
        gfx_draw_string(lx + 644, ry + 13, vbuf, 0xFF34D399);
    }

    uint32_t gy = ly + 328;
    gfx_draw_filled_rect(lx + 16, gy, lw - 32, 48, 0xFF0B1120);
    gfx_draw_string(lx + 28, gy + 14, "CPU P-STATE GOVERNOR :", 0xFF94A3B8);
    const char* govs[3] = { "BALANCED", "PERFORMANCE", "STEALTH ECO" };
    for (int g = 0; g < 3; g++) {
        uint32_t gx = lx + 300 + (uint32_t)(g * 152);
        bool act = (g_cpu_gov_idx == g);
        gfx_draw_filled_rect(gx, gy + 8, 144, 32, act ? 0xFF0284C7 : 0xFF1E293B);
        gfx_draw_string(gx + 14, gy + 14, govs[g], act ? 0xFFFFFFFF : 0xFFCBD5E1);
    }

    uint32_t py = ly + 390;
    gfx_draw_string(lx + 18, py, "IMMEDIATE HARDWARE LOCK & ACPI TRANSITIONS:", 0xFF94A3B8);
    const char* pbtns[4] = { "[ LOCK NOW ]", "[ SLEEP S3 ]", "[ HIBERNATE S4 ]", "[ POWEROFF ]" };
    uint32_t pcols[4] = { 0xFF991B1B, 0xFF1E3A8A, 0xFF065F46, 0xFF334155 };
    for (int b = 0; b < 4; b++) {
        uint32_t bx = lx + 16 + (uint32_t)(b * 190);
        gfx_draw_filled_rect(bx, py + 28, 178, 42, pcols[b]);
        gfx_draw_string(bx + 18, py + 39, pbtns[b], 0xFFFFFFFF);
    }

    uint32_t bcol = (g_pd_banner_lvl == 2) ? 0xFFFF4444 : ((g_pd_banner_lvl == 1) ? 0xFF34D399 : 0xFF38BDF8);
    gfx_draw_filled_rect(lx + 16, ly + 474, lw - 32, 84, 0xFF0B1120);
    gfx_draw_string(lx + 28, ly + 488, g_pd_banner, bcol);
    gfx_draw_string(lx + 28, ly + 522, "AES-256 Hibernation wipes volatile RAM keys & seals LBA swap.", 0xFF94A3B8);
    /* RIGHT PANEL: 4-Tab Visual Boot Splash, Login Screen, Lock Screen & Screensavers Studio */
    uint32_t rx = 900, ry = 115, rw = 900, rh = 575;
    gfx_draw_filled_rect(rx, ry, rw, rh, 0xFF111622);

    const char* rtabs[4] = { "[ 1. SPLASH ]", "[ 2. LOGIN ]", "[ 3. LOCK ]", "[ 4. SAVERS ]" };
    for (int t = 0; t < 4; t++) {
        uint32_t tx = rx + 12 + (uint32_t)(t * 220);
        bool act = (g_right_tab == t);
        gfx_draw_filled_rect(tx, ry + 6, 212, 34, act ? 0xFF1E3A8A : 0xFF1E293B);
        if (act) gfx_draw_filled_rect(tx, ry + 6, 212, 3, 0xFFC084FC);
        gfx_draw_string(tx + 24, ry + 14, rtabs[t], act ? 0xFFFFFFFF : 0xFF94A3B8);
    }

    if (g_right_tab == 0) {
        /* TAB 1: Pre-Login Plymouth Boot Splash & Post-Login Desktop Welcome Splash */
        gfx_draw_filled_rect(rx + 16, ry + 50, rw - 32, 214, 0xFF0B1120);
        gfx_draw_string(rx + 28, ry + 60, "PRE-LOGIN BOOT SPLASH (PLYMOUTH / RING 0 INIT):", 0xFF38BDF8);
        const char* bsplashes[4] = {
            "1. SecureCurtain Shield Pulse (Animated)",
            "2. Ring 0 Microkernel Matrix Stream",
            "3. Minimalist Cyber Emblem (Fast Boot)",
            "4. Custom Boot BMP (/assets/boot_splash.bmp)"
        };
        for (int i = 0; i < 4; i++) {
            uint32_t by = ry + 88 + (uint32_t)(i * 34);
            bool sel = (g_boot_splash_idx == i);
            gfx_draw_filled_rect(rx + 28, by, 540, 28, sel ? 0xFF1E3A8A : 0xFF121826);
            gfx_draw_string(rx + 40, by + 5, bsplashes[i], sel ? 0xFFFFFFFF : 0xFFCBD5E1);
        }
        gfx_draw_filled_rect(rx + 584, ry + 88, 284, 36, g_silent_boot ? 0xFF065F46 : 0xFF334155);
        gfx_draw_string(rx + 600, ry + 97, g_silent_boot ? "[ SILENT SPLASH: ON ]" : "[ VERBOSE TTY LOGS ]", 0xFFFFFFFF);
        gfx_draw_filled_rect(rx + 584, ry + 136, 284, 36, 0xFF0369A1);
        gfx_draw_string(rx + 604, ry + 145, "[ + ADD CUSTOM BMP ]", 0xFFFFFFFF);

        uint32_t py = ry + 276;
        gfx_draw_filled_rect(rx + 16, py, rw - 32, 224, 0xFF0B1120);
        gfx_draw_string(rx + 28, py + 12, "POST-LOGIN DESKTOP SPLASH (WORKSPACE MOUNT ANIMATION):", 0xFF34D399);
        const char* psplashes[4] = {
            "1. Cockpit Glass Fade-In (Default)",
            "2. Sandboxed Enclave Ring Sweep",
            "3. Zero-Delay Instant Desktop",
            "4. Custom Welcome BMP (/assets/welcome.bmp)"
        };
        for (int i = 0; i < 4; i++) {
            uint32_t by = py + 42 + (uint32_t)(i * 34);
            bool sel = (g_post_splash_idx == i);
            gfx_draw_filled_rect(rx + 28, by, 540, 28, sel ? 0xFF0F766E : 0xFF121826);
            gfx_draw_string(rx + 40, by + 5, psplashes[i], sel ? 0xFFFFFFFF : 0xFFCBD5E1);
        }
        gfx_draw_filled_rect(rx + 584, py + 42, 284, 38, 0xFF6D28D9);
        gfx_draw_string(rx + 604, py + 52, "[ PREVIEW SPLASH ]", 0xFFFFFFFF);
    } else if (g_right_tab == 1) {
        /* TAB 2: Login Screen Picture Setup */
        gfx_draw_filled_rect(rx + 16, ry + 50, rw - 32, 450, 0xFF0B1120);
        gfx_draw_string(rx + 28, ry + 62, "LOGIN SCREEN WALLPAPER (GREETER DISPLAY):", 0xFF38BDF8);
        const char* bgs[5] = {
            "1. Cyber Horizon 4K (Default)", "2. Obsidian Matrix Grid",
            "3. Riverside Utah Mountain Dusk", "4. Emerald Stealth Shield",
            "5. Custom BMP (/assets/login_bg.bmp)"
        };
        for (int i = 0; i < 5; i++) {
            uint32_t by = ry + 96 + (uint32_t)(i * 44);
            bool sel = (g_login_bg_idx == i);
            gfx_draw_filled_rect(rx + 28, by, 470, 36, sel ? 0xFF1E3A8A : 0xFF121826);
            if (sel) gfx_draw_filled_rect(rx + 28, by, 4, 36, 0xFF38BDF8);
            gfx_draw_string(rx + 42, by + 9, bgs[i], sel ? 0xFFFFFFFF : 0xFFCBD5E1);
        }
        uint32_t px = rx + 518, py0 = ry + 96;
        uint32_t bg_cols[5] = { 0xFF0F172A, 0xFF052E16, 0xFF311042, 0xFF064E3B, 0xFF1E293B };
        uint32_t ac_cols[5] = { 0xFF38BDF8, 0xFF10B981, 0xFFF59E0B, 0xFF34D399, 0xFFC084FC };
        gfx_draw_filled_rect(px, py0, 350, 212, bg_cols[g_login_bg_idx]);
        gfx_draw_filled_rect(px + 95, py0 + 48, 160, 114, 0xFF111827);
        gfx_draw_filled_rect(px + 95, py0 + 48, 160, 4, ac_cols[g_login_bg_idx]);
        gfx_draw_string(px + 112, py0 + 64, "LOGIN SCREEN", 0xFFF8FAFC);
        gfx_draw_string(px + 118, py0 + 102, "PIN / PASSWD", ac_cols[g_login_bg_idx]);
        gfx_draw_filled_rect(rx + 28, ry + 334, 470, 40, 0xFF0369A1);
        gfx_draw_string(rx + 120, ry + 345, "[ + ADD CUSTOM LOGIN BMP ]", 0xFFFFFFFF);
    } else if (g_right_tab == 2) {
        /* TAB 3: Lock Screen Picture & Overlay Setup */
        gfx_draw_filled_rect(rx + 16, ry + 50, rw - 32, 450, 0xFF0B1120);
        gfx_draw_string(rx + 28, ry + 62, "LOCK SCREEN WALLPAPER & SECURITY OVERLAY:", 0xFFFBBF24);
        const char* lbgs[5] = {
            "1. Tactical Steel Vault", "2. Crimson Lockdown Shield",
            "3. Aurora Borealis Night", "4. Zero-Trust Carbon Grid",
            "5. Custom BMP (/assets/lock_bg.bmp)"
        };
        for (int i = 0; i < 5; i++) {
            uint32_t by = ry + 96 + (uint32_t)(i * 44);
            bool sel = (g_lock_bg_idx == i);
            gfx_draw_filled_rect(rx + 28, by, 470, 36, sel ? 0xFF7F1D1D : 0xFF121826);
            if (sel) gfx_draw_filled_rect(rx + 28, by, 4, 36, 0xFFFBBF24);
            gfx_draw_string(rx + 42, by + 9, lbgs[i], sel ? 0xFFFFFFFF : 0xFFCBD5E1);
        }
        uint32_t px = rx + 518, py0 = ry + 96;
        uint32_t lcols[5] = { 0xFF1E293B, 0xFF450A0A, 0xFF064E3B, 0xFF090D16, 0xFF311042 };
        gfx_draw_filled_rect(px, py0, 350, 212, lcols[g_lock_bg_idx]);
        gfx_draw_string(px + 108, py0 + 64, "LOCKED SHIELD", 0xFFFBBF24);
        if (g_lock_show_clock) gfx_draw_string(px + 124, py0 + 102, "17:45 MST", 0xFFFFFFFF);
        gfx_draw_filled_rect(rx + 28, ry + 334, 230, 40, g_lock_show_clock ? 0xFF065F46 : 0xFF334155);
        gfx_draw_string(rx + 44, ry + 345, g_lock_show_clock ? "[ CLOCK: ON ]" : "[ CLOCK: OFF ]", 0xFFFFFFFF);
        gfx_draw_filled_rect(rx + 268, ry + 334, 230, 40, 0xFF991B1B);
        gfx_draw_string(rx + 292, ry + 345, "[ TEST LOCK NOW ]", 0xFFFFFFFF);
    } else {
        /* TAB 4: Screensavers (Including Tux vs Windows Butterfly) */
        gfx_draw_filled_rect(rx + 16, ry + 50, rw - 32, 450, 0xFF0B1120);
        gfx_draw_string(rx + 28, ry + 62, "ANIMATED SCREENSAVER ENGINE:", 0xFF38BDF8);
        const char* ss_names[6] = {
            "1. Tux vs Windows Butterfly (Bliss Hill, Net & Swatter)",
            "2. Matrix Cipher Rain (Green Ring 0 Stream)",
            "3. 3D Starfield Warp (Deep Cosmos)",
            "4. Retro Flying OS Logos (4-Color Windows & Tux)",
            "5. Cyber Aurora Ambient Security Clock",
            "6. OLED Blank Power-Save"
        };
        for (int s = 0; s < 6; s++) {
            uint32_t by = ry + 90 + (uint32_t)(s * 34);
            bool act = (g_ss_mode_idx == s);
            gfx_draw_filled_rect(rx + 28, by, 840, 28, act ? 0xFF6D28D9 : 0xFF121826);
            gfx_draw_string(rx + 42, by + 5, ss_names[s], act ? 0xFFFFFFFF : 0xFFCBD5E1);
        }
        gfx_draw_string(rx + 28, ry + 314, "Idle Delay:", 0xFFE2E8F0);
        gfx_draw_filled_rect(rx + 170, ry + 308, 56, 32, 0xFF1E293B);
        gfx_draw_string(rx + 184, ry + 314, "[-]", 0xFF38BDF8);
        char sbuf[24]; ksnprintf(sbuf, sizeof(sbuf), "%2u min", g_ss_timeout_mins);
        gfx_draw_string(rx + 238, ry + 314, sbuf, 0xFF34D399);
        gfx_draw_filled_rect(rx + 324, ry + 308, 56, 32, 0xFF1E293B);
        gfx_draw_string(rx + 338, ry + 314, "[+]", 0xFF38BDF8);

        gfx_draw_filled_rect(rx + 400, ry + 308, 224, 32, g_ss_lock_on_wake ? 0xFF065F46 : 0xFF7F1D1D);
        gfx_draw_string(rx + 414, ry + 314, g_ss_lock_on_wake ? "[ WAKE PIN: ON ]" : "[ WAKE PIN: OFF ]", 0xFFFFFFFF);

        gfx_draw_filled_rect(rx + 636, ry + 308, 232, 32, 0xFF0369A1);
        gfx_draw_string(rx + 650, ry + 314, "[ FULLSCREEN PREVIEW ]", 0xFFFFFFFF);

        gfx_draw_filled_rect(rx + 28, ry + 354, 840, 128, 0xFF05080F);
        gfx_draw_string(rx + 44, ry + 372, "Active Saver: Tux the Penguin chasing the 4-color Windows Butterfly.", 0xFF34D399);
        gfx_draw_string(rx + 44, ry + 404, "Click [ FULLSCREEN PREVIEW ] above to launch 1920x1080 animation!", 0xFF38BDF8);
        gfx_draw_string(rx + 44, ry + 436, "Drop custom .bmp into assets/tux_saver.bmp to add custom savers.", 0xFF94A3B8);
    }

    /* Bottom Hotlink Banner to Module #14 (Icons, Pointers & Global Themes Studio) */
    gfx_draw_filled_rect(rx + 16, ry + 510, rw - 32, 48, 0xFF0F766E);
    gfx_draw_string(rx + 150, ry + 524, "[ HOTLINK: OPEN ICONS, POINTERS & GLOBAL THEMES STUDIO -> ]", 0xFFFFFFFF);
}
static int g_preview_kind = 0; /* 0 = Screensaver, 1 = Boot/Login Splash Preview */

bool power_studio_is_previewing(void) { return g_ss_preview_live; }
void power_studio_stop_preview(void)  { g_ss_preview_live = false; }

extern void render_smooth_tux_butterfly_scene(uint32_t t);
void render_fullscreen_screensaver_overlay(void) {
    static uint32_t s_frame = 0;
    s_frame++;
    uint32_t t = s_frame;

    if (g_preview_kind == 1) {
        gfx_draw_filled_rect(0, 0, 1920, 1080, 0xFF04070D);
        gfx_draw_string(36, 28, "BOOT & POST-LOGIN SPLASH PREVIEW  |  Click Mouse or Press Any Key to Exit", 0xFF64748B);
        uint32_t bar_w = ((t * 28U) % 520U);
        gfx_draw_filled_rect(640, 420, 640, 220, 0xFF0F172A);
        gfx_draw_filled_rect(640, 420, 640, 4,   0xFF38BDF8);
        gfx_draw_string(740, 462, "SECURECURTAIN OS v0.8.0  (RING 0 SEALED)", 0xFFF8FAFC);
        gfx_draw_string(740, 504, g_silent_boot ? "Mode: Silent Plymouth Graphical Splash" : "Mode: Verbose Ring 0 Kernel Telemetry", 0xFF34D399);
        gfx_draw_filled_rect(700, 560, 520, 20, 0xFF1E293B);
        gfx_draw_filled_rect(700, 560, bar_w, 20, 0xFF10B981);
        return;
    }

    if (g_ss_mode_idx == 0) {
        static bool s_tux_js_cfg = false; if (!s_tux_js_cfg) { sc_js_configure_tux("bliss", "auto", 115, 2, true); s_tux_js_cfg = true; } sc_js_render_tux_frame((uint64_t)t * 17ULL, 0, 0, 1920, 1080); request_ui_composition_refresh();
        gfx_draw_filled_rect(28, 20, 960, 34, 0xCC0F172A);
        gfx_draw_string(40, 28, sc_js_get_last_error(), 0xFFF8FAFC);
        return;
    }
    gfx_draw_filled_rect(0, 0, 1920, 1080, 0xFF020608);
    if (g_ss_mode_idx == 1) {
        static const char k_glyphs[] = "0123456789ABCDEF#$%&@*+<>?=/\\|~^";
        static const uint32_t k_trail_cols[16] = {
            0xFFF0FDF4, 0xFFA7F3D0, 0xFF6EE7B7, 0xFF34D399,
            0xFF10B981, 0xFF10B981, 0xFF059669, 0xFF059669,
            0xFF047857, 0xFF047857, 0xFF065F46, 0xFF065F46,
            0xFF064E3B, 0xFF022C22, 0xFF022C22, 0xFF011B15
        };
        char gbuf[2] = { '0', '\0' };
        for (uint32_t col = 0; col < 76U; col++) {
            uint32_t hash = (col * 2654435761U) ^ (col >> 2);
            uint32_t spd  = 10U + (hash % 18U);
            uint32_t span = 1260U + ((hash >> 8) % 360U);
            uint32_t head_y = ((t * spd) + ((hash >> 4) % span)) % span;
            uint32_t cx = 14U + col * 25U;
            uint32_t trail_len = 12U + ((hash >> 12) % 5U);
            if (head_y < 1080U) {
                gfx_draw_filled_rect(cx - 3U, head_y, 20U, 24U, 0x2610B981);
            }
            for (uint32_t step = 0; step < trail_len; step++) {
                uint32_t dy = step * 24U;
                if (head_y < dy) break;
                uint32_t gy = head_y - dy;
                if (gy < 56U || gy >= 1068U) continue;
                uint32_t mut_rate = (step == 0) ? 2U : (4U + (step & 3U));
                uint32_t gidx = ((hash >> 3) + step * 7U + (t / mut_rate) + (gy / 24U)) & 31U;
                gbuf[0] = k_glyphs[gidx];
                gfx_draw_string(cx, gy, gbuf, k_trail_cols[step & 15U]);
            }
        }
        gfx_draw_filled_rect(28, 20, 1040, 34, 0xCC020608);
        gfx_draw_string(40, 28, "MATRIX CYBER RAIN  |  76-STREAM PHOSPHOR CASCADE  |  Click or Key to Exit", 0xFF34D399);
        request_ui_composition_refresh();
        return;
    }
    gfx_draw_string(36, 28, "SECURECURTAIN SCREENSAVER PREVIEW  |  Click Mouse or Press Any Key to Exit", 0xFF64748B);
    if (0) {
    } else if (g_ss_mode_idx == 2) {
        static int32_t s_star_x[220];
        static int32_t s_star_y[220];
        static int32_t s_star_z[220];
        static bool    s_stars_init = false;
        if (!s_stars_init) {
            for (uint32_t k = 0; k < 220U; k++) {
                uint32_t h1 = (k * 2654435761U) ^ 0x9E3779B9U;
                uint32_t h2 = (k * 2246822519U) ^ 0x85EBCA6BU;
                int32_t rx = (int32_t)(h1 % 1920U) - 960;
                int32_t ry = (int32_t)(h2 % 1080U) - 540;
                if (rx > -36 && rx < 36 && ry > -36 && ry < 36) rx += (rx >= 0 ? 64 : -64);
                s_star_x[k] = rx;
                s_star_y[k] = ry;
                s_star_z[k] = 32 + (int32_t)((h1 >> 8) % 992U);
            }
            s_stars_init = true;
        }
        uint32_t cycle = t % 280U;
        int32_t dz = 2;
        int32_t streak_mult = 1;
        const char* phase_lbl = "FTL DRIVE: SUBLIGHT CRUISE (STEADY)";
        uint32_t hud_col = 0xFF7DD3FC;
        if (cycle < 55U) {
            dz = 2;
            streak_mult = 1;
        } else if (cycle < 115U) {
            uint32_t p = cycle - 55U;
            dz = 3 + (int32_t)((p * p) / 95U);
            streak_mult = 2 + (int32_t)(p / 12U);
            phase_lbl = "FTL DRIVE: SPOOLING HYPERDRIVE COILS...";
            hud_col = 0xFFFBBF24;
        } else if (cycle < 130U) {
            dz = 62;
            streak_mult = 6;
            phase_lbl = "FTL DRIVE: HYPERSPACE BREACH!";
            hud_col = 0xFFFFFFFF;
        } else if (cycle < 240U) {
            dz = 60;
            streak_mult = 6;
            phase_lbl = "FTL DRIVE: MAXIMUM WARP (BLITZ)";
            hud_col = 0xFF38BDF8;
        } else {
            uint32_t p = 280U - cycle;
            dz = 2 + (int32_t)((p * p) / 28U);
            streak_mult = 1 + (int32_t)(p / 8U);
            phase_lbl = "FTL DRIVE: DECELERATING TO SUBLIGHT";
            hud_col = 0xFF34D399;
        }

        gfx_draw_filled_rect(0, 0, 1920, 1080, 0xFF02040A);

        for (uint32_t k = 0; k < 220U; k++) {
            int32_t old_z = s_star_z[k] + (dz * (streak_mult - 1));
            if (old_z > 1024) old_z = 1024;
            s_star_z[k] -= dz;
            if (s_star_z[k] <= 18) {
                uint32_t h1 = ((k + t) * 2654435761U) ^ (t * 40503U);
                uint32_t h2 = ((k * 3U + t) * 2246822519U);
                int32_t rx = (int32_t)(h1 % 1920U) - 960;
                int32_t ry = (int32_t)(h2 % 1080U) - 540;
                if (rx > -36 && rx < 36 && ry > -36 && ry < 36) rx += (rx >= 0 ? 64 : -64);
                s_star_x[k] = rx;
                s_star_y[k] = ry;
                s_star_z[k] = 960 + (int32_t)(k & 63U);
                old_z = s_star_z[k];
            }
            int32_t z1 = s_star_z[k];
            int32_t x1 = 960 + (s_star_x[k] * 480) / z1;
            int32_t y1 = 540 + (s_star_y[k] * 480) / z1;
            if (x1 < 0 || x1 >= 1920 || y1 < 0 || y1 >= 1080) continue;

            uint32_t col = (z1 < 260) ? 0xFFFFFFFF : ((z1 < 560) ? ((k & 1U) ? 0xFFBAE6FD : 0xFFE2E8F0) : 0xFF38BDF8);
            if (streak_mult <= 1) {
                uint32_t sz = (z1 < 280) ? 4U : ((z1 < 620) ? 3U : 2U);
                gfx_draw_filled_rect((uint32_t)x1, (uint32_t)y1, sz, sz, col);
            } else {
                int32_t x0 = 960 + (s_star_x[k] * 480) / old_z;
                int32_t y0 = 540 + (s_star_y[k] * 480) / old_z;
                int32_t dx = x1 - x0, dy = y1 - y0;
                int32_t steps = (dx < 0 ? -dx : dx);
                int32_t ady = (dy < 0 ? -dy : dy);
                if (ady > steps) steps = ady;
                if (steps > 96) steps = 96;
                if (steps < 2) steps = 2;
                uint32_t thick = (z1 < 340) ? 3U : 2U;
                for (int32_t s = 0; s <= steps; s += 2) {
                    int32_t px = x0 + (dx * s) / steps;
                    int32_t py = y0 + (dy * s) / steps;
                    if (px >= 0 && px < 1916 && py >= 0 && py < 1076) {
                        uint32_t seg_col = (s * 3 < steps) ? 0xFF0284C7 : ((s * 3 < steps * 2) ? 0xFF38BDF8 : col);
                        gfx_draw_filled_rect((uint32_t)px, (uint32_t)py, thick, thick, seg_col);
                    }
                }
            }
        }

        /* Crisp 5-frame White-Cyan FTL Breach Flash (cycle 115..119) with zero post-flash block */
        if (cycle >= 115U && cycle < 120U) {
            static const uint32_t k_flash_cols[5] = { 0xFFFFFFFF, 0xFFFFFFFF, 0xFFE0F2FE, 0xFF38BDF8, 0xFF082F49 };
            gfx_draw_filled_rect(0, 0, 1920, 1080, k_flash_cols[cycle - 115U]);
        }

        gfx_draw_filled_rect(28, 20, 1140, 34, 0xCC02040A);
        gfx_draw_string(40, 28, phase_lbl, hud_col);
        request_ui_composition_refresh();
        return;
    } else if (g_ss_mode_idx == 3) {
        uint32_t lx = 200U + ((t * 19U) % 1400U);
        uint32_t ly = 180U + ((t * 13U) % 680U);
        gfx_draw_filled_rect(lx,      ly,      36, 36, 0xFFF25022);
        gfx_draw_filled_rect(lx + 42, ly,      36, 36, 0xFF7FBA00);
        gfx_draw_filled_rect(lx,      ly + 42, 36, 36, 0xFF00A4EF);
        gfx_draw_filled_rect(lx + 42, ly + 42, 36, 36, 0xFFFFB900);
    } else if (g_ss_mode_idx == 4) {
        gfx_draw_filled_rect(540, 380, 840, 260, 0xFF0F172A);
        gfx_draw_filled_rect(540, 380, 840, 4,   0xFF38BDF8);
        gfx_draw_string(680, 440, "SECURECURTAIN AMBIENT CLOCK  |  RIVERSIDE, UT", 0xFF38BDF8);
        gfx_draw_string(740, 510, "RING 0 ISOLATED  |  ZERO-TELEMETRY", 0xFF34D399);
    }
}
void process_power_display_clicks(uint32_t mx, uint32_t my) {
    uint32_t lx = 100, ly = 115;
    uint32_t* pvals[5] = {
        &g_pm_settings.minutes_to_lock, &g_pm_settings.minutes_to_sleep,
        &g_pm_settings.minutes_to_hybrid, &g_pm_settings.minutes_to_hibernate, &g_pm_settings.minutes_to_poweroff
    };
    for (uint32_t i = 0; i < 5; i++) {
        uint32_t ry = ly + 50 + (i * 54);
        if (my >= ry + 7 && my <= ry + 39) {
            if (mx >= lx + 340 && mx <= lx + 412 && *pvals[i] > 15) { *pvals[i] -= 15; request_ui_composition_refresh(); return; }
            if (mx >= lx + 556 && mx <= lx + 628 && *pvals[i] < 240) { *pvals[i] += 15; request_ui_composition_refresh(); return; }
        }
    }
    uint32_t gy = ly + 328;
    if (my >= gy + 8 && my <= gy + 40) {
        for (int g = 0; g < 3; g++) {
            uint32_t gx = lx + 300 + (uint32_t)(g * 152);
            if (mx >= gx && mx <= gx + 144) {
                g_cpu_gov_idx = g; g_pd_banner_lvl = 1;
                kstrcpy(g_pd_banner, (g == 0) ? "CPU Governor: Balanced P-State." : ((g == 1) ? "CPU Governor: Max Performance." : "CPU Governor: Stealth Low-Power."));
                request_ui_composition_refresh(); return;
            }
        }
    }
    uint32_t py = ly + 390;
    if (my >= py + 28 && my <= py + 70) {
        for (int b = 0; b < 4; b++) {
            uint32_t bx = lx + 16 + (uint32_t)(b * 190);
            if (mx >= bx && mx <= bx + 178) {
                if (b == 0) lock_system_display();
                else { sys_power_management((uint32_t)(b + 1)); g_pd_banner_lvl = 1; kstrcpy(g_pd_banner, "Staged ACPI hardware power transition."); }
                request_ui_composition_refresh(); return;
            }
        }
    }

    uint32_t rx = 900, ry = 115;
    if (my >= ry + 6 && my <= ry + 40) {
        for (int t = 0; t < 4; t++) {
            uint32_t tx = rx + 12 + (uint32_t)(t * 220);
            if (mx >= tx && mx <= tx + 212) { g_right_tab = t; request_ui_composition_refresh(); return; }
        }
    }

    if (my >= ry + 510 && my <= ry + 558 && mx >= rx + 16 && mx <= rx + 884) {
        cockpit_set_view(15);
        request_ui_composition_refresh();
        return;
    }

    if (g_right_tab == 0) {
        if (mx >= rx + 28 && mx <= rx + 568 && my >= ry + 88 && my < ry + 88 + (4 * 34)) {
            g_boot_splash_idx = (int)((my - (ry + 88)) / 34);
            g_pd_banner_lvl = 1; ksnprintf(g_pd_banner, sizeof(g_pd_banner), "Selected Pre-Login Boot Splash #%d.", g_boot_splash_idx + 1);
            request_ui_composition_refresh(); return;
        }
        uint32_t p2y = ry + 276;
        if (mx >= rx + 28 && mx <= rx + 568 && my >= p2y + 42 && my < p2y + 42 + (4 * 34)) {
            g_post_splash_idx = (int)((my - (p2y + 42)) / 34);
            g_pd_banner_lvl = 1; ksnprintf(g_pd_banner, sizeof(g_pd_banner), "Selected Post-Login Welcome Splash #%d.", g_post_splash_idx + 1);
            request_ui_composition_refresh(); return;
        }
        if (mx >= rx + 584 && mx <= rx + 868) {
            if (my >= ry + 88 && my <= ry + 124) { g_silent_boot = !g_silent_boot; request_ui_composition_refresh(); return; }
            if (my >= ry + 136 && my <= ry + 172) { g_boot_splash_idx = 3; g_pd_banner_lvl = 1; kstrcpy(g_pd_banner, "Loaded custom /assets/boot_splash.bmp slot."); request_ui_composition_refresh(); return; }
            if (my >= p2y + 42 && my <= p2y + 80) { g_preview_kind = 1; g_ss_preview_live = true; request_ui_composition_refresh(); return; }
        }
    } else if (g_right_tab == 1) {
        if (mx >= rx + 28 && mx <= rx + 498 && my >= ry + 96 && my < ry + 96 + (5 * 44)) {
            g_login_bg_idx = (int)((my - (ry + 96)) / 44);
            g_pd_banner_lvl = 1; ksnprintf(g_pd_banner, sizeof(g_pd_banner), "Applied Login Screen Picture #%d.", g_login_bg_idx + 1);
            request_ui_composition_refresh(); return;
        }
        if (mx >= rx + 28 && mx <= rx + 498 && my >= ry + 334 && my <= ry + 374) {
            g_login_bg_idx = 4; g_pd_banner_lvl = 1; kstrcpy(g_pd_banner, "Selected Custom Login Wallpaper (/assets/login_bg.bmp).");
            request_ui_composition_refresh(); return;
        }
    } else if (g_right_tab == 2) {
        if (mx >= rx + 28 && mx <= rx + 498 && my >= ry + 96 && my < ry + 96 + (5 * 44)) {
            g_lock_bg_idx = (int)((my - (ry + 96)) / 44);
            g_pd_banner_lvl = 1; ksnprintf(g_pd_banner, sizeof(g_pd_banner), "Applied Lock Screen Picture #%d.", g_lock_bg_idx + 1);
            request_ui_composition_refresh(); return;
        }
        if (my >= ry + 334 && my <= ry + 374) {
            if (mx >= rx + 28 && mx <= rx + 258) { g_lock_show_clock = !g_lock_show_clock; request_ui_composition_refresh(); return; }
            if (mx >= rx + 268 && mx <= rx + 498) { lock_system_display(); return; }
        }
    } else {
        if (mx >= rx + 28 && mx <= rx + 868 && my >= ry + 90 && my < ry + 90 + (6 * 34)) {
            g_ss_mode_idx = (int)((my - (ry + 90)) / 34);
            request_ui_composition_refresh(); return;
        }
        if (my >= ry + 308 && my <= ry + 340) {
            if (mx >= rx + 170 && mx <= rx + 226 && g_ss_timeout_mins > 1) { g_ss_timeout_mins--; request_ui_composition_refresh(); return; }
            if (mx >= rx + 324 && mx <= rx + 380 && g_ss_timeout_mins < 60) { g_ss_timeout_mins++; request_ui_composition_refresh(); return; }
            if (mx >= rx + 400 && mx <= rx + 624) { g_ss_lock_on_wake = !g_ss_lock_on_wake; request_ui_composition_refresh(); return; }
            if (mx >= rx + 636 && mx <= rx + 868) { g_preview_kind = 0; g_ss_preview_live = true; request_ui_composition_refresh(); return; }
        }
    }
}