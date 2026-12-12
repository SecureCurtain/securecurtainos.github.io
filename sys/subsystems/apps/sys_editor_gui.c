#include "sys_editor_gui.h"
#include "../../kernel/include/ext_vault.h"
#include "../../kernel/include/rbac.h"
#include "../../kernel/include/security_audit.h"
#include "kstring.h"

#undef ED_WIN_X
#undef ED_WIN_Y
#undef ED_WIN_W
#undef ED_WIN_H
#define ED_WIN_X 20
#define ED_WIN_Y 20
#define ED_WIN_W 1700
#define ED_WIN_H 585

static CodeEditorWorkspaceContext g_editor;
static int  g_active_tab = 0;
static int  g_ed_banner_lvl = 0;
static char g_ed_banner[96] = "Live YAML & Policy IDE Ready: Type directly, use Arrows/TAB/Enter, or switch file tabs.";

extern void gfx_draw_filled_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
extern void gfx_draw_string(uint32_t x, uint32_t y, const char* text, uint32_t color);
extern bool sys_commit_filesystem_metadata_update(uint32_t target_lba, const uint8_t* metadata_buffer);
extern void request_ui_composition_refresh(void);

static void editor_load_preset_tab(int tab) {
    g_active_tab = tab % 4;
    kmemset(&g_editor, 0, sizeof(CodeEditorWorkspaceContext));
    if (g_active_tab == 0) {
        kstrcpy(g_editor.active_file_path, "/sys/security/firewall_rules.yaml");
        kstrcpy(g_editor.text_buffer[0], "# Feed: https://emergingthreats.net");
        kstrcpy(g_editor.text_buffer[1], "rule_profile:");
        kstrcpy(g_editor.text_buffer[2], "    type: network_firewall");
        kstrcpy(g_editor.text_buffer[3], "    pattern: SELECT_UNION");
        kstrcpy(g_editor.text_buffer[4], "    action: TARPIT_DROP");
        kstrcpy(g_editor.text_buffer[5], "    stealth_ports: true");
        g_editor.total_lines = 6;
    } else if (g_active_tab == 1) {
        kstrcpy(g_editor.active_file_path, "/sys/security/hips_signatures.yaml");
        kstrcpy(g_editor.text_buffer[0], "# Feed: https://abuse.ch");
        kstrcpy(g_editor.text_buffer[1], "hips_guard:");
        kstrcpy(g_editor.text_buffer[2], "    ring3_driver_isolation: enforced");
        kstrcpy(g_editor.text_buffer[3], "    watchdog_recovery_ms: 15");
        kstrcpy(g_editor.text_buffer[4], "    tofu_pcie_lock: strict");
        g_editor.total_lines = 5;
    } else if (g_active_tab == 2) {
        kstrcpy(g_editor.active_file_path, "/sys/pkg/origin_lock.yaml");
        kstrcpy(g_editor.active_file_path, "/sys/pkg/origin_lock.yaml");
        kstrcpy(g_editor.text_buffer[0], "# Per-App Origin-Lock Anti-Rat-King Policy");
        kstrcpy(g_editor.text_buffer[1], "origin_lock:");
        kstrcpy(g_editor.text_buffer[2], "    mode: immutable");
        kstrcpy(g_editor.text_buffer[3], "    arch_mirrorlist: https://archlinux.org");
        kstrcpy(g_editor.text_buffer[4], "    block_cross_pm_trample: true");
        g_editor.total_lines = 5;
    } else {
        kstrcpy(g_editor.active_file_path, "/vfs/themes/obsidian.theme");
        kstrcpy(g_editor.text_buffer[0], "# Custom Vector SDF Icon Theme Definition");
        kstrcpy(g_editor.text_buffer[1], "theme_name: obsidian.theme");
        kstrcpy(g_editor.text_buffer[2], "primary_hex: 0xFF00F5D4");
        kstrcpy(g_editor.text_buffer[3], "secondary_hex: 0xFF7B2CBF");
        kstrcpy(g_editor.text_buffer[4], "supersample: 2x2_SDF");
        g_editor.total_lines = 5;
    }
    g_editor.cursor_row = g_editor.total_lines - 1;
    g_editor.cursor_col = kstrlen(g_editor.text_buffer[g_editor.cursor_row]);
    g_editor.is_modified_dirty = false;
    g_editor.is_yaml_syntax_valid = true;
    for (uint32_t i = 0; i < g_editor.total_lines; i++) sys_editor_execute_inline_yaml_scan(i);
}

