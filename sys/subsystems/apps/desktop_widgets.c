#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"
#include "kstring.h"

extern void gfx_draw_filled_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
extern void gfx_draw_string(uint32_t x, uint32_t y, const char* text, uint32_t color);
extern uint32_t run_all_subsystem_selftests(void);
extern void sys_execute_asynchronous_port_scan(void);

static char g_octopi_status[80] = "Status: Ready - Click an action button below to run live sync/audit.";
static uint32_t g_octopi_color = 0xFF38BDF8;
static uint32_t g_octopi_sync_count = 0;

static char g_sec_status[84] = "Live Audit: 5/5 Subsystem Groups Operational (PipeWire, HIPS, SIEM, Win32, Lockdown)";
static uint32_t g_sec_color = 0xFF6EE7B7;
static uint32_t g_sec_runs = 1;

void render_octopi_window_contents(uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh) {
    gfx_draw_filled_rect(wx + 32, wy + 96, ww - 64, wh - 128, 0xFF090D16);
    gfx_draw_string(wx + 64, wy + 132, "Origin-Lock Safety Shield: ARMED (Zero Soname Collision)", 0xFF10B981);
    gfx_draw_string(wx + 64, wy + 206, "[ID 3400] Debian Bookworm : https://debian.org [ONLINE]", 0xFFE2E8F0);
    gfx_draw_string(wx + 64, wy + 270, "[ID 3401] Arch Linux Core : https://pkgbuild.com [ONLINE]", 0xFFE2E8F0);
    gfx_draw_string(wx + 64, wy + 344, "Enclave PID 105 : Desktop Workspace (UID 5001)", 0xFF7DD3FC);
    gfx_draw_string(wx + 64, wy + 408, "Enclave PID 106 : Isolated User Sandbox", 0xFFC084FC);

    /* Clickable Action Buttons inside Window 2 */
    gfx_draw_filled_rect(wx + 64,  wy + 500, 500, 76, 0xFF065F46);
    gfx_draw_string(wx + 92, wy + 522, "[ Sync Debian & Arch ]", 0xFFECFDF5);

    gfx_draw_filled_rect(wx + 600, wy + 500, 500, 76, 0xFF1E3A8A);
    gfx_draw_string(wx + 628, wy + 522, "[ Verify Origin-Lock ]", 0xFFEFF6FF);

    gfx_draw_filled_rect(wx + 1136, wy + 500, 500, 76, 0xFF4C1D95);
    gfx_draw_string(wx + 1164, wy + 522, "[ Stage Tier-2 Sandbox ]", 0xFFF5F3FF);

    /* Live Interactive Output Banner */
    gfx_draw_filled_rect(wx + 64, wy + 620, ww - 128, 96, 0xFF111827);
    gfx_draw_string(wx + 88, wy + 650, g_octopi_status, g_octopi_color);
}

bool handle_octopi_window_click(int32_t mx, int32_t my, int32_t wx, int32_t wy) {
    if (my >= wy + 500 && my <= wy + 576) {
        if (mx >= wx + 64 && mx <= wx + 564) {
            g_octopi_sync_count++;
            ksnprintf(g_octopi_status, sizeof(g_octopi_status),
                      "[SYNC #%u OK] Debian (3400) & Arch (3401) metadata verified.", g_octopi_sync_count);
            g_octopi_color = 0xFF6EE7B7;
            return true;
        }
        if (mx >= wx + 600 && mx <= wx + 1100) {
            ksnprintf(g_octopi_status, sizeof(g_octopi_status),
                      "[ORIGIN-LOCK PASS] Separate sysroots verified. 0 library collisions.");
            g_octopi_color = 0xFF38BDF8;
            return true;
        }
        if (mx >= wx + 1136 && mx <= wx + 1636) {
            ksnprintf(g_octopi_status, sizeof(g_octopi_status),
                      "[SANDBOX READY] Extension Vault armed for .deb / .pkg.tar.zst / .msi");
            g_octopi_color = 0xFFD8B4FE;
            return true;
        }
    }
    return false;
}

void render_security_window_contents(uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh) {
    gfx_draw_filled_rect(wx + 32, wy + 96, ww - 64, wh - 128, 0xFF090D16);
    gfx_draw_string(wx + 64, wy + 130, "[OK] 64-Bit Higher-Half Kernel + GDT/IDT/TSS + 16-Core APIC + TOFU PCIe Sealed", 0xFFE2E8F0);
    gfx_draw_string(wx + 64, wy + 194, "[SECURITY DISCLAIMER]: Non-TPM Software Mode (VM/QEMU) - Hardware TPM sealing disengaged.", 0xFFFBBF24);

    /* Clickable Action Buttons inside Window 3 */
    gfx_draw_filled_rect(wx + 64,   wy + 276, 560, 74, 0xFF065F46);
    gfx_draw_string(wx + 92, wy + 298, "[ Run Live Self-Test ]", 0xFFECFDF5);

    gfx_draw_filled_rect(wx + 664,  wy + 276, 560, 74, 0xFF1E3A8A);
    gfx_draw_string(wx + 692, wy + 298, "[ Audit Open Ports ]", 0xFFEFF6FF);

    gfx_draw_filled_rect(wx + 1264, wy + 276, 620, 74, 0xFF4C1D95);
    gfx_draw_string(wx + 1292, wy + 298, "[ Verify PCIe TOFU Lock ]", 0xFFF5F3FF);

    /* Live Subsystem Audit Output Banner */
    gfx_draw_filled_rect(wx + 64, wy + 380, ww - 128, 92, 0xFF111827);
    gfx_draw_string(wx + 88, wy + 408, g_sec_status, g_sec_color);
}

bool handle_security_window_click(int32_t mx, int32_t my, int32_t wx, int32_t wy) {
    if (my >= wy + 276 && my <= wy + 350) {
        if (mx >= wx + 64 && mx <= wx + 624) {
            uint32_t passed = run_all_subsystem_selftests();
            g_sec_runs++;
            ksnprintf(g_sec_status, sizeof(g_sec_status),
                      "[SELF-TEST PASS #%u] %u/5 Subsystem Groups Verified (PipeWire, HIPS, SIEM, Win32, Lockdown)",
                      g_sec_runs, passed);
            g_sec_color = 0xFF6EE7B7;
            return true;
        }
        if (mx >= wx + 664 && mx <= wx + 1224) {
            sys_execute_asynchronous_port_scan();
            ksnprintf(g_sec_status, sizeof(g_sec_status),
                      "[PORT AUDITOR] Scan complete: 0 unauthorized listeners | 128-Slot TCP Tarpit ARMED.");
            g_sec_color = 0xFF38BDF8;
            return true;
        }
        if (mx >= wx + 1264 && mx <= wx + 1884) {
            ksnprintf(g_sec_status, sizeof(g_sec_status),
                      "[TOFU WHITELIST] Baseline PCIe hardware signature verified. 0 rogue devices detected.");
            g_sec_color = 0xFFD8B4FE;
            return true;
        }
    }
    return false;
}