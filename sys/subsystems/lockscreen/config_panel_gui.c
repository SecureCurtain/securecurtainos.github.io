#include "config_panel.h"
#include "lock_screen.h"
#include "kstring.h"
#include "stdbool.h"
#include "stdint.h"

extern void gfx_draw_filled_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
extern void gfx_draw_string(uint32_t x, uint32_t y, const char* text, uint32_t color);
extern PowerConfig g_pm_settings;
extern void lock_system_display(void);
extern void request_ui_composition_refresh(void);
extern int32_t sys_power_management(uint32_t state);

uint32_t g_pol_min_len      = 14;
uint32_t g_pol_min_age_days = 1;
uint32_t g_pol_max_age_days = 90;
uint32_t g_pol_use_history  = 12;
uint32_t g_pol_max_fails    = 3;

uint32_t g_pin_min_len      = 6;
bool     g_pin_req_special  = true;
bool     g_pin_req_digit    = true;
uint32_t g_pol_pin_rbac_min = 1; /* Tier 1+ allows Standard Users & Admins to elevate installs via 2nd PIN UAC */

/* Per-Tier (T1..T10) File & System ACL Matrix: bit0=Home R/W, bit1=Install w/ 2nd PIN, bit2=Sys/YAML R/W, bit3=Keyring/Shred */
static uint8_t g_tier_file_acls[10] = {
    0x01, 0x01, 0x03, 0x03, 0x07, 0x07, 0x07, 0x07, 0x0F, 0x0F
};
static uint32_t g_acl_edit_tier = 3; /* Default inspecting Tier 3 (Standard Operator) */
static int      g_left_tab = 0;      /* 0=Password, 1=2nd PIN UAC, 2=RBAC File ACLs */
static char     g_cp_status[96] = "Use the 3 tabs above to configure Password, 2nd PIN (UAC), and File ACL policies.";

void handle_config_panel_adjustments(uint32_t target_setting_id, uint32_t new_timeout_value) {
    if (target_setting_id == 0) g_pol_min_len = new_timeout_value;
}

void process_panel_action_buttons(uint32_t action_id) {
    if (action_id == 101) lock_system_display();
    else sys_power_management(action_id - 100);
}