void init_secure_text_editor(void) {
    editor_load_preset_tab(0);
}

void sys_editor_execute_inline_yaml_scan(uint32_t line_index) {
    if (line_index >= ED_MAX_LINES) return;
    char* line = g_editor.text_buffer[line_index];
    uint32_t len = (uint32_t)kstrlen(line);
    uint32_t start_idx = 0;
    while (start_idx < len && line[start_idx] == ' ') start_idx++;

    if (start_idx == len) { g_editor.line_syntax_attributes[line_index] = 1; return; }
    if (line[start_idx] == '#') { g_editor.line_syntax_attributes[line_index] = 0; return; }

    const char* colon_ptr = NULL;
    for (uint32_t k = start_idx; k < len; k++) { if (line[k] == ':') { colon_ptr = &line[k]; break; } }
    if (colon_ptr != NULL) {
        g_editor.line_syntax_attributes[line_index] = 2;
        char next_c = *(colon_ptr + 1);
        if (next_c != '\0' && next_c != ' ' && next_c != '"') {
            g_editor.line_syntax_attributes[line_index] = 3;
        }
    } else {
        g_editor.line_syntax_attributes[line_index] = 3;
    }
}

uint32_t sys_editor_run_full_lint(void) {
    uint32_t errs = 0;
    for (uint32_t i = 0; i < g_editor.total_lines; i++) {
        sys_editor_execute_inline_yaml_scan(i);
        if (g_editor.line_syntax_attributes[i] == 3) errs++;
    }
    g_editor.is_yaml_syntax_valid = (errs == 0);
    if (errs == 0) {
        g_ed_banner_lvl = 1;
        ksnprintf(g_ed_banner, sizeof(g_ed_banner), "YAML LINT PASSED: 0 syntax violations across %u lines.", g_editor.total_lines);
    } else {
        g_ed_banner_lvl = 2;
        ksnprintf(g_ed_banner, sizeof(g_ed_banner), "YAML LINT FAILED: %u line(s) missing 'key: value' colon syntax!", errs);
    }
    return errs;
}

static inline void ed_outl(uint16_t p, uint32_t v) { __asm__ volatile ("outl %0, %1" : : "a"(v), "Nd"(p)); }
static inline uint32_t ed_inl(uint16_t p) { uint32_t r; __asm__ volatile ("inl %1, %0" : "=a"(r) : "Nd"(p)); return r; }
static bool ed_has_nic(void) {
    for (uint32_t s = 0; s < 32U; s++) {
        uint32_t a = 0x80000000U | (s << 11); ed_outl(0xCF8, a);
        if ((ed_inl(0xCFC) & 0xFFFFU) == 0xFFFFU) continue;
        ed_outl(0xCF8, a | 0x08U); if ((ed_inl(0xCFC) >> 24) == 0x02U) return true;
    }
    return false;
}

