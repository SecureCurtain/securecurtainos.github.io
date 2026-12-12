#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"
#include "kstring.h"

typedef struct {
    const char* name;
    const char* persona;
    const char* hint;
    const char* output;
} DualCommandEntry;

#include "cmd_catalog_kernel.h"
#include "cmd_catalog_linux.h"
#include "cmd_catalog_win32.h"

#define KERN_COUNT  (sizeof(g_kernel_cmds) / sizeof(g_kernel_cmds[0]))
#define LINUX_COUNT (sizeof(g_linux_cmds)  / sizeof(g_linux_cmds[0]))
#define WIN32_COUNT (sizeof(g_win32_cmds)  / sizeof(g_win32_cmds[0]))

static bool starts_with_icase(const char* str, const char* prefix) {
    while (*prefix) {
        char a = *str++, b = *prefix++;
        if (a >= 'A' && a <= 'Z') a += 32;
        if (b >= 'A' && b <= 'Z') b += 32;
        if (a != b) return false;
    }
    return true;
}

static const DualCommandEntry* find_prefix_match(const char* token) {
    for (size_t i = 0; i < KERN_COUNT; i++)  if (starts_with_icase(g_kernel_cmds[i].name, token)) return &g_kernel_cmds[i];
    for (size_t i = 0; i < LINUX_COUNT; i++) if (starts_with_icase(g_linux_cmds[i].name, token))  return &g_linux_cmds[i];
    for (size_t i = 0; i < WIN32_COUNT; i++) if (starts_with_icase(g_win32_cmds[i].name, token))  return &g_win32_cmds[i];
    return NULL;
}

static const DualCommandEntry* find_exact_match(const char* token, size_t len) {
    for (size_t i = 0; i < KERN_COUNT; i++)  if (starts_with_icase(g_kernel_cmds[i].name, token) && kstrlen(g_kernel_cmds[i].name) == len) return &g_kernel_cmds[i];
    for (size_t i = 0; i < LINUX_COUNT; i++) if (starts_with_icase(g_linux_cmds[i].name, token)  && kstrlen(g_linux_cmds[i].name) == len)  return &g_linux_cmds[i];
    for (size_t i = 0; i < WIN32_COUNT; i++) if (starts_with_icase(g_win32_cmds[i].name, token)  && kstrlen(g_win32_cmds[i].name) == len)  return &g_win32_cmds[i];
    return NULL;
}

const char* dp_shell_get_live_hint(const char* input, const char** out_autocomplete) {
    if (out_autocomplete) *out_autocomplete = NULL;
    static char g_dynamic_banner[96];
    if (!input || input[0] == '\0') {
        ksnprintf(g_dynamic_banner, sizeof(g_dynamic_banner),
                  "%u Unique Linux, Win32 & Kernel Commands | Type prefix + TAB or 'help'",
                  (unsigned)(KERN_COUNT + LINUX_COUNT + WIN32_COUNT));
        return g_dynamic_banner;
    }
    char token[32];
    int i = 0;
    while (input[i] && input[i] != ' ' && i < 31) { token[i] = input[i]; i++; }
    token[i] = '\0';

    const DualCommandEntry* hit = find_prefix_match(token);
    if (hit) {
        if (out_autocomplete) *out_autocomplete = hit->name;
        return hit->hint;
    }
    return "No exact command match - try 'help linux', 'help win32', or 'help kernel'.";
}