void render_config_panel_gui_frame(void) {
    uint32_t wx = 20, wy = 20, ww = 780, wh = 565;
    gfx_draw_filled_rect(wx, wy, ww, wh, 0xFF111622);

    const char* ttitles[3] = { "[ 1. PASSWORD ]", "[ 2. 2ND PIN (UAC) ]", "[ 3. RBAC FILE ACLS ]" };
    for (int t = 0; t < 3; t++) {
        uint32_t tx = wx + 12 + (uint32_t)(t * 254);
        bool act = (g_left_tab == t);
        gfx_draw_filled_rect(tx, wy + 8, 246, 36, act ? 0xFF1E3A8A : 0xFF1E293B);
        if (act) gfx_draw_filled_rect(tx, wy + 8, 246, 3, 0xFF38BDF8);
        gfx_draw_string(tx + 14, wy + 17, ttitles[t], act ? 0xFFFFFFFF : 0xFF94A3B8);
    }

    if (g_left_tab == 0) {
        const char* plabels[5] = {
            "Min Password Length  :", "Min Password Age     :", "Max Password Age     :",
            "Password Use/History :", "Failed Lockout Limit :"
        };
        uint32_t pvals[5] = { g_pol_min_len, g_pol_min_age_days, g_pol_max_age_days, g_pol_use_history, g_pol_max_fails };
        const char* punits[5] = { "chars", "days", "days", "uses", "tries" };
        for (uint32_t i = 0; i < 5; i++) {
            uint32_t ry = wy + 56 + (i * 62);
            gfx_draw_filled_rect(wx + 16, ry, ww - 32, 50, 0xFF0B1120);
            gfx_draw_string(wx + 28, ry + 15, plabels[i], 0xFFE2E8F0);
            gfx_draw_filled_rect(wx + 340, ry + 9, 66, 32, 0xFF1E293B);
            gfx_draw_string(wx + 356, ry + 15, "[-]", 0xFF38BDF8);
            char vbuf[32]; ksnprintf(vbuf, sizeof(vbuf), "%3u %s", pvals[i], punits[i]);
            gfx_draw_string(wx + 422, ry + 15, vbuf, 0xFF34D399);
            gfx_draw_filled_rect(wx + 564, ry + 9, 66, 32, 0xFF1E293B);
            gfx_draw_string(wx + 580, ry + 15, "[+]", 0xFF38BDF8);
        }
    } else if (g_left_tab == 1) {
        uint32_t r0 = wy + 56;
        gfx_draw_filled_rect(wx + 16, r0, ww - 32, 54, 0xFF0B1120);
        gfx_draw_string(wx + 28, r0 + 17, "Min 2nd PIN Length   :", 0xFFE2E8F0);
        gfx_draw_filled_rect(wx + 340, r0 + 11, 66, 32, 0xFF1E293B);
        gfx_draw_string(wx + 356, r0 + 17, "[-]", 0xFF38BDF8);
        char lbuf[32]; ksnprintf(lbuf, sizeof(lbuf), "%3u chars", g_pin_min_len);
        gfx_draw_string(wx + 422, r0 + 17, lbuf, 0xFF34D399);
        gfx_draw_filled_rect(wx + 564, r0 + 11, 66, 32, 0xFF1E293B);
        gfx_draw_string(wx + 580, r0 + 17, "[+]", 0xFF38BDF8);

        uint32_t r1 = wy + 122;
        gfx_draw_filled_rect(wx + 16, r1, ww - 32, 54, 0xFF0B1120);
        gfx_draw_string(wx + 28, r1 + 17, "Require Special Char :", 0xFFE2E8F0);
        gfx_draw_filled_rect(wx + 340, r1 + 11, 290, 32, g_pin_req_special ? 0xFF065F46 : 0xFF334155);
        gfx_draw_string(wx + 370, r1 + 17, g_pin_req_special ? "[ REQUIRED (!@#$%^&*) ]" : "[ OPTIONAL ]", 0xFFFFFFFF);

        uint32_t r2 = wy + 188;
        gfx_draw_filled_rect(wx + 16, r2, ww - 32, 54, 0xFF0B1120);
        gfx_draw_string(wx + 28, r2 + 17, "Require Digit (0-9)  :", 0xFFE2E8F0);
        gfx_draw_filled_rect(wx + 340, r2 + 11, 290, 32, g_pin_req_digit ? 0xFF065F46 : 0xFF334155);
        gfx_draw_string(wx + 390, r2 + 17, g_pin_req_digit ? "[ REQUIRED (0-9) ]" : "[ OPTIONAL ]", 0xFFFFFFFF);

        uint32_t r3 = wy + 254;
        gfx_draw_filled_rect(wx + 16, r3, ww - 32, 54, 0xFF0B1120);
        gfx_draw_string(wx + 28, r3 + 17, "Min Tier for 2nd PIN :", 0xFFE2E8F0);
        gfx_draw_filled_rect(wx + 340, r3 + 11, 66, 32, 0xFF1E293B);
        gfx_draw_string(wx + 356, r3 + 17, "[-]", 0xFF38BDF8);
        char tbuf[32]; ksnprintf(tbuf, sizeof(tbuf), "Tier %u+", g_pol_pin_rbac_min);
        gfx_draw_string(wx + 432, r3 + 17, tbuf, 0xFFFBBF24);
        gfx_draw_filled_rect(wx + 564, r3 + 11, 66, 32, 0xFF1E293B);
        gfx_draw_string(wx + 580, r3 + 17, "[+]", 0xFF38BDF8);
    } else {
        /* Tab 3: RBAC File & VFS Access Control Matrix */
        uint32_t hdr = wy + 56;
        gfx_draw_filled_rect(wx + 16, hdr, ww - 32, 48, 0xFF0B1120);
        gfx_draw_string(wx + 28, hdr + 14, "CONFIGURE FILE ACLS FOR :", 0xFF94A3B8);
        gfx_draw_filled_rect(wx + 340, hdr + 8, 66, 32, 0xFF1E293B);
        gfx_draw_string(wx + 356, hdr + 14, "[-]", 0xFF38BDF8);
        char tb[32]; ksnprintf(tb, sizeof(tb), "RBAC TIER %u", g_acl_edit_tier);
        gfx_draw_string(wx + 426, hdr + 14, tb, 0xFFFBBF24);
        gfx_draw_filled_rect(wx + 564, hdr + 8, 66, 32, 0xFF1E293B);
        gfx_draw_string(wx + 580, hdr + 14, "[+]", 0xFF38BDF8);

        const char* acl_names[4] = {
            "1. /vfs/home/* (User Files)   :",
            "2. Software Install (2nd PIN) :",
            "3. /sys/security/*.yaml Policy:",
            "4. Keyring Slot 10 & Shredder :"
        };
        uint8_t mask = g_tier_file_acls[g_acl_edit_tier - 1];
        for (int a = 0; a < 4; a++) {
            uint32_t ry = wy + 116 + (uint32_t)(a * 60);
            bool allowed = ((mask & (1U << a)) != 0);
            gfx_draw_filled_rect(wx + 16, ry, ww - 32, 48, 0xFF0B1120);
            gfx_draw_string(wx + 28, ry + 14, acl_names[a], 0xFFE2E8F0);
            gfx_draw_filled_rect(wx + 420, ry + 8, 260, 32, allowed ? 0xFF065F46 : 0xFF7F1D1D);
            gfx_draw_string(wx + 448, ry + 14, allowed ? "[ ALLOW (R/W/EXEC) ]" : "[ DENY (BLOCKED) ]", 0xFFFFFFFF);
        }
    }

    uint32_t py = wy + 372;
    gfx_draw_filled_rect(wx + 16, py, ww - 32, 76, 0xFF0B1120);
    gfx_draw_string(wx + 28, py + 12, "RBAC RESET AUTHORITY MATRIX:", 0xFF94A3B8);
    gfx_draw_string(wx + 28, py + 42, "Tiers 1-4: Self-Reset Only  |  Tiers 5-10: Self + Any User Reset", 0xFF34D399);

    gfx_draw_filled_rect(wx + 16, wy + 462, ww - 32, 84, 0xFF0B1120);
    gfx_draw_string(wx + 28, wy + 476, g_cp_status, 0xFF38BDF8);
    gfx_draw_string(wx + 28, wy + 510, "Double-entry confirmation enforced for all Password & 2nd PIN changes.", 0xFF94A3B8);
}
void process_config_panel_mouse(uint32_t message_type, uint32_t mx, uint32_t my) {
    (void)message_type;
    uint32_t wx = 20, wy = 20;
    if (my >= wy + 8 && my <= wy + 44) {
        for (int t = 0; t < 3; t++) {
            uint32_t tx = wx + 12 + (uint32_t)(t * 254);
            if (mx >= tx && mx <= tx + 246) { g_left_tab = t; request_ui_composition_refresh(); return; }
        }
    }

    if (g_left_tab == 0) {
        for (uint32_t i = 0; i < 5; i++) {
            uint32_t ry = wy + 56 + (i * 62);
            if (my >= ry + 9 && my <= ry + 41) {
                bool minus = (mx >= wx + 340 && mx <= wx + 406);
                bool plus  = (mx >= wx + 564 && mx <= wx + 630);
                if (!minus && !plus) continue;
                if (i == 0) { if (minus && g_pol_min_len > 8) g_pol_min_len -= 2; if (plus && g_pol_min_len < 32) g_pol_min_len += 2; }
                if (i == 1) { if (minus && g_pol_min_age_days > 0) g_pol_min_age_days--; if (plus && g_pol_min_age_days < 30) g_pol_min_age_days++; }
                if (i == 2) { if (minus && g_pol_max_age_days > 15) g_pol_max_age_days -= 15; if (plus && g_pol_max_age_days < 365) g_pol_max_age_days += 15; }
                if (i == 3) { if (minus && g_pol_use_history > 1) g_pol_use_history--; if (plus && g_pol_use_history < 24) g_pol_use_history++; }
                if (i == 4) { if (minus && g_pol_max_fails > 1) g_pol_max_fails--; if (plus && g_pol_max_fails < 10) g_pol_max_fails++; }
                kstrcpy(g_cp_status, "Updated Password Policy rule in Ring 0.");
                request_ui_composition_refresh(); return;
            }
        }
    } else if (g_left_tab == 1) {
        if (my >= wy + 67 && my <= wy + 99) {
            if (mx >= wx + 340 && mx <= wx + 406 && g_pin_min_len > 4) { g_pin_min_len--; kstrcpy(g_cp_status, "Updated Min 2nd PIN Length."); request_ui_composition_refresh(); return; }
            if (mx >= wx + 564 && mx <= wx + 630 && g_pin_min_len < 16) { g_pin_min_len++; kstrcpy(g_cp_status, "Updated Min 2nd PIN Length."); request_ui_composition_refresh(); return; }
        }
        if (my >= wy + 133 && my <= wy + 165 && mx >= wx + 340 && mx <= wx + 630) {
            g_pin_req_special = !g_pin_req_special;
            kstrcpy(g_cp_status, g_pin_req_special ? "2nd PIN now REQUIRES a special character." : "2nd PIN special char set to optional.");
            request_ui_composition_refresh(); return;
        }
        if (my >= wy + 199 && my <= wy + 231 && mx >= wx + 340 && mx <= wx + 630) {
            g_pin_req_digit = !g_pin_req_digit;
            kstrcpy(g_cp_status, g_pin_req_digit ? "2nd PIN now REQUIRES a numeric digit (0-9)." : "2nd PIN numeric digit set to optional.");
            request_ui_composition_refresh(); return;
        }
        if (my >= wy + 265 && my <= wy + 297) {
            if (mx >= wx + 340 && mx <= wx + 406 && g_pol_pin_rbac_min > 1) { g_pol_pin_rbac_min--; kstrcpy(g_cp_status, "Updated Min RBAC Tier for 2nd PIN UAC."); request_ui_composition_refresh(); return; }
            if (mx >= wx + 564 && mx <= wx + 630 && g_pol_pin_rbac_min < 10) { g_pol_pin_rbac_min++; kstrcpy(g_cp_status, "Updated Min RBAC Tier for 2nd PIN UAC."); request_ui_composition_refresh(); return; }
        }
    } else {
        if (my >= wy + 64 && my <= wy + 96) {
            if (mx >= wx + 340 && mx <= wx + 406 && g_acl_edit_tier > 1) { g_acl_edit_tier--; request_ui_composition_refresh(); return; }
            if (mx >= wx + 564 && mx <= wx + 630 && g_acl_edit_tier < 10) { g_acl_edit_tier++; request_ui_composition_refresh(); return; }
        }
        for (int a = 0; a < 4; a++) {
            uint32_t ry = wy + 116 + (uint32_t)(a * 60);
            if (my >= ry + 8 && my <= ry + 40 && mx >= wx + 420 && mx <= wx + 680) {
                g_tier_file_acls[g_acl_edit_tier - 1] ^= (uint8_t)(1U << a);
                ksnprintf(g_cp_status, sizeof(g_cp_status), "Updated File ACL bit #%d for RBAC Tier %u.", a + 1, g_acl_edit_tier);
                request_ui_composition_refresh(); return;
            }
        }
    }
}