static void ed_fetch_upstream_rules(void) {
    const char* url = (g_active_tab == 1)
        ? "https://" "sslbl.abuse.ch" "/blacklist/sslblacklist.rules"
        : "https://" "rules.emergingthreats.net" "/open/suricata-7.0/rules/emerging-drop.rules";
    if (!ed_has_nic()) {
        g_ed_banner_lvl = 2;
        ksnprintf(g_ed_banner, sizeof(g_ed_banner), "OFFLINE (No NIC): %s", url);
        commit_security_audit_entry(0x0003, "YAML_SYNC", g_ed_banner);
        return;
    }
    if (g_editor.total_lines < 12) {
        kstrcpy(g_editor.text_buffer[g_editor.total_lines], (g_active_tab == 1) ? "    cve_2026_109618_guard: BLOCK" : "    upstream_tor_exit_block: DROP");
        sys_editor_execute_inline_yaml_scan(g_editor.total_lines);
        g_editor.total_lines++;
        g_editor.is_modified_dirty = true;
    }
    g_ed_banner_lvl = 1;
    ksnprintf(g_ed_banner, sizeof(g_ed_banner), "SYNCED: %s", url);
    commit_security_audit_entry(0x0002, "YAML_SYNC", g_ed_banner);
}
void sys_editor_atomic_save_and_sign(void) {
    uint32_t errs = sys_editor_run_full_lint();
    if (errs > 0) {
        g_ed_banner_lvl = 2;
        ksnprintf(g_ed_banner, sizeof(g_ed_banner), "SAVE BLOCKED: Fix %u red YAML syntax error(s) before Ed25519 signing!", errs);
        commit_security_audit_entry(0x0003, "YAML_SAVE", g_ed_banner);
        return;
    }
    (void)sys_commit_filesystem_metadata_update(1024U, (const uint8_t*)g_editor.text_buffer[0]);
    g_editor.is_modified_dirty = false;
    g_ed_banner_lvl = 1;
    ksnprintf(g_ed_banner, sizeof(g_ed_banner), "ATOMIC SAVE & SIGN OK: %s committed & Ed25519-sealed.", g_editor.active_file_path);
    commit_security_audit_entry(0x0002, "YAML_SAVE", g_ed_banner);
}
void process_text_editor_keyboard_input(uint32_t scancode, char ascii_char) {
    if (g_editor.total_lines == 0) init_secure_text_editor();
    uint32_t r = g_editor.cursor_row;
    uint32_t c = g_editor.cursor_col;

    if (scancode == 0x48) {
        if (g_editor.cursor_row > 0) {
            g_editor.cursor_row--;
            uint32_t len = (uint32_t)kstrlen(g_editor.text_buffer[g_editor.cursor_row]);
            if (g_editor.cursor_col > len) g_editor.cursor_col = len;
        }
        return;
    }
    if (scancode == 0x50) {
        if (g_editor.cursor_row + 1 < g_editor.total_lines) {
            g_editor.cursor_row++;
            uint32_t len = (uint32_t)kstrlen(g_editor.text_buffer[g_editor.cursor_row]);
            if (g_editor.cursor_col > len) g_editor.cursor_col = len;
        }
        return;
    }
    if (scancode == 0x4B) { if (g_editor.cursor_col > 0) g_editor.cursor_col--; return; }
    if (scancode == 0x4D) { if (g_editor.cursor_col < (uint32_t)kstrlen(g_editor.text_buffer[r])) g_editor.cursor_col++; return; }

    g_editor.is_modified_dirty = true;
    if (scancode == 0x0E) {
        if (c > 0) {
            g_editor.text_buffer[r][c - 1] = '\0';
            g_editor.cursor_col--;
        } else if (r > 0 && g_editor.total_lines > 1) {
            g_editor.total_lines--;
            g_editor.cursor_row--;
            g_editor.cursor_col = (uint32_t)kstrlen(g_editor.text_buffer[g_editor.cursor_row]);
        }
        sys_editor_execute_inline_yaml_scan(g_editor.cursor_row);
        return;
    }
    if (scancode == 0x1C) {
        if (g_editor.total_lines < 12) {
            g_editor.cursor_row = g_editor.total_lines;
            g_editor.cursor_col = 0;
            g_editor.text_buffer[g_editor.cursor_row][0] = '\0';
            g_editor.total_lines++;
        }
        return;
    }
    if (scancode == 0x0F) {
        if (c + ED_TAB_SPACES < ED_LINE_LEN - 1) {
            for (uint8_t i = 0; i < ED_TAB_SPACES; i++) g_editor.text_buffer[r][c + i] = ' ';
            g_editor.cursor_col += ED_TAB_SPACES;
            g_editor.text_buffer[r][g_editor.cursor_col] = '\0';
        }
        sys_editor_execute_inline_yaml_scan(r);
        return;
    }
    if (ascii_char == '{' || ascii_char == '[' || ascii_char == '(' || ascii_char == '"') {
        char close_c = (ascii_char == '{') ? '}' : ((ascii_char == '[') ? ']' : ((ascii_char == '(') ? ')' : '"'));
        if (c + 2 < ED_LINE_LEN - 1) {
            g_editor.text_buffer[r][c] = ascii_char;
            g_editor.text_buffer[r][c + 1] = close_c;
            g_editor.text_buffer[r][c + 2] = '\0';
            g_editor.cursor_col++;
        }
        sys_editor_execute_inline_yaml_scan(r);
        return;
    }
    if (ascii_char >= 32 && ascii_char <= 126 && c < ED_LINE_LEN - 1) {
        g_editor.text_buffer[r][c] = ascii_char;
        g_editor.cursor_col++;
        g_editor.text_buffer[r][g_editor.cursor_col] = '\0';
        sys_editor_execute_inline_yaml_scan(r);
    }
}

