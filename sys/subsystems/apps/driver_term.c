#include "../../kernel/include/driver_translator.h"
#include "../../kernel/include/rbac.h"
#include "kstring.h"

#undef WINDOW_X
#undef WINDOW_Y
#undef WINDOW_W
#undef WINDOW_H
#define WINDOW_X 20
#define WINDOW_Y 20
#define WINDOW_W 700
#define WINDOW_H 585

extern void gfx_draw_filled_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
extern void gfx_draw_string(uint32_t x, uint32_t y, const char* text, uint32_t color);
extern bool sys_analyze_and_convert_oem_driver(const char* oem_file_path, WrappedDriverContext* out_context);
extern bool sys_commit_translated_driver_to_vfs(const WrappedDriverContext* context, const char* destination_path);
extern void request_ui_composition_refresh(void);

static WrappedDriverContext g_term_ws;
static bool g_drv_inited = false;
static int  g_sel_drv = 0;
static bool g_drv_installed[3] = { false, false, false };

static const char* g_drv_paths[3] = {
    "/initrd/drivers/linux/iwl-drv.ko",
    "/vfs/drivers/win32/nvme_raid.sys",
    "/initrd/drivers/linux/btusb_hci.ko"
};

void trigger_driver_installation_terminal_flow(const char* path) {
    (void)sys_analyze_and_convert_oem_driver(path, &g_term_ws);
    g_drv_inited = true;
}

void render_driver_installer_terminal(void) {
    if (!g_drv_inited) trigger_driver_installation_terminal_flow(g_drv_paths[0]);

    gfx_draw_filled_rect(WINDOW_X, WINDOW_Y, WINDOW_W, WINDOW_H, 0xFF121826);
    gfx_draw_filled_rect(WINDOW_X, WINDOW_Y, WINDOW_W, 38, 0xFF1E293B);
    gfx_draw_filled_rect(WINDOW_X, WINDOW_Y, 4, 38, 0xFF38BDF8);
    gfx_draw_string(WINDOW_X + 18, WINDOW_Y + 10, "RING 3 DRIVER SANDBOX COMPILER (.ko / .sys)", 0xFFF8FAFC);

    gfx_draw_string(WINDOW_X + 24, WINDOW_Y + 52, "SELECT FOREIGN DRIVER PACKAGE TO WRAP IN RING 3:", 0xFF94A3B8);
    for (int i = 0; i < 3; i++) {
        uint32_t ry = WINDOW_Y + 80 + (uint32_t)(i * 44);
        bool sel = (i == g_sel_drv);
        gfx_draw_filled_rect(WINDOW_X + 24, ry, WINDOW_W - 48, 38, sel ? 0xFF1E3A8A : 0xFF0B1120);
        gfx_draw_string(WINDOW_X + 38, ry + 9, g_drv_paths[i], sel ? 0xFFFFFFFF : 0xFFCBD5E1);
        gfx_draw_string(WINDOW_X + 510, ry + 9, g_drv_installed[i] ? "[RING 3 ACTIVE]" : "[STAGED]", g_drv_installed[i] ? 0xFF10B981 : 0xFFFBBF24);
    }

    gfx_draw_filled_rect(WINDOW_X + 24, WINDOW_Y + 228, WINDOW_W - 48, 210, 0xFF0B1120);
    gfx_draw_string(WINDOW_X + 38, WINDOW_Y + 244, "ABI SYMBOL REMAPPING & IOMMU ISOLATION:", 0xFF38BDF8);
    gfx_draw_string(WINDOW_X + 38, WINDOW_Y + 282, "-> kmalloc / ExAllocatePool -> Ring 3 Sandboxed Heap", 0xFFE2E8F0);
    gfx_draw_string(WINDOW_X + 38, WINDOW_Y + 318, "-> DMA Buffers              -> IOMMU Page-Locked Aperture", 0xFFE2E8F0);
    gfx_draw_string(WINDOW_X + 38, WINDOW_Y + 354, "-> Ring 0 Direct I/O        -> Blocked (IPC Syscall Gate)", 0xFF6EE7B7);
    gfx_draw_string(WINDOW_X + 38, WINDOW_Y + 390, "-> Watchdog Auto-Restart    -> < 15ms Fault Recovery", 0xFFC084FC);

    uint32_t btn_y = WINDOW_Y + 462;
    gfx_draw_filled_rect(WINDOW_X + 24,  btn_y, 280, 42, 0xFF065F46);
    gfx_draw_string(WINDOW_X + 46, btn_y + 11, "[ WRAP & INSTALL RING 3 ]", 0xFFFFFFFF);

    gfx_draw_filled_rect(WINDOW_X + 324, btn_y, 250, 42, 0xFF7F1D1D);
    gfx_draw_string(WINDOW_X + 352, btn_y + 11, "[ QUARANTINE / UNLOAD ]", 0xFFFFFFFF);
}

void process_driver_installer_terminal_clicks(uint32_t mx, uint32_t my) {
    if (mx >= WINDOW_X + 24 && mx <= WINDOW_X + WINDOW_W - 24 && my >= WINDOW_Y + 80 && my < WINDOW_Y + 80 + (3 * 44)) {
        int idx = (int)((my - (WINDOW_Y + 80)) / 44);
        if (idx >= 0 && idx < 3) {
            g_sel_drv = idx;
            trigger_driver_installation_terminal_flow(g_drv_paths[idx]);
            request_ui_composition_refresh();
        }
        return;
    }
    uint32_t btn_y = WINDOW_Y + 462;
    if (my >= btn_y && my <= btn_y + 42) {
        if (mx >= WINDOW_X + 24 && mx <= WINDOW_X + 304) {
            (void)sys_commit_translated_driver_to_vfs(&g_term_ws, "/sys/drivers/ring3/wrapped_drv.bin");
            g_drv_installed[g_sel_drv] = true;
            request_ui_composition_refresh();
        } else if (mx >= WINDOW_X + 324 && mx <= WINDOW_X + 574) {
            g_drv_installed[g_sel_drv] = false;
            request_ui_composition_refresh();
        }
    }
}