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

    const DualCommandEntry* exact = find_exact_match(token, (size_t)i);
    if (exact) {
        if (out_persona) *out_persona = exact->persona;
        if (out_reply) *out_reply = exact->output;
        return true;
    }

    if (out_reply) *out_reply = "Command not in catalog. Type 'help linux', 'help win32', or prefix + TAB.";
    return true;
}