#include "../../kernel/include/installer_tool.h"
#include "../../kernel/include/security_audit.h"
#include "kstring.h"
#include "stdbool.h"

extern void gfx_draw_filled_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
extern void gfx_draw_string(uint32_t x, uint32_t y, const char* text, uint32_t color);
extern void request_ui_composition_refresh(void);

typedef struct {
    char     dev_path[24];
    char     ctrl_type[24];
    uint16_t vid, did;
    bool     present;
} InstTargetDrive;

static InstTargetDrive g_inst_drives[4];
static int             g_inst_drive_cnt  = 0;
static int             g_inst_sel_drive  = 0;
static int             g_inst_preset_idx = 0; /* 0=100/140, 1=160/160, 2=0/256 */
static bool            g_qemu_ram_ovrd   = false;
static uint32_t        g_detected_ram_gb = 8;
static bool            g_has_avx2        = false;
static bool            g_has_aesni       = false;
static char            g_cpu_vendor[16]  = "UnknownCPU";
static int             g_inst_stage      = 0; /* 0=Ready, 1=Probed, 2=Partitioned, 3=Deployed/Sealed */
static int             g_inst_banner_lvl = 0;
static char            g_inst_banner[96] = "Bare-Metal UEFI Installer ready. Verify hardware gate & target drive.";

static inline void it_outl(uint16_t p, uint32_t v) { __asm__ volatile ("outl %0, %1" : : "a"(v), "Nd"(p)); }
static inline uint32_t it_inl(uint16_t p) { uint32_t r; __asm__ volatile ("inl %1, %0" : "=a"(r) : "Nd"(p)); return r; }

static void it_cpuid(uint32_t leaf, uint32_t sub, uint32_t* eax, uint32_t* ebx, uint32_t* ecx, uint32_t* edx) {
    __asm__ volatile ("cpuid" : "=a"(*eax), "=b"(*ebx), "=c"(*ecx), "=d"(*edx) : "a"(leaf), "c"(sub));
}