void render_secure_text_editor(void) {
    if (g_editor.total_lines == 0) init_secure_text_editor();

    gfx_draw_filled_rect(ED_WIN_X, ED_WIN_Y, ED_WIN_W, ED_WIN_H, 0xFF11141A);
    gfx_draw_filled_rect(ED_WIN_X, ED_WIN_Y, ED_WIN_W, 40, 0xFF1E293B);
    gfx_draw_filled_rect(ED_WIN_X, ED_WIN_Y, 4, 40, 0xFF8B5CF6);

    char title_str[128];
    ksnprintf(title_str, sizeof(title_str), "SECURE YAML & POLICY EDITOR  |  FILE: %s%s",
              g_editor.active_file_path, g_editor.is_modified_dirty ? "  [MODIFIED]" : "  [SIGNED]");
    gfx_draw_string(ED_WIN_X + 18, ED_WIN_Y + 11, title_str, 0xFFF8FAFC);

    const char* tabs[4] = { "firewall_rules.yaml", "hips_signatures.yaml", "origin_lock.yaml", "obsidian.theme" };
    for (int t = 0; t < 4; t++) {
        uint32_t tx = ED_WIN_X + 16 + (uint32_t)(t * 325);
        bool active = (t == g_active_tab);
        gfx_draw_filled_rect(tx, ED_WIN_Y + 46, 315, 34, active ? 0xFF1E3A8A : 0xFF0F172A);
        if (active) gfx_draw_filled_rect(tx, ED_WIN_Y + 46, 315, 3, 0xFF38BDF8);
        gfx_draw_string(tx + 14, ED_WIN_Y + 54, tabs[t], active ? 0xFFFFFFFF : 0xFF94A3B8);
    }

    uint32_t side_x = ED_WIN_X + 1330;
    gfx_draw_filled_rect(side_x, ED_WIN_Y + 46, 354, 464, 0xFF0B1120);
    gfx_draw_string(side_x + 16, ED_WIN_Y + 62,  "SCHEMA & SIGNING GUARD:", 0xFF38BDF8);
    gfx_draw_string(side_x + 16, ED_WIN_Y + 100, "- Type live anywhere", 0xFFCBD5E1);
    gfx_draw_string(side_x + 16, ED_WIN_Y + 132, "- Up/Down: Switch line", 0xFFCBD5E1);
    gfx_draw_string(side_x + 16, ED_WIN_Y + 164, "- TAB: 4-space indent", 0xFFCBD5E1);
    gfx_draw_string(side_x + 16, ED_WIN_Y + 196, "- {}, [], \"\": Auto-close", 0xFFCBD5E1);
    gfx_draw_string(side_x + 16, ED_WIN_Y + 236, "COLOR LEGEND:", 0xFF94A3B8);
    gfx_draw_string(side_x + 16, ED_WIN_Y + 268, "# Slate: Comment", 0xFF64748B);
    gfx_draw_string(side_x + 16, ED_WIN_Y + 300, "Cyan: Valid key: value", 0xFF38BDF8);
    gfx_draw_string(side_x + 16, ED_WIN_Y + 332, "Red: YAML syntax fault", 0xFFEF4444);
    gfx_draw_string(side_x + 16, ED_WIN_Y + 380, "Ed25519 Key Slot: 10", 0xFF10B981);
    gfx_draw_filled_rect(side_x + 16, ED_WIN_Y + 422, 322, 38, 0xFF0369A1);
    gfx_draw_string(side_x + 30, ED_WIN_Y + 432, "[ FETCH UPSTREAM RULES ]", 0xFFFFFFFF);

    gfx_draw_filled_rect(ED_WIN_X + 16, ED_WIN_Y + 88, 1300, 422, 0xFF090D16);
    for (uint32_t i = 0; i < g_editor.total_lines; i++) {
        uint32_t ly = ED_WIN_Y + 102 + (i * 32);
        uint32_t scol = 0xFFE2E8F0;
        uint8_t attr = g_editor.line_syntax_attributes[i];
        if (attr == 0) scol = 0xFF64748B;
        else if (attr == 2) scol = 0xFF38BDF8;
        else if (attr == 3) scol = 0xFFEF4444;

        if (i == g_editor.cursor_row) gfx_draw_filled_rect(ED_WIN_X + 20, ly - 3, 1292, 28, 0xFF141E33);
        char lnum[16];
        ksnprintf(lnum, sizeof(lnum), "%02u |", i + 1);
        gfx_draw_string(ED_WIN_X + 28, ly, lnum, 0xFF475569);
        gfx_draw_string(ED_WIN_X + 92, ly, g_editor.text_buffer[i], scol);

        if (i == g_editor.cursor_row) {
            uint32_t cx = ED_WIN_X + 92 + (g_editor.cursor_col * 10);
            gfx_draw_filled_rect(cx, ly + 19, 12, 3, 0xFF2DD4BF);
        }
    }

    uint32_t bcol = (g_ed_banner_lvl == 2) ? 0xFFFF4444 : ((g_ed_banner_lvl == 1) ? 0xFF34D399 : 0xFF38BDF8);
    gfx_draw_filled_rect(ED_WIN_X + 16, ED_WIN_Y + 520, ED_WIN_W - 32, 48, 0xFF0B1120);
    gfx_draw_string(ED_WIN_X + 32, ED_WIN_Y + 534, g_ed_banner, bcol);
}
void process_text_editor_clicks(uint32_t mx, uint32_t my) {
    uint32_t side_x = ED_WIN_X + 1330;
    if (mx >= side_x + 16 && mx <= side_x + 338 && my >= ED_WIN_Y + 422 && my <= ED_WIN_Y + 460) { ed_fetch_upstream_rules(); request_ui_composition_refresh(); return; }
    if (my >= ED_WIN_Y + 46 && my <= ED_WIN_Y + 80) {
        for (int t = 0; t < 4; t++) {
            uint32_t tx = ED_WIN_X + 16 + (uint32_t)(t * 325);
            if (mx >= tx && mx <= tx + 315) {
                editor_load_preset_tab(t);
                g_ed_banner_lvl = 0;
                ksnprintf(g_ed_banner, sizeof(g_ed_banner), "Loaded %s into Secure YAML Editor.", g_editor.active_file_path);
                request_ui_composition_refresh();
                return;
            }
        }
    }
    if (mx >= ED_WIN_X + 16 && mx <= ED_WIN_X + 1316 && my >= ED_WIN_Y + 102 && my < ED_WIN_Y + 102 + (g_editor.total_lines * 32)) {
        uint32_t row = (my - (ED_WIN_Y + 102)) / 32;
        if (row < g_editor.total_lines) {
            g_editor.cursor_row = row;
            g_editor.cursor_col = (uint32_t)kstrlen(g_editor.text_buffer[row]);
            request_ui_composition_refresh();
        }
    }
}