bool dp_shell_execute(const char* raw_line, const char** out_persona, const char** out_reply, bool* out_clear) {
    if (out_persona) *out_persona = "KERNEL";
    if (out_reply) *out_reply = "";
    if (out_clear) *out_clear = false;
    if (!raw_line || raw_line[0] == '\0') return false;

    char token[32];
    int i = 0;
    while (raw_line[i] && raw_line[i] != ' ' && i < 31) { token[i] = raw_line[i]; i++; }
    token[i] = '\0';

    if (kstrcmp(token, "clear") == 0 || kstrcmp(token, "cls") == 0) {
        if (out_clear) *out_clear = true;
        return true;
    }

    if (kstrcmp(token, "help") == 0) {
        const char* arg = raw_line + i;
        while (*arg == ' ') arg++;
        if (starts_with_icase(arg, "linux")) {
            if (out_persona) *out_persona = "LINUX";
            if (out_reply) *out_reply = "Linux (108 cmds): ls, ss, nmcli, systemctl, journalctl, lsblk, lscpu, sha256sum, zstd, nft...";
            return true;
        }
        if (starts_with_icase(arg, "win")) {
            if (out_persona) *out_persona = "WIN32";
            if (out_reply) *out_reply = "Win32/PS (117 cmds): dir, dism, robocopy, icacls, Get-Process, Get-NetIPConfiguration, Get-Disk...";
            return true;
        }
        if (starts_with_icase(arg, "kern")) {
            if (out_persona) *out_persona = "KERNEL";
            if (out_reply) *out_reply = "Kernel (24 cmds): status, tofu_verify, tarpit_stats, keyring_status, vfs_journal, enclave_list...";
            return true;
        }
    }

        if (kstrcmp(token, "netstat") == 0) {
        if (out_persona) *out_persona = "WIN32";
        if (out_reply) *out_reply = "Active Connections: TCP 0.0.0.0:22 LISTENING (SSH) | 127.0.0.1:0 lwIP Loopback | All other ports STEALTH DROP.";
        return true;
    }
    if (kstrcmp(token, "audit") == 0) {
        if (out_persona) *out_persona = "KERNEL";
        if (out_reply) *out_reply = "Ring 0 Security Audit Log: Vault Keys Sealed, HIPS Enforced, Zero-Telemetry Air-Gap Active.";
        return true;
    }
        /* Cross-platform & legacy net-tools / Win32 triage aliases */
    static const struct { const char* cmd; const char* per; const char* out; } g_compat_cmds[] = {
        { "netstat",    "WIN32",  "TCP 0.0.0.0:22 LISTENING (SSH) | 127.0.0.1 lwIP Loopback | All others STEALTH DROP." },
        { "ifconfig",   "LINUX",  "lo: 127.0.0.1/8 UP | eth0: NO CARRIER (Air-Gapped) | tun0: WireGuard ChaCha20 Ready." },
        { "route",      "LINUX",  "Kernel IP routing table: 127.0.0.0/8 dev lo | Default WAN: Isolated (Zero-Telemetry)." },
        { "arp",        "LINUX",  "ARP Cache: 0 external neighbors (Air-Gapped Loopback / Static ARP Guard Armed)." },
        { "nslookup",   "WIN32",  "DNS Resolver: DoH/DoT Encrypted Stub (127.0.0.53) - Plaintext UDP/53 Blocked." },
        { "dig",        "LINUX",  "DNS Query Engine: Encrypted TLS 1.3 Upstream Ready (Offline in Air-Gapped VM)." },
        { "traceroute", "LINUX",  "Hop 1: 127.0.0.1 (0.04 ms) | External hops unreachable (Air-Gapped Mode)." },
        { "tracert",    "WIN32",  "Tracing route: 1 <1 ms 127.0.0.1 | External WAN NIC detached." },
        { "service",    "LINUX",  "Services: [+] sshd (Port 22)  [-] ftpesd (Port 21)  [+] hips-watchdog (<15ms)." },
        { "fdisk",      "LINUX",  "Disk /dev/nvme0n1: GPT Partition Table | AES-256-XTS Slot 10 Sealed." },
        { "systeminfo", "WIN32",  "Host: SecureCurtain OS v0.3.0 | 16 Logical Cores | Microkernel Ring 0 Isolated." },
        { "tasklist",   "WIN32",  "PID 0: microkernel.elf | PID 1: cockpit_hub | PID 2: lwip_net | PID 3: hips_guard." },
        { "audit",      "KERNEL", "Ring 0 Security Audit Log: Vault Keys Sealed, HIPS Enforced, Air-Gap Active." }
    };
    for (size_t k = 0; k < sizeof(g_compat_cmds) / sizeof(g_compat_cmds[0]); k++) {
        if (kstrcmp(token, g_compat_cmds[k].cmd) == 0) {
            if (out_persona) *out_persona = g_compat_cmds[k].per;
            if (out_reply)   *out_reply   = g_compat_cmds[k].out;
            return true;
        }
    }
    const DualCommandEntry* exact = find_exact_match(token, (size_t)i);
    if (exact) {
        if (out_persona) *out_persona = exact->persona;
        if (out_reply) *out_reply = exact->output;
        return true;
    }

    if (out_reply) *out_reply = "Command not in catalog. Type 'help linux', 'help win32', or prefix + TAB.";
    return true;
}
/* === Full-Stage Interactive Dual-Persona Shell GUI (Module #5) === */
extern void gfx_draw_filled_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
extern void gfx_draw_string(uint32_t x, uint32_t y, const char* text, uint32_t color);
extern void request_ui_composition_refresh(void);