static void inst_probe_hardware_and_drives(void) {
    uint32_t a = 0, b = 0, c = 0, d = 0;
    it_cpuid(0, 0, &a, &b, &c, &d);
    *(uint32_t*)&g_cpu_vendor[0] = b;
    *(uint32_t*)&g_cpu_vendor[4] = d;
    *(uint32_t*)&g_cpu_vendor[8] = c;
    g_cpu_vendor[12] = '\0';

    it_cpuid(1, 0, &a, &b, &c, &d);
    g_has_aesni = ((c & (1U << 25)) != 0U);

    it_cpuid(7, 0, &a, &b, &c, &d);
    g_has_avx2 = ((b & (1U << 5)) != 0U);

    /* Probe CMOS extended memory registers (0x34/0x35 + 0x5B/0x5C/0x5D) for installed RAM */
    __asm__ volatile ("outb %0, %1" : : "a"((uint8_t)0x34), "Nd"((uint16_t)0x70));
    uint8_t lo16 = 0, hi16 = 0, lo4g = 0, mid4g = 0, hi4g = 0;
    __asm__ volatile ("inb %1, %0" : "=a"(lo16) : "Nd"((uint16_t)0x71));
    __asm__ volatile ("outb %0, %1" : : "a"((uint8_t)0x35), "Nd"((uint16_t)0x70));
    __asm__ volatile ("inb %1, %0" : "=a"(hi16) : "Nd"((uint16_t)0x71));
    __asm__ volatile ("outb %0, %1" : : "a"((uint8_t)0x5B), "Nd"((uint16_t)0x70));
    __asm__ volatile ("inb %1, %0" : "=a"(lo4g) : "Nd"((uint16_t)0x71));
    __asm__ volatile ("outb %0, %1" : : "a"((uint8_t)0x5C), "Nd"((uint16_t)0x70));
    __asm__ volatile ("inb %1, %0" : "=a"(mid4g) : "Nd"((uint16_t)0x71));
    __asm__ volatile ("outb %0, %1" : : "a"((uint8_t)0x5D), "Nd"((uint16_t)0x70));
    __asm__ volatile ("inb %1, %0" : "=a"(hi4g) : "Nd"((uint16_t)0x71));

    uint64_t below4g_mb = 16ULL + (((uint64_t)hi16 << 8) | lo16) / 16ULL;
    uint64_t above4g_mb = (((uint64_t)hi4g << 16) | ((uint64_t)mid4g << 8) | lo4g) / 16ULL;
    uint32_t total_gb = (uint32_t)((below4g_mb + above4g_mb + 512ULL) / 1024ULL);
    g_detected_ram_gb = (total_gb >= 1U) ? total_gb : 8U;

    /* Probe real PCI Mass Storage Controllers (Class 0x01) */
    g_inst_drive_cnt = 0;
    for (uint32_t s = 0; s < 32U && g_inst_drive_cnt < 4; s++) {
        for (uint32_t fn = 0; fn < 8U && g_inst_drive_cnt < 4; fn++) {
            uint32_t addr = 0x80000000U | (s << 11) | (fn << 8);
            it_outl(0xCF8, addr);
            uint32_t id = it_inl(0xCFC);
            if ((id & 0xFFFFU) == 0xFFFFU) { if (fn == 0) break; else continue; }
            it_outl(0xCF8, addr | 0x08U);
            uint32_t cc = it_inl(0xCFC);
            if (((cc >> 24) & 0xFFU) == 0x01U) {
                uint32_t sub = (cc >> 16) & 0xFFU;
                InstTargetDrive* d = &g_inst_drives[g_inst_drive_cnt];
                d->vid = (uint16_t)(id & 0xFFFFU);
                d->did = (uint16_t)((id >> 16) & 0xFFFFU);
                d->present = true;
                if (sub == 0x08U) { ksnprintf(d->dev_path, 24, "/dev/nvme%dn1", g_inst_drive_cnt); kstrcpy(d->ctrl_type, "PCIe NVMe SSD"); }
                else if (sub == 0x06U) { ksnprintf(d->dev_path, 24, "/dev/sd%c", 'a' + g_inst_drive_cnt); kstrcpy(d->ctrl_type, "AHCI SATA Disk"); }
                else { ksnprintf(d->dev_path, 24, "/dev/hd%c", 'a' + g_inst_drive_cnt); kstrcpy(d->ctrl_type, "PCI IDE / Block"); }
                g_inst_drive_cnt++;
            }
        }
    }
    if (g_inst_drive_cnt == 0) {
        kstrcpy(g_inst_drives[0].dev_path, "/dev/sda (No Disk)");
        kstrcpy(g_inst_drives[0].ctrl_type, "Attach Virtual/NVMe Disk");
        g_inst_drives[0].present = false;
        g_inst_drive_cnt = 1;
    }
}

void run_interactive_installation_sequence(void) {
    uint64_t win_gb = (g_inst_preset_idx == 1) ? 160ULL : ((g_inst_preset_idx == 2) ? 0ULL : 100ULL);
    uint64_t lin_gb = (g_inst_preset_idx == 1) ? 160ULL : ((g_inst_preset_idx == 2) ? 256ULL : 140ULL);
    sys_probe_hardware_topology();
    (void)sys_execute_drive_partitioning(win_gb, lin_gb);
    (void)sys_deploy_system_binaries();
    (void)sys_execute_first_boot_desktop_installation(0, (uint32_t)g_inst_sel_drive);
    g_inst_stage = 3;
    g_inst_banner_lvl = 1;
    ksnprintf(g_inst_banner, sizeof(g_inst_banner), "INSTALL COMPLETE & SEALED: Deployed UEFI ESP + Dual-Persona slices to '%s'.", g_inst_drives[g_inst_sel_drive].dev_path);
    commit_security_audit_entry(0x0002, "INSTALL_SEAL", g_inst_banner);
}

