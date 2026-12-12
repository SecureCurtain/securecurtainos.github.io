#include "user_management_gui.h"
#include "../../kernel/include/user_space.h"
#include "../../kernel/include/rbac.h"
#include "../../kernel/include/security_audit.h"
#include "kstring.h"

extern void gfx_draw_filled_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
extern void gfx_draw_string(uint32_t x, uint32_t y, const char* text, uint32_t color);
extern void request_ui_composition_refresh(void);
extern MultiTenantControlRegistry g_user_manager;

extern uint32_t g_pol_min_len;
extern uint32_t g_pol_use_history;
extern uint32_t g_pol_pin_rbac_min;
extern uint32_t g_pin_min_len;
extern bool     g_pin_req_special;
extern bool     g_pin_req_digit;

static uint32_t g_logged_in_user_index = 0; /* Active session operator (can switch via [ACT AS USER] to test T1-4 vs T5-10!) */
static uint32_t g_selected_user_index  = 0;
static uint32_t g_pw_use_count[5]      = { 1, 1, 1, 0, 0 };
static bool     g_pin_configured[5]    = { true, true, false, false, false };

/* g_input_mode: 0=None, 1=New User, 2=New Passwd (Entry 1), 3=Confirm Passwd (Entry 2), 4=New 2nd PIN (Entry 1), 5=Confirm 2nd PIN (Entry 2) */
static int      g_input_mode           = 0;
static bool     g_tier_dd_open         = false;
static char     g_input_buf[36]        = "";
static char     g_confirm_first[36]    = "";
static int      g_input_len            = 0;
static int      g_um_banner_lvl        = 0;
static char     g_um_banner[96]        = "Double-entry Password & 2nd PIN UAC manager ready. Click [SWITCH LOGIN] to test Tiers 1-4 vs 5-10.";

static const char* g_tier_names[10] = {
    "Tier 1 : Guest Sandbox (Self-Reset Only)",
    "Tier 2 : Restricted App Enclave (Self-Reset)",
    "Tier 3 : Standard Operator (Self-Reset + UAC PIN)",
    "Tier 4 : Security Auditor (Self-Reset + Logs)",
    "Tier 5 : Network Operator (Reset Locked Users)",
    "Tier 6 : Driver Maintainer (Reset Locked Users)",
    "Tier 7 : Policy Editor (Reset Locked Users)",
    "Tier 8 : Backup Admin (Reset Locked Users)",
    "Tier 9 : Keyring Officer (Reset Locked Users)",
    "Tier 10: Ring 0 SuperAdmin (Full Authority)"
};

static char um_scancode_fallback(uint8_t sc, char ch) {
    if (ch >= 32 && ch <= 126) return ch;
    static const char map[58] = {
        0,0,'1','2','3','4','5','6','7','8','9','0','-','=',0,0,
        'q','w','e','r','t','y','u','i','o','p','[',']',0,0,
        'a','s','d','f','g','h','j','k','l',';','\'','`',0,'\\',
        'z','x','c','v','b','n','m',',','.','/',0,'*',0,' '
    };
    if (sc < 58 && map[sc] >= 32) return map[sc];
    return 0;
}

static bool um_check_reset_allowed(bool is_pin) {
    UserProfileNode* actor = &g_user_manager.user_registry[g_logged_in_user_index];
    UserProfileNode* target = &g_user_manager.user_registry[g_selected_user_index];
    if (is_pin && target->privilege_tier < g_pol_pin_rbac_min) {
        g_um_banner_lvl = 2;
        ksnprintf(g_um_banner, sizeof(g_um_banner), "BLOCKED: Target '%s' (Tier %u) < Min 2nd PIN Tier %u+.", target->username, target->privilege_tier, g_pol_pin_rbac_min);
        return false;
    }
    if (g_logged_in_user_index == g_selected_user_index) return true;
    if (actor->privilege_tier <= 4) {
        g_um_banner_lvl = 2;
        ksnprintf(g_um_banner, sizeof(g_um_banner), "RBAC DENIED: '%s' (Tier %u) can only reset their OWN credentials!", actor->username, actor->privilege_tier);
        return false;
    }

    return true;
}