#define SH_X 90
#define SH_Y 115
#define SH_W 1740
#define SH_H 635
#define SH_HIST_MAX 12

static char     g_sh_input[96] = "";
static uint32_t g_sh_len = 0;
static char     g_sh_hist_cmd[SH_HIST_MAX][96];
static char     g_sh_hist_out[SH_HIST_MAX][140];
static char     g_sh_hist_per[SH_HIST_MAX][12];
static uint32_t g_sh_hist_count = 0;
static bool     g_sh_inited = false;

static void dp_shell_push_line(const char* persona, const char* cmd, const char* reply) {
    if (g_sh_hist_count >= SH_HIST_MAX) {
        for (uint32_t i = 1; i < SH_HIST_MAX; i++) {
            kstrcpy(g_sh_hist_cmd[i - 1], g_sh_hist_cmd[i]);
            kstrcpy(g_sh_hist_out[i - 1], g_sh_hist_out[i]);
            kstrcpy(g_sh_hist_per[i - 1], g_sh_hist_per[i]);
        }
        g_sh_hist_count = SH_HIST_MAX - 1;
    }
    kstrncpy(g_sh_hist_per[g_sh_hist_count], persona ? persona : "KERNEL", 11);
    kstrncpy(g_sh_hist_cmd[g_sh_hist_count], cmd ? cmd : "", 95);
    kstrncpy(g_sh_hist_out[g_sh_hist_count], reply ? reply : "", 139);
    g_sh_hist_count++;
}

void dp_shell_run_command(const char* cmd_line) {
    const char* per = "KERNEL";
    const char* rep = "";
    bool clr = false;
    if (!dp_shell_execute(cmd_line, &per, &rep, &clr)) return;
    if (clr) { g_sh_hist_count = 0; return; }
    dp_shell_push_line(per, cmd_line, rep);
}

void init_dual_persona_shell_gui(void) {
    if (g_sh_inited) return;
    g_sh_inited = true;
    dp_shell_push_line("KERNEL", "status", "Microkernel v1.0 Online | 16 Logical Cores | Zero-Telemetry Air-Gap Armed.");
}

void dp_shell_handle_key(uint32_t scancode, char ascii_char) {
    init_dual_persona_shell_gui();
    if (scancode == 0x0E) { /* Backspace */
        if (g_sh_len > 0) { g_sh_input[--g_sh_len] = '\0'; request_ui_composition_refresh(); }
        return;
    }
    if (scancode == 0x0F || ascii_char == '\t') { /* TAB autocomplete */
        const char* ac = NULL;
        (void)dp_shell_get_live_hint(g_sh_input, &ac);
        if (ac) {
            kstrncpy(g_sh_input, ac, 94);
            g_sh_len = (uint32_t)kstrlen(g_sh_input);
            request_ui_composition_refresh();
        }
        return;
    }
    if (scancode == 0x1C || ascii_char == '\n' || ascii_char == '\r') { /* Enter */
        if (g_sh_len > 0) {
            dp_shell_run_command(g_sh_input);
            g_sh_input[0] = '\0';
            g_sh_len = 0;
            request_ui_composition_refresh();
        }
        return;
    }
    if (ascii_char >= 32 && ascii_char <= 126 && g_sh_len < 94) {
        g_sh_input[g_sh_len++] = ascii_char;
        g_sh_input[g_sh_len] = '\0';
        request_ui_composition_refresh();
    }
}

