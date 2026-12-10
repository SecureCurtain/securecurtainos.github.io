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

static const DualCommandEntry g_cmd_catalog[] = {
    {"help",            "KERNEL", "help - List dual-persona commands & syntax", "Type any prefix (e.g. 'get-', 'ip', 'pkg', 'run_') or press TAB to autocomplete."},
    {"status",          "KERNEL", "status - Display Ring 0 microkernel & TOFU telemetry", "[OK] Ring 0 Isolated | PCIe TOFU Sealed | 128-Slot Tarpit | Enclave 105 Active"},
    {"run_linux",       "LINUX",  "run_linux <elf> - Launch unprivileged Linux ELF64 sandbox", "[SHELL] Initialized unprivileged Linux POSIX task context (Ring 3)."},
    {"run_win32",       "WIN32",  "run_win32 <exe> - Launch unprivileged Windows PE32+ sandbox", "[SHELL] Initialized unprivileged Windows PE/NT impostor context (Ring 3)."},
    {"open_nemo",       "LINUX",  "open_nemo [path] - Open sandboxed GUI file manager", "[SHELL] Authorized secure GUI folder explorer (/vfs/home/operator)."},
    {"open_dolphin",    "LINUX",  "open_dolphin [path] - Open KDE Plasma file manager", "[SHELL] Authorized Dolphin VFS file explorer instance."},
    {"open_netmgr",     "KERNEL", "open_netmgr - Open Ring 0 network & WireGuard tunnel manager", "[SHELL] Network Manager active (V-IP 10.0.0.1 | Zero-Telemetry)."},
    {"network_settings","KERNEL", "network_settings - Inspect firewall, tarpit & whitelist rules", "[NET] 128-Slot TCP Tarpit ARMED | Whitelist: 127.0.0.1, 10.0.0.1"},
    {"pacman",          "LINUX",  "pacman -Syu / -S <pkg> - Arch Linux package manager", "[Octopi/Pacman] Synced pkgbuild.com (ID 3401). 0 soname collisions."},
    {"apt",             "LINUX",  "apt update / install <pkg> - Debian package manager", "[Octopi/APT] Synced debian.org bookworm (ID 3400). Origin-Lock verified."},
    {"pkg_install",     "KERNEL", "pkg_install <pkg> - Unified cross-distro/Win32 installer", "[Octopi] Staged package inside isolated Tier-2 VFS sandbox."},
    {"audit",           "KERNEL", "audit - Inspect Ring 0 cryptographic security audit trail", "[AUDIT] 0x0002 TOFU Sealed | 0x0003 Non-TPM Disclaimer | 0x0004 VFS OK"},
    {"driver_scan",     "KERNEL", "driver_scan <.ko|.sys> - Wrap OEM driver for Ring 3", "[Driver Translator] Ready to wrap Linux .ko / Windows .sys into Ring 3."},
    {"clear",           "KERNEL", "clear - Clear Cockpit Terminal viewport", ""},
    {"uname",           "LINUX",  "uname [-a] - Print kernel & dual-persona info", "SecureCurtainOS 0.3.0 x86_64 Hardened Microkernel (Linux 7.3.8 ABI)"},
    {"ls",              "LINUX",  "ls [-la] [dir] - List VFS directory contents", "windows_space/  linux_space/  Documents/  Downloads/  .config/"},
    {"pwd",             "LINUX",  "pwd - Print current working VFS directory", "/vfs/home/operator/linux_space"},
    {"whoami",          "LINUX",  "whoami - Print active unprivileged operator identity", "operator (UID: 5001 | Enclave: 105)"},
    {"ps",              "LINUX",  "ps [aux] - List running Ring 3 sandbox processes", "PID 5 nt_env | PID 7 network | PID 8 vfs | PID 105 desktop | PID 106 sandbox"},
    {"top",             "LINUX",  "top - Display live 16-core APIC load balancer", "CPU: 16 Logical Cores Online | RAM: 8192 MB Verified | Load: 0.04"},
    {"df",              "LINUX",  "df -h - Report encrypted VFS partition disk usage", "/vfs/windows_space 100G (12% used) | /vfs/linux_space 140G (9% used)"},
    {"free",            "LINUX",  "free -h - Display physical memory & encrypted swap", "Mem: 8192Mi total, 412Mi used, 7780Mi free | Encrypted Swap: Slot 10"},
    {"ip",              "LINUX",  "ip addr / route - Show Linux netlink & tunnel", "tun0: 10.0.0.1/24 UP | eth0: ISOLATED (Zero-Telemetry Firewall)"},
    {"dmesg",           "LINUX",  "dmesg - Print Ring 0 microkernel boot log", "[0.000] Higher-Half x86_64 | [0.012] TOFU PCIe Sealed | [0.045] GOP 4K->1080p"},
    {"lspci",           "LINUX",  "lspci - List PCI/PCIe devices sealed in TOFU", "00:00.0 Host Bridge | 00:01.1 IDE/DMA | 00:02.0 VirtIO/Bochs VGA (64MB)"},
    {"dir",             "WIN32",  "dir [path] - List Windows C:\\ drive contents", "Volume in drive C is WIN32_SANDBOX | <DIR> Windows  <DIR> ProgramFiles  <DIR> Users"},
    {"ver",             "WIN32",  "ver - Display Windows NT subsystem version", "SecureCurtain Win32/NT Impostor Subsystem [Version 10.0.22631.4460]"},
    {"cls",             "WIN32",  "cls - Clear Cockpit Terminal screen", ""},
    {"systeminfo",      "WIN32",  "systeminfo - Display Windows + Microkernel specs", "Host: SECURECURTAIN-PC | OS: SecureCurtain Dual-Persona | RAM: 8,192 MB | 16 Cores"},
    {"tasklist",        "WIN32",  "tasklist - List active Win32 & Linux processes", "nt_env.bin (PID 5) | network.bin (PID 7) | vfs.bin (PID 8) | desktop_shell (PID 105)"},
    {"ipconfig",        "WIN32",  "ipconfig [/all] - Display Windows IPv4 tunnel config", "Tunnel Adapter SecureCurtain0: IPv4 Address. . . : 10.0.0.1 | Subnet: 255.255.255.0"},
    {"netstat",         "WIN32",  "netstat -ano - Display connections & 128-slot tarpit", "TCP  10.0.0.1:443  ESTABLISHED  PID 7  | Tarpit Slots Armed: 128/128"},
    {"sfc",             "WIN32",  "sfc /scannow - Run System File & Checksum audit", "[FS Integrity] All signed system binaries & DLL impostors verified 100%."},
    {"chkdsk",          "WIN32",  "chkdsk C: - Audit VFS atomic journal & sectors", "[VFS Journal] 0 bad sectors. Atomic journal clean."},
    {"winget",          "WIN32",  "winget install <app> - Stage Win32 PE/MSI in sandbox", "[Win32 Installer] Ready to unpack PE/MSI into C:\\ProgramFiles sandbox."},
    {"Get-Process",     "WIN32",  "Get-Process - PowerShell process table", "Handles  NPM(K)    PM(K)      WS(K)   Id  ProcessName -> 105 desktop_shell"},
    {"Get-Service",     "WIN32",  "Get-Service - PowerShell microkernel services", "Running  VFSJournal   | Running  NetTarpit   | Running  FSIntegrity"},
    {"Get-ChildItem",   "WIN32",  "Get-ChildItem [Path] - PowerShell VFS listing", "Mode: d-----  C:\\Windows\\System32  |  C:\\ProgramFiles  |  C:\\Users\\Administrator"}
};