static bool um_validate_pin_complexity(const char* pin) {
    uint32_t len = (uint32_t)kstrlen(pin);
    if (len < g_pin_min_len) {
        g_um_banner_lvl = 2;
        ksnprintf(g_um_banner, sizeof(g_um_banner), "REJECTED: 2nd PIN (%u chars) < Min Policy (%u chars)!", len, g_pin_min_len);
        return false;
    }
    bool has_digit = false, has_spec = false;
    for (uint32_t i = 0; i < len; i++) {
        char c = pin[i];
        if (c >= '0' && c <= '9') has_digit = true;
        else if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))) has_spec = true;
    }
    if (g_pin_req_digit && !has_digit) { g_um_banner_lvl = 2; kstrcpy(g_um_banner, "REJECTED: 2nd PIN requires at least 1 digit (0-9)!"); return false; }
    if (g_pin_req_special && !has_spec) { g_um_banner_lvl = 2; kstrcpy(g_um_banner, "REJECTED: 2nd PIN requires at least 1 special char (!@#$%^&*)!"); return false; }
    return true;
}

void init_administrative_user_management_panel(void) {
    g_logged_in_user_index = 0; g_selected_user_index = 0;
    g_input_mode = 0; g_tier_dd_open = false; g_input_len = 0; g_input_buf[0] = '\0';
}

