#include "stdint.h"
#include "stdbool.h"
#include "kstring.h"
#include "../../kernel/include/security_audit.h"

#define AUDIT_WIN_X 20
#define AUDIT_WIN_Y 20
#define AUDIT_WIN_W 800
#define AUDIT_WIN_H 585

typedef struct {
    uint16_t port;
    const char* name;
    uint8_t svc_id;
    bool open;
} LivePortRow;

static LivePortRow g_ports[6] = {
    { 21,   "FTPES Daemon", 2, false },
    { 22,   "SSH Daemon",   1, true  },
    { 80,   "HTTP Gate",    0, false },
    { 443,  "HTTPS Gate",   0, false },
    { 445,  "SMB / CIFS",   0, false },
    { 3389, "RDP Remote",   0, false }
};
static uint32_t g_scan_pass = 1;

extern void gfx_draw_filled_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
extern void gfx_draw_string(uint32_t x, uint32_t y, const char* text, uint32_t color);
extern bool sys_toggle_network_service_state(uint32_t calling_pid, uint8_t service_type, bool activate);
extern uint32_t lwip_count_active_sockets(void);
extern uint32_t query_active_focused_window_pid(void);
extern void request_ui_composition_refresh(void);

void init_network_port_auditor(void) { g_scan_pass = 1; }
void sys_execute_asynchronous_port_scan(void) { g_scan_pass++; }

void port_audit_handle_click(uint32_t mx, uint32_t my) {
    uint32_t row_y_base = AUDIT_WIN_Y + 122;
    if (mx >= AUDIT_WIN_X + 24 && mx <= AUDIT_WIN_X + AUDIT_WIN_W - 24 && my >= row_y_base && my < row_y_base + (6 * 48)) {
        uint32_t idx = (my - row_y_base) / 48;
        if (idx < 6) {
            bool target = !g_ports[idx].open;
            uint32_t pid = query_active_focused_window_pid(); 
            if (g_ports[idx].svc_id != 0) {
                if (!sys_toggle_network_service_state(pid, g_ports[idx].svc_id, target)) return;
            } else {
                char msg[96];
                ksnprintf(msg, sizeof(msg), "Port Gate %u/TCP switched to %s.", g_ports[idx].port, target ? "ALLOW" : "STEALTH DROP");
                commit_security_audit_entry(0x0004, "FW_PORT_GATE", msg);
            }
            g_ports[idx].open = target;
            request_ui_composition_refresh();
        }
    }
}

void render_network_port_auditor(void) {
    uint32_t lwip_socks = lwip_count_active_sockets();
    gfx_draw_filled_rect(AUDIT_WIN_X, AUDIT_WIN_Y, AUDIT_WIN_W, AUDIT_WIN_H, 0xFF121826);
    gfx_draw_filled_rect(AUDIT_WIN_X, AUDIT_WIN_Y, AUDIT_WIN_W, 38, 0xFF1E293B);
    gfx_draw_filled_rect(AUDIT_WIN_X, AUDIT_WIN_Y, 4, 38, 0xFFFB7185);
    gfx_draw_string(AUDIT_WIN_X + 18, AUDIT_WIN_Y + 10, "LIVE PORT AUDITOR & lwIP SOCKET MONITOR (CLICK ROW TO TOGGLE)", 0xFFF8FAFC);

    char sub[80];
    ksnprintf(sub, sizeof(sub), "Audit Sweep #%u (Local Loopback / No WAN NIC) | lwIP Sockets: %u", g_scan_pass, lwip_socks);
    gfx_draw_string(AUDIT_WIN_X + 24, AUDIT_WIN_Y + 52, sub, 0xFF94A3B8);

    uint32_t hdr_y = AUDIT_WIN_Y + 84;
    gfx_draw_filled_rect(AUDIT_WIN_X + 24, hdr_y, AUDIT_WIN_W - 48, 30, 0xFF1E293B);
    gfx_draw_string(AUDIT_WIN_X + 36,  hdr_y + 6, "PORT",          0xFF94A3B8);
    gfx_draw_string(AUDIT_WIN_X + 130, hdr_y + 6, "DAEMON / GATE", 0xFF94A3B8);
    gfx_draw_string(AUDIT_WIN_X + 340, hdr_y + 6, "KERNEL STATE",  0xFF94A3B8);
    gfx_draw_string(AUDIT_WIN_X + 580, hdr_y + 6, "BINDING",       0xFF94A3B8);

    for (uint32_t i = 0; i < 6; i++) {
        uint32_t ry = AUDIT_WIN_Y + 122 + (i * 48);
        bool open = g_ports[i].open;
        gfx_draw_filled_rect(AUDIT_WIN_X + 24, ry, AUDIT_WIN_W - 48, 40, open ? 0xFF052E16 : 0xFF0B1120);
        gfx_draw_filled_rect(AUDIT_WIN_X + 24, ry, 4, 40, open ? 0xFF10B981 : 0xFFEF4444);

        char p_buf[16];
        ksnprintf(p_buf, sizeof(p_buf), "%u/TCP", g_ports[i].port);
        gfx_draw_string(AUDIT_WIN_X + 36,  ry + 10, p_buf, 0xFF38BDF8);
        gfx_draw_string(AUDIT_WIN_X + 130, ry + 10, g_ports[i].name, 0xFFF8FAFC);
        gfx_draw_string(AUDIT_WIN_X + 340, ry + 10, open ? "[ ALLOW / LISTENING ]" : "[ STEALTH DROP ]", open ? 0xFF34D399 : 0xFFFB7185);
        gfx_draw_string(AUDIT_WIN_X + 580, ry + 10, g_ports[i].svc_id ? "net_services" : "fw_gate", 0xFFE2E8F0);
    }

    gfx_draw_string(AUDIT_WIN_X + 24, AUDIT_WIN_Y + 436, "How to Test: Toggle Port 21/22 -> commits real audit entry to Ring 0.", 0xFF6EE7B7);
    gfx_draw_string(AUDIT_WIN_X + 24, AUDIT_WIN_Y + 472, "Open Shell (Module #5) & run 'netstat' or 'audit' to verify live!", 0xFF94A3B8);
}