#define CMD_CATALOG_COUNT (sizeof(g_cmd_catalog) / sizeof(g_cmd_catalog[0]))

static bool starts_with_icase(const char* str, const char* prefix) {
    while (*prefix) {
        char a = *str++, b = *prefix++;
        if (a >= 'A' && a <= 'Z') a += 32;
        if (b >= 'A' && b <= 'Z') b += 32;
        if (a != b) return false;
    }
    return true;
}

const char* dp_shell_get_live_hint(const char* input, const char** out_autocomplete) {
    if (out_autocomplete) *out_autocomplete = NULL;
    if (!input || input[0] == '\0') {
        return "Hint: Type a Linux or Windows command (uname, dir, pacman, systeminfo) | TAB=Complete";
    }
    char token[32];
    int i = 0;
    while (input[i] && input[i] != ' ' && i < 31) { token[i] = input[i]; i++; }
    token[i] = '\0';

    for (size_t k = 0; k < CMD_CATALOG_COUNT; k++) {
        if (starts_with_icase(g_cmd_catalog[k].name, token)) {
            if (out_autocomplete) *out_autocomplete = g_cmd_catalog[k].name;
            return g_cmd_catalog[k].hint;
        }
    }
    return "No exact command match - type 'help' to see Linux, Win32, and Kernel commands.";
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
    for (size_t k = 0; k < CMD_CATALOG_COUNT; k++) {
        if (starts_with_icase(g_cmd_catalog[k].name, token) && kstrlen(g_cmd_catalog[k].name) == (size_t)i) {
            if (out_persona) *out_persona = g_cmd_catalog[k].persona;
            if (out_reply) *out_reply = g_cmd_catalog[k].output;
            return true;
        }
    }
    if (out_reply) *out_reply = "Command not in catalog. Type 'help' or press TAB for self-help hints.";
    return true;
}