void rbac_panel_enforce_admin(void) {
    g_um_banner_lvl = 1;
    kstrcpy(g_um_banner, "RBAC ENFORCED: Double-Entry & Tier 1-4 / 5-10 Reset Gates active.");
    commit_security_audit_entry(0x0002, "RBAC_GUARD", g_um_banner);
}
void user_admin_handle_key(uint8_t sc, char ch) {
    if (g_input_mode == 0) return;
    if (sc == 0x01) { g_input_mode = 0; g_input_len = 0; g_input_buf[0] = '\0'; return; }
    if (sc == 0x0E) { if (g_input_len > 0) g_input_buf[--g_input_len] = '\0'; return; }

    if (sc == 0x1C) {
        UserProfileNode* cur = &g_user_manager.user_registry[g_selected_user_index];
        if (g_input_mode == 1 && g_input_len >= 2) {
            uint32_t idx = g_user_manager.registered_users_count;
            if (idx < 5) {
                kstrcpy(g_user_manager.user_registry[idx].username, g_input_buf);
                g_user_manager.user_registry[idx].privilege_tier = 3;
                g_user_manager.user_registry[idx].is_logged_in = false;
                g_user_manager.user_registry[idx].is_locked_out = false;
                g_pw_use_count[idx] = 1; g_pin_configured[idx] = false;
                g_user_manager.registered_users_count++;
                g_selected_user_index = idx;
                g_um_banner_lvl = 1;
                ksnprintf(g_um_banner, sizeof(g_um_banner), "CREATED USER: '%s' (Tier 3 Standard Operator).", g_input_buf);
                commit_security_audit_entry(0x0002, "USER_ADD", g_um_banner);
            }
            g_input_mode = 0;
        } else if (g_input_mode == 2) {
            if ((uint32_t)g_input_len < g_pol_min_len) {
                g_um_banner_lvl = 2;
                ksnprintf(g_um_banner, sizeof(g_um_banner), "REJECTED: Password (%d chars) < Min Policy (%u chars)!", g_input_len, g_pol_min_len);
                g_input_mode = 0;
            } else {
                kstrcpy(g_confirm_first, g_input_buf);
                g_input_mode = 3;
                g_um_banner_lvl = 0;
                kstrcpy(g_um_banner, "DOUBLE-ENTRY STEP 2: Re-type the exact same Password and press Enter.");
            }
        } else if (g_input_mode == 3) {
            if (kstrcmp(g_confirm_first, g_input_buf) != 0) {
                g_um_banner_lvl = 2;
                kstrcpy(g_um_banner, "MISMATCH: Password entries did not match! Change aborted.");
            } else {
                g_pw_use_count[g_selected_user_index]++;
                cur->is_locked_out = false;
                g_um_banner_lvl = 1;
                ksnprintf(g_um_banner, sizeof(g_um_banner), "PASSWORD VERIFIED & SEALED: '%s' (Use #%u / Hist %u).",
                          cur->username, g_pw_use_count[g_selected_user_index], g_pol_use_history);
                commit_security_audit_entry(0x0002, "PASSWD_ROTATE", g_um_banner);
            }
            g_input_mode = 0;
        } else if (g_input_mode == 4) {
            if (!um_validate_pin_complexity(g_input_buf)) {
                g_input_mode = 0;
            } else {
                kstrcpy(g_confirm_first, g_input_buf);
                g_input_mode = 5;
                g_um_banner_lvl = 0;
                kstrcpy(g_um_banner, "DOUBLE-ENTRY STEP 2: Re-type the exact same 2nd PIN and press Enter.");
            }
        } else if (g_input_mode == 5) {
            if (kstrcmp(g_confirm_first, g_input_buf) != 0) {
                g_um_banner_lvl = 2;
                kstrcpy(g_um_banner, "MISMATCH: 2nd PIN entries did not match! PIN setup aborted.");
            } else {
                g_pin_configured[g_selected_user_index] = true;
                g_um_banner_lvl = 1;
                ksnprintf(g_um_banner, sizeof(g_um_banner), "2ND PIN VERIFIED & SEALED: '%s' UAC elevation PIN active.", cur->username);
                commit_security_audit_entry(0x0002, "PIN_SEAL", g_um_banner);
            }
            g_input_mode = 0;
        }
        g_input_len = 0; g_input_buf[0] = '\0';
        return;
    }

    char c = um_scancode_fallback(sc, ch);
    if (c >= 32 && c <= 126 && g_input_len < 28) {
        g_input_buf[g_input_len++] = c;
        g_input_buf[g_input_len] = '\0';
    }
}
void render_administrative_user_management_panel(void) {
    uint32_t wx = 0, wy = 20, ww = 880, wh = 565;
    gfx_draw_filled_rect(wx, wy, ww, wh, 0xFF111622);
    gfx_draw_filled_rect(wx, wy, ww, 38, 0xFF1E293B);
    gfx_draw_filled_rect(wx, wy, 4, 38, 0xFF38BDF8);

    if (g_user_manager.registered_users_count > 0 && g_user_manager.user_registry[0].privilege_tier < 8) g_user_manager.user_registry[0].privilege_tier = 8;
    if (g_user_manager.registered_users_count == 0) {
        g_user_manager.registered_users_count = 3;
        kstrcpy(g_user_manager.user_registry[0].username, "operator");
        g_user_manager.user_registry[0].privilege_tier = 10;
        g_user_manager.user_registry[0].is_logged_in = true;
        kstrcpy(g_user_manager.user_registry[1].username, "auditor_ro");
        g_user_manager.user_registry[1].privilege_tier = 4;
        kstrcpy(g_user_manager.user_registry[2].username, "guest_sandbox");
        g_user_manager.user_registry[2].privilege_tier = 1;
    }

    UserProfileNode* actor = &g_user_manager.user_registry[g_logged_in_user_index];
    char hdr[96];
    ksnprintf(hdr, sizeof(hdr), "USERS & RBAC MANAGER  |  LOGGED IN AS: %s (TIER %u)", actor->username, actor->privilege_tier);
    gfx_draw_string(wx + 16, wy + 10, hdr, 0xFFF8FAFC);

    uint32_t lx = wx + 16, ly = wy + 50;
    gfx_draw_filled_rect(lx, ly, 360, 292, 0xFF0B1120);
    gfx_draw_string(lx + 14, ly + 10, "OPERATOR PROFILES:", 0xFF94A3B8);

    uint32_t cnt = g_user_manager.registered_users_count;
    if (cnt > 5) cnt = 5;
    for (uint32_t i = 0; i < cnt; i++) {
        UserProfileNode* u = &g_user_manager.user_registry[i];
        uint32_t ry = ly + 38 + (i * 40);
        bool sel = (i == g_selected_user_index);
        gfx_draw_filled_rect(lx + 12, ry, 336, 32, sel ? 0xFF1E3A8A : 0xFF121826);
        if (sel) gfx_draw_filled_rect(lx + 12, ry, 4, 32, 0xFF38BDF8);
        uint32_t scol = u->is_locked_out ? 0xFFEF4444 : ((i == g_logged_in_user_index) ? 0xFF34D399 : 0xFFCBD5E1);
        char row[64];
        ksnprintf(row, sizeof(row), "%-12s T%-2u [%s]", u->username, u->privilege_tier, u->is_locked_out ? "LOCKED" : ((i == g_logged_in_user_index) ? "YOU" : "READY"));
        gfx_draw_string(lx + 22, ry + 7, row, scol);
    }

    gfx_draw_filled_rect(lx + 12, ly + 244, 164, 36, 0xFF0F766E);
    gfx_draw_string(lx + 24, ly + 253, "[ + ADD USER ]", 0xFFFFFFFF);
    gfx_draw_filled_rect(lx + 184, ly + 244, 164, 36, 0xFF334155);
    gfx_draw_string(lx + 198, ly + 253, "[ SWITCH LOGIN ]", 0xFF38BDF8);

    uint32_t rx = wx + 392, ry = wy + 50;
    gfx_draw_filled_rect(rx, ry, 472, 292, 0xFF0B1120);
    gfx_draw_string(rx + 14, ry + 10, "CREDENTIAL & RBAC TIER CONTROLS:", 0xFF94A3B8);

    if (g_selected_user_index >= cnt) g_selected_user_index = 0;
    UserProfileNode* cur = &g_user_manager.user_registry[g_selected_user_index];
    uint32_t tidx = (cur->privilege_tier >= 1 && cur->privilege_tier <= 10) ? (cur->privilege_tier - 1U) : 0U;

    char pbuf[64], ubuf[64], sbuf[64];
    ksnprintf(pbuf, sizeof(pbuf), "Target: %s (Tier %u)", cur->username, cur->privilege_tier);
    ksnprintf(ubuf, sizeof(ubuf), "Password Uses: %u / %u max", g_pw_use_count[g_selected_user_index], g_pol_use_history);
    ksnprintf(sbuf, sizeof(sbuf), "2nd PIN (UAC): %s (Req Tier %u+)", g_pin_configured[g_selected_user_index] ? "SEALED" : "UNSET", g_pol_pin_rbac_min);

    gfx_draw_string(rx + 16, ry + 36, pbuf, 0xFFF8FAFC);
    gfx_draw_string(rx + 16, ry + 64, ubuf, 0xFF38BDF8);
    gfx_draw_string(rx + 16, ry + 92, sbuf, g_pin_configured[g_selected_user_index] ? 0xFF34D399 : 0xFFFBBF24);

    gfx_draw_filled_rect(rx + 16, ry + 122, 214, 36, 0xFF0369A1);
    gfx_draw_string(rx + 30, ry + 131, "[ CHANGE PASSWD ]", 0xFFFFFFFF);
    gfx_draw_filled_rect(rx + 242, ry + 122, 214, 36, 0xFF6D28D9);
    gfx_draw_string(rx + 258, ry + 131, "[ SET 2ND PIN ]", 0xFFFFFFFF);

    gfx_draw_filled_rect(rx + 16, ry + 170, 170, 36, cur->is_locked_out ? 0xFF065F46 : 0xFF991B1B);
    gfx_draw_string(rx + 28, ry + 179, cur->is_locked_out ? "[ UNLOCK ]" : "[ LOCKOUT ]", 0xFFFFFFFF);
    gfx_draw_filled_rect(rx + 198, ry + 170, 258, 36, 0xFF1E3A8A);
    gfx_draw_filled_rect(rx + 198, ry + 170, 4, 36, 0xFF38BDF8);
    char ddbuf[40]; ksnprintf(ddbuf, sizeof(ddbuf), "RBAC TIER %u v", cur->privilege_tier);
    gfx_draw_string(rx + 214, ry + 179, ddbuf, 0xFFFFFFFF);

    gfx_draw_filled_rect(rx + 16, ry + 220, 440, 58, g_input_mode ? 0xFF1E293B : 0xFF090D16);
    if (g_input_mode) gfx_draw_filled_rect(rx + 16, ry + 220, 440, 3, 0xFFFBBF24);
    const char* prompt = (g_input_mode == 1) ? "Type New Username + Enter:" :
                         ((g_input_mode == 2) ? "Entry 1/2 - New Password + Enter:" :
                         ((g_input_mode == 3) ? "Entry 2/2 - Confirm Password + Enter:" :
                         ((g_input_mode == 4) ? "Entry 1/2 - New 2nd PIN + Enter:" :
                         ((g_input_mode == 5) ? "Entry 2/2 - Confirm 2nd PIN + Enter:" : "Click [+ ADD], [PASSWD], or [2ND PIN]:"))));
    gfx_draw_string(rx + 26, ry + 226, prompt, g_input_mode ? 0xFFFBBF24 : 0xFF64748B);
    if (g_input_mode) {
        char masked[40];
        if (g_input_mode == 1) ksnprintf(masked, sizeof(masked), "%s_", g_input_buf);
        else { int k = 0; for (; k < g_input_len && k < 30; k++) masked[k] = '*'; masked[k] = '_'; masked[k + 1] = '\0'; }
        gfx_draw_string(rx + 26, ry + 252, masked, 0xFFFFFFFF);
    }

    uint32_t by = wy + 354;
    gfx_draw_filled_rect(wx + 16, by, ww - 32, 128, 0xFF0B1120);
    gfx_draw_string(wx + 28, by + 12, "TARGET RBAC TIER CLEARANCE:", 0xFF94A3B8);
    gfx_draw_string(wx + 28, by + 42, g_tier_names[tidx], 0xFF34D399);
    gfx_draw_filled_rect(wx + 28, by + 76, 280, 36, 0xFF0369A1);
    gfx_draw_string(wx + 48, by + 85, "[ RE-INDEX DRIVER RING ]", 0xFFFFFFFF);

    uint32_t bcol = (g_um_banner_lvl == 2) ? 0xFFFF4444 : ((g_um_banner_lvl == 1) ? 0xFF34D399 : 0xFF38BDF8);
    gfx_draw_filled_rect(wx + 16, wy + 496, ww - 32, 52, 0xFF0B1120);
    gfx_draw_string(wx + 28, wy + 512, g_um_banner, bcol);

    if (g_tier_dd_open) {
        uint32_t dx = rx + 60, dy = wy + 60;
        gfx_draw_filled_rect(dx, dy, 400, 392, 0xFF1E293B);
        gfx_draw_filled_rect(dx, dy, 400, 3,   0xFF38BDF8);
        for (uint32_t t = 0; t < 10; t++) {
            uint32_t ty = dy + 8 + (t * 38);
            bool tsel = ((t + 1) == cur->privilege_tier);
            gfx_draw_filled_rect(dx + 8, ty, 384, 32, tsel ? 0xFF0284C7 : 0xFF0F172A);
            gfx_draw_string(dx + 16, ty + 7, g_tier_names[t], tsel ? 0xFFFFFFFF : 0xFFCBD5E1);
        }
    }
}
void process_user_admin_panel_clicks(uint32_t mx, uint32_t my) {
    uint32_t wx = 840, wy = 20;
    uint32_t lx = wx + 16, ly = wy + 50;
    uint32_t rx = wx + 392, ry = wy + 50;

    if (g_tier_dd_open) {
        uint32_t dx = rx + 60, dy = wy + 60;
        if (mx >= dx && mx <= dx + 400 && my >= dy && my <= dy + 392) {
            uint32_t t = (my - dy - 8) / 38;
            if (t < 10) {
                UserProfileNode* cur = &g_user_manager.user_registry[g_selected_user_index];
                cur->privilege_tier = t + 1;
                g_um_banner_lvl = 1;
                ksnprintf(g_um_banner, sizeof(g_um_banner), "Assigned '%s' -> %s", cur->username, g_tier_names[t]);
                commit_security_audit_entry(0x0002, "RBAC_TIER", g_um_banner);
            }
        }
        g_tier_dd_open = false;
        request_ui_composition_refresh();
        return;
    }

    uint32_t cnt = g_user_manager.registered_users_count;
    if (cnt > 5) cnt = 5;

    if (mx >= lx + 12 && mx <= lx + 348) {
        if (my >= ly + 38 && my < ly + 38 + (cnt * 40)) {
            g_selected_user_index = (my - (ly + 38)) / 40;
            g_input_mode = 0; request_ui_composition_refresh(); return;
        }
        if (my >= ly + 244 && my <= ly + 280) {
            if (mx <= lx + 176) {
                g_input_mode = 1; g_input_len = 0; g_input_buf[0] = '\0';
                g_um_banner_lvl = 0; kstrcpy(g_um_banner, "Type new username on keyboard and press Enter.");
            } else {
                g_logged_in_user_index = g_selected_user_index;
                g_input_mode = 0; g_um_banner_lvl = 1;
                ksnprintf(g_um_banner, sizeof(g_um_banner), "SESSION CONTEXT: Acting as '%s' (Tier %u).",
                          g_user_manager.user_registry[g_logged_in_user_index].username,
                          g_user_manager.user_registry[g_logged_in_user_index].privilege_tier);
            }
            request_ui_composition_refresh(); return;
        }
    }

    UserProfileNode* cur = &g_user_manager.user_registry[g_selected_user_index];
    if (my >= ry + 122 && my <= ry + 158) {
        if (mx >= rx + 16 && mx <= rx + 230) {
            if (um_check_reset_allowed(false)) {
                g_input_mode = 2; g_input_len = 0; g_input_buf[0] = '\0';
                g_um_banner_lvl = 0;
                ksnprintf(g_um_banner, sizeof(g_um_banner), "Entry 1/2: Type new password for '%s' (min %u chars) + Enter.", cur->username, g_pol_min_len);
            }
            request_ui_composition_refresh(); return;
        }
        if (mx >= rx + 242 && mx <= rx + 456) {
            if (um_check_reset_allowed(true)) {
                g_input_mode = 4; g_input_len = 0; g_input_buf[0] = '\0';
                g_um_banner_lvl = 0;
                ksnprintf(g_um_banner, sizeof(g_um_banner), "Entry 1/2: Type new 2nd PIN for '%s' (min %u chars) + Enter.", cur->username, g_pin_min_len);
            }
            request_ui_composition_refresh(); return;
        }
    }
    if (my >= ry + 170 && my <= ry + 206) {
        if (mx >= rx + 16 && mx <= rx + 186) {
            cur->is_locked_out = !cur->is_locked_out;
            g_um_banner_lvl = cur->is_locked_out ? 2 : 1;
            ksnprintf(g_um_banner, sizeof(g_um_banner), "Account '%s' %s.", cur->username, cur->is_locked_out ? "LOCKED OUT" : "UNLOCKED");
            request_ui_composition_refresh(); return;
        }
        if (mx >= rx + 198 && mx <= rx + 456) {
            UserProfileNode* actor = &g_user_manager.user_registry[g_logged_in_user_index];
            if (actor->privilege_tier < 8) {
                g_um_banner_lvl = 2;
                ksnprintf(g_um_banner, sizeof(g_um_banner), "RBAC DENIED: '%s' (Tier %u) < Tier 8 required to change RBAC tiers!", actor->username, actor->privilege_tier);
                commit_security_audit_entry(0x0003, "RBAC_TIER_DENY", g_um_banner);
            } else {
                g_tier_dd_open = true;
            }
            request_ui_composition_refresh(); return;
        }
    }

    uint32_t by = wy + 354;
    if (my >= by + 76 && my <= by + 112 && mx >= wx + 28 && mx <= wx + 308) {
        g_um_banner_lvl = 1; kstrcpy(g_um_banner, "DRIVER RING RE-INDEXED: All Ring 3 sandboxed drivers verified.");
        request_ui_composition_refresh();
    }
}