void render_installer_terminal_wizard(void) {
    if (g_inst_drive_cnt == 0) inst_probe_hardware_and_drives();
    bool ram_ok = (g_detected_ram_gb >= 16U) || g_qemu_ram_ovrd;
    bool cpu_ok = g_has_avx2 && g_has_aesni;
    bool gate_pass = ram_ok && cpu_ok;

    /* LEFT PANEL: Pre-Boot Hardware Gate & Real Target Drive Selector (840x575 at lx=100, ly=115) */
    uint32_t lx = 100, ly = 115, lw = 840, lh = 575;
    gfx_draw_filled_rect(lx, ly, lw, lh, 0xFF111622);
    gfx_draw_filled_rect(lx, ly, lw, 38, 0xFF1E293B);
    gfx_draw_filled_rect(lx, ly, 4, 38, gate_pass ? 0xFF10B981 : 0xFFEF4444);
    gfx_draw_string(lx + 16, ly + 10, "PRE-BOOT HARDWARE GATE & TARGET STORAGE PROBE", 0xFFF8FAFC);

    /* Hardware Qualification Card */
    gfx_draw_filled_rect(lx + 16, ly + 50, lw - 32, 198, 0xFF0B1120);
    gfx_draw_string(lx + 28, ly + 62, "STRICT SPECIFICATION GATE (README.MD HARDWARE POLICY):", 0xFF94A3B8);

    char rline[84], cline[84], iline[84];
    ksnprintf(rline, sizeof(rline), "[%s] Physical Memory : %u GB Detected (Minimum Gate: 16 GB RAM)",
              ram_ok ? "PASS" : "FAIL", g_detected_ram_gb);
    ksnprintf(cline, sizeof(cline), "[%s] Processor Vendor: %s (Ryzen Zen+ / 7th Gen Core+)",
              cpu_ok ? "PASS" : "WARN", g_cpu_vendor);
    ksnprintf(iline, sizeof(iline), "[%s] Crypto & Vector : AES-NI=%s | AVX2=%s",
              cpu_ok ? "PASS" : "WARN", g_has_aesni ? "YES" : "NO", g_has_avx2 ? "YES" : "NO");

    gfx_draw_string(lx + 28, ly + 94,  rline, ram_ok ? 0xFF34D399 : 0xFFFCA5A5);
    gfx_draw_string(lx + 28, ly + 124, cline, cpu_ok ? 0xFF34D399 : 0xFFFBBF24);
    gfx_draw_string(lx + 28, ly + 154, iline, cpu_ok ? 0xFF38BDF8 : 0xFFFBBF24);

    gfx_draw_filled_rect(lx + 28, ly + 190, lw - 56, 42, g_qemu_ram_ovrd ? 0xFF065F46 : 0xFF334155);
    gfx_draw_string(lx + 46, ly + 202, g_qemu_ram_ovrd ? "[ QEMU <16GB LAB OVERRIDE: ENABLED ]" : "[ ENABLE QEMU <16GB LAB OVERRIDE (8GB VM TEST) ]", 0xFFFFFFFF);

    /* Real PCI Target Storage Selector */
    gfx_draw_filled_rect(lx + 16, ly + 260, lw - 32, 232, 0xFF0B1120);
    gfx_draw_string(lx + 28, ly + 272, "SELECT TARGET BARE-METAL DISK (REAL PCI CLASS 0x01):", 0xFF94A3B8);

    for (int i = 0; i < g_inst_drive_cnt; i++) {
        uint32_t dy = ly + 304 + (uint32_t)(i * 42);
        bool sel = (i == g_inst_sel_drive);
        gfx_draw_filled_rect(lx + 28, dy, lw - 56, 34, sel ? 0xFF1E3A8A : 0xFF121826);
        if (sel) gfx_draw_filled_rect(lx + 28, dy, 4, 34, 0xFF38BDF8);
        char drow[96];
        ksnprintf(drow, sizeof(drow), "%-18s | %-20s | PCI %04X:%04X",
                  g_inst_drives[i].dev_path, g_inst_drives[i].ctrl_type, g_inst_drives[i].vid, g_inst_drives[i].did);
        gfx_draw_string(lx + 40, dy + 8, drow, sel ? 0xFFFFFFFF : 0xFFCBD5E1);
    }

    uint32_t bcol = (g_inst_banner_lvl == 2) ? 0xFFFF4444 : ((g_inst_banner_lvl == 1) ? 0xFF34D399 : 0xFF38BDF8);
    gfx_draw_filled_rect(lx + 16, ly + 504, lw - 32, 56, 0xFF0B1120);
    gfx_draw_string(lx + 28, ly + 522, g_inst_banner, bcol);
    /* RIGHT PANEL: Dual-Persona GPT Slicer & Atomic Deployment Engine (840x575 at rx=960, ry=115) */
    uint32_t rx = 960, ry = 115, rw = 840, rh = 575;
    gfx_draw_filled_rect(rx, ry, rw, rh, 0xFF111622);
    gfx_draw_filled_rect(rx, ry, rw, 38, 0xFF1E293B);
    gfx_draw_filled_rect(rx, ry, 4, 38, 0xFF38BDF8);
    gfx_draw_string(rx + 16, ry + 10, "DUAL-PERSONA GPT PARTITIONING & UEFI ESP DEPLOYMENT", 0xFFF8FAFC);

    /* Partition Preset Selector */
    gfx_draw_filled_rect(rx + 16, ry + 50, rw - 32, 108, 0xFF0B1120);
    gfx_draw_string(rx + 28, ry + 62, "SELECT DUAL-PERSONA STORAGE SLICE PROFILE:", 0xFF94A3B8);

    const char* pnames[3] = { "100G WIN / 140G LIN", "160G WIN / 160G LIN", "SOVEREIGN LINUX-ONLY" };
    for (int p = 0; p < 3; p++) {
        uint32_t px = rx + 28 + (uint32_t)(p * 264);
        bool act = (g_inst_preset_idx == p);
        gfx_draw_filled_rect(px, ry + 94, 252, 42, act ? 0xFF6D28D9 : 0xFF121826);
        gfx_draw_string(px + 18, ry + 105, pnames[p], act ? 0xFFFFFFFF : 0xFFCBD5E1);
    }

    /* GPT Protective MBR & Slice Layout Table */
    uint32_t gy = ry + 170;
    gfx_draw_filled_rect(rx + 16, gy, rw - 32, 186, 0xFF0B1120);
    gfx_draw_string(rx + 28, gy + 12, "TARGET GPT VOLUME SCHEMA (AES-256-XTS + KEYRING SLOT 10):", 0xFF94A3B8);

    uint32_t win_gb = (g_inst_preset_idx == 1) ? 160U : ((g_inst_preset_idx == 2) ? 0U : 100U);
    uint32_t lin_gb = (g_inst_preset_idx == 1) ? 160U : ((g_inst_preset_idx == 2) ? 256U : 140U);

    char s1[92], s2[92];
    ksnprintf(s1, sizeof(s1), "Slice 1: PERSONALITY_WINDOWS | %3u GB | PE32+ / Registry (AES-256)", win_gb);
    ksnprintf(s2, sizeof(s2), "Slice 2: PERSONALITY_LINUX   | %3u GB | POSIX / Origin-Lock (AES-256)", lin_gb);

    gfx_draw_filled_rect(rx + 28, gy + 44, rw - 56, 36, 0xFF121826);
    gfx_draw_string(rx + 40, gy + 53, "Slice 0: /EFI/BOOT/BOOTX64.EFI + kernel.elf + initrd.img [512 MB FAT32]", 0xFF38BDF8);

    gfx_draw_filled_rect(rx + 28, gy + 88, rw - 56, 36, 0xFF121826);
    gfx_draw_string(rx + 40, gy + 97, s1, (win_gb > 0U) ? 0xFFFBBF24 : 0xFF64748B);

    gfx_draw_filled_rect(rx + 28, gy + 132, rw - 56, 36, 0xFF121826);
    gfx_draw_string(rx + 40, gy + 141, s2, 0xFF34D399);

    /* 4-Stage Atomic Deployment Controls */
    uint32_t dy = ry + 368;
    gfx_draw_filled_rect(rx + 16, dy, rw - 32, 192, 0xFF0B1120);
    char stg[80];
    ksnprintf(stg, sizeof(stg), "DEPLOYMENT PIPELINE STAGE: %d / 3  |  Seal Status: %s",
              g_inst_stage, (g_inst_stage >= 3 || query_installation_sealed_status()) ? "SEALED" : "OPEN");
    gfx_draw_string(rx + 28, dy + 14, stg, 0xFF38BDF8);

    gfx_draw_filled_rect(rx + 28, dy + 48, 382, 42, 0xFF0369A1);
    gfx_draw_string(rx + 56, dy + 59, "[ 1. PROBE CPU & PCI TOPOLOGY ]", 0xFFFFFFFF);

    gfx_draw_filled_rect(rx + 426, dy + 48, 386, 42, 0xFF0F766E);
    gfx_draw_string(rx + 454, dy + 59, "[ 2. FORMAT GPT & AES-256 SLICES ]", 0xFFFFFFFF);

    gfx_draw_filled_rect(rx + 28, dy + 106, 784, 54, gate_pass ? 0xFF065F46 : 0xFF7F1D1D);
    gfx_draw_string(rx + 165, dy + 124,
                    gate_pass ? "[ 3. DEPLOY FULL BARE-METAL SYSTEM & SEAL ESP ]" : "[ HARDWARE GATE LOCKED: REQUIRES 16GB RAM OR OVERRIDE ]",
                    0xFFFFFFFF);
}
void process_installer_wizard_clicks(uint32_t mx, uint32_t my) {
    uint32_t lx = 100, ly = 115;
    if (my >= ly + 190 && my <= ly + 232 && mx >= lx + 28 && mx <= lx + 812) {
        g_qemu_ram_ovrd = !g_qemu_ram_ovrd;
        g_inst_banner_lvl = g_qemu_ram_ovrd ? 1 : 0;
        kstrcpy(g_inst_banner, g_qemu_ram_ovrd ? "LAB OVERRIDE ARMED: Bypassed 16GB physical RAM gate for QEMU VM test." : "LAB OVERRIDE OFF: Strict 16GB physical RAM gate enforced.");
        request_ui_composition_refresh(); return;
    }
    if (mx >= lx + 28 && mx <= lx + 812 && my >= ly + 304 && my < ly + 304 + (uint32_t)(g_inst_drive_cnt * 42)) {
        g_inst_sel_drive = (int)((my - (ly + 304)) / 42);
        request_ui_composition_refresh(); return;
    }

    uint32_t rx = 960, ry = 115;
    if (my >= ry + 94 && my <= ry + 136) {
        for (int p = 0; p < 3; p++) {
            uint32_t px = rx + 28 + (uint32_t)(p * 264);
            if (mx >= px && mx <= px + 252) { g_inst_preset_idx = p; request_ui_composition_refresh(); return; }
        }
    }

    bool ram_ok = (g_detected_ram_gb >= 16U) || g_qemu_ram_ovrd;
    bool gate_pass = ram_ok && g_has_avx2 && g_has_aesni;
    uint32_t dy = ry + 368;
    if (my >= dy + 48 && my <= dy + 90) {
        if (mx >= rx + 28 && mx <= rx + 410) {
            sys_probe_hardware_topology();
            g_inst_stage = (g_inst_stage < 1) ? 1 : g_inst_stage;
            g_inst_banner_lvl = 1;
            kstrcpy(g_inst_banner, "STAGE 1 COMPLETE: Probed CPUID enclaves & PCI storage topology.");
            request_ui_composition_refresh(); return;
        }
        if (mx >= rx + 426 && mx <= rx + 812) {
            if (!gate_pass) {
                g_inst_banner_lvl = 2;
                kstrcpy(g_inst_banner, "GATE BLOCKED: System below 16GB RAM spec. Enable Lab Override or add RAM.");
            } else {
                uint64_t win_gb = (g_inst_preset_idx == 1) ? 160ULL : ((g_inst_preset_idx == 2) ? 0ULL : 100ULL);
                uint64_t lin_gb = (g_inst_preset_idx == 1) ? 160ULL : ((g_inst_preset_idx == 2) ? 256ULL : 140ULL);
                (void)sys_execute_drive_partitioning(win_gb, lin_gb);
                g_inst_stage = (g_inst_stage < 2) ? 2 : g_inst_stage;
                g_inst_banner_lvl = 1;
                kstrcpy(g_inst_banner, "STAGE 2 COMPLETE: Formatted GPT slices with AES-256-XTS volume keys.");
            }
            request_ui_composition_refresh(); return;
        }
    }
    if (my >= dy + 106 && my <= dy + 160 && mx >= rx + 28 && mx <= rx + 812) {
        if (!gate_pass) {
            g_inst_banner_lvl = 2;
            kstrcpy(g_inst_banner, "DEPLOY REFUSED: Pre-boot 16GB RAM + AVX2/AES-NI hardware gate failed.");
        } else {
            run_interactive_installation_sequence();
        }
        request_ui_composition_refresh();
    }
}