void dp_shell_handle_click(uint32_t mx, uint32_t my) {
    init_dual_persona_shell_gui();
    const char* chips[7] = { "help linux", "help win32", "help kernel", "status", "ls", "Get-Process", "clear" };
    if (my >= SH_Y + 46 && my <= SH_Y + 80) {
        for (int i = 0; i < 7; i++) {
            uint32_t cx = SH_X + 20 + (uint32_t)(i * 238);
            if (mx >= cx && mx <= cx + 226) {
                dp_shell_run_command(chips[i]);
                request_ui_composition_refresh();
                return;
            }
        }
    }
}

void render_dual_persona_shell_panel(void) {
    init_dual_persona_shell_gui();
    gfx_draw_filled_rect(SH_X, SH_Y, SH_W, SH_H, 0xFF090D16);
    gfx_draw_filled_rect(SH_X, SH_Y, SH_W, 38, 0xFF1E293B);
    gfx_draw_filled_rect(SH_X, SH_Y, 4, 38, 0xFF38BDF8);
    gfx_draw_string(SH_X + 18, SH_Y + 10, "DUAL-PERSONA UNIFIED COMMAND SHELL (LINUX POSIX + WIN32 + RING 0 KERNEL)", 0xFFF8FAFC);

    const char* chips[7] = { "help linux", "help win32", "help kernel", "status", "ls", "Get-Process", "clear" };
    for (int i = 0; i < 7; i++) {
        uint32_t cx = SH_X + 20 + (uint32_t)(i * 238);
        gfx_draw_filled_rect(cx, SH_Y + 46, 226, 32, (i == 6) ? 0xFF7F1D1D : 0xFF1E293B);
        gfx_draw_string(cx + 16, SH_Y + 53, chips[i], 0xFF38BDF8);
    }

    /* Scrollback output area */
    gfx_draw_filled_rect(SH_X + 20, SH_Y + 88, SH_W - 40, 446, 0xFF060911);
    for (uint32_t i = 0; i < g_sh_hist_count; i++) {
        uint32_t ry = SH_Y + 98 + (i * 36);
        uint32_t pc = 0xFFC084FC;
        if (kstrcmp(g_sh_hist_per[i], "LINUX") == 0) pc = 0xFF10B981;
        else if (kstrcmp(g_sh_hist_per[i], "WIN32") == 0) pc = 0xFF38BDF8;

        char cmd_hdr[128];
        ksnprintf(cmd_hdr, sizeof(cmd_hdr), "[%s] $ %s", g_sh_hist_per[i], g_sh_hist_cmd[i]);
        gfx_draw_string(SH_X + 32, ry, cmd_hdr, pc);
        gfx_draw_string(SH_X + 310, ry, g_sh_hist_out[i], 0xFFE2E8F0);
    }

    /* Live Hint Banner + Input Prompt */
    const char* ac = NULL;
    const char* hint = dp_shell_get_live_hint(g_sh_input, &ac);
    gfx_draw_string(SH_X + 24, SH_Y + 544, hint, 0xFF94A3B8);

    gfx_draw_filled_rect(SH_X + 20, SH_Y + 574, SH_W - 40, 44, 0xFF121826);
    gfx_draw_filled_rect(SH_X + 20, SH_Y + 574, SH_W - 40, 2,  0xFF38BDF8);
    char prompt[132];
    ksnprintf(prompt, sizeof(prompt), "securecurtain@ring0:~$ %s_", g_sh_input);
    gfx_draw_string(SH_X + 34, SH_Y + 586, prompt, 0xFF34D399);
}