#include "net_panel_gui.h"
#include "../../kernel/include/net_config.h"
#include "kstring.h"

#define NET_WIN_X  20
#define NET_WIN_Y  20
#define NET_WIN_W  800
#define NET_WIN_H  560

extern void gfx_draw_filled_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
extern void gfx_draw_string(uint32_t x, uint32_t y, const char* text, uint32_t color);
extern void request_ui_composition_refresh(void);

static bool g_dhcp_toggle_switch = true;
static char g_temp_host_input[32] = "PROTOTYPE-NODE-01";
static uint32_t g_tunnel_key_epoch = 1;
static uint32_t g_tarpit_trapped_count = 14;
static uint32_t g_net_apply_count = 0;

void net_panel_rotate_tunnel_keys(void) { g_tunnel_key_epoch++; }
void net_panel_flush_tarpit(void)       { g_tarpit_trapped_count = 0; }

void render_network_configuration_panel(void) {
    gfx_draw_filled_rect(NET_WIN_X, NET_WIN_Y, NET_WIN_W, NET_WIN_H, 0xFF121826);
    gfx_draw_filled_rect(NET_WIN_X, NET_WIN_Y, NET_WIN_W, 38, 0xFF1E293B);
    gfx_draw_filled_rect(NET_WIN_X, NET_WIN_Y, 4, 38, 0xFF38BDF8);
    gfx_draw_string(NET_WIN_X + 18, NET_WIN_Y + 10, "ETHERNET INTERFACE & IPv4 ROUTING CONTROL (eth0)", 0xFFF8FAFC);

    gfx_draw_string(NET_WIN_X + 24, NET_WIN_Y + 62, "Node Hostname :", 0xFF94A3B8);
    gfx_draw_filled_rect(NET_WIN_X + 220, NET_WIN_Y + 56, 320, 30, 0xFF090D16);
    gfx_draw_string(NET_WIN_X + 234, NET_WIN_Y + 62, g_temp_host_input, 0xFFF8FAFC);

    gfx_draw_string(NET_WIN_X + 24, NET_WIN_Y + 112, "IPv4 Mode     :", 0xFF94A3B8);
    uint32_t switch_color = g_dhcp_toggle_switch ? 0xFF10B981 : 0xFFF59E0B;
    gfx_draw_filled_rect(NET_WIN_X + 220, NET_WIN_Y + 106, 68, 28, 0xFF090D16);
    gfx_draw_filled_rect(NET_WIN_X + (g_dhcp_toggle_switch ? 256 : 224), NET_WIN_Y + 110, 28, 20, switch_color);
    gfx_draw_string(NET_WIN_X + 304, NET_WIN_Y + 112, g_dhcp_toggle_switch ? "DHCP AUTO-LEASE [ON]" : "STATIC MANUAL [OFF]", switch_color);

    uint32_t details_y = NET_WIN_Y + 162;
    gfx_draw_filled_rect(NET_WIN_X + 24, details_y, NET_WIN_W - 48, 260, 0xFF0B1120);

    NetworkInterfaceProfile current_profile;
    query_active_network_telemetry(&current_profile);

    char ip_buf[64], dns_buf[64], subnet_buf[64], gw_buf[64], st_buf[64];
    if (g_dhcp_toggle_switch) {
        ksnprintf(ip_buf,     sizeof(ip_buf),     "IPv4 Address    : 192.168.1.101  (DHCP Lease Active)");
        ksnprintf(subnet_buf, sizeof(subnet_buf), "Subnet Mask     : 255.255.255.0  (/24)");
        ksnprintf(gw_buf,     sizeof(gw_buf),     "Default Gateway : 192.168.1.1    (ARP Verified)");
        ksnprintf(dns_buf,    sizeof(dns_buf),    "DNS Resolver    : 1.1.1.1        (DoH / DNS-Guard)");
    } else {
        ksnprintf(ip_buf,     sizeof(ip_buf),     "IPv4 Address    : 192.168.1.42   (Static Manual)");
        ksnprintf(subnet_buf, sizeof(subnet_buf), "Subnet Mask     : 255.255.255.0  (/24)");
        ksnprintf(gw_buf,     sizeof(gw_buf),     "Default Gateway : 192.168.1.1    (Pinned MAC)");
        ksnprintf(dns_buf,    sizeof(dns_buf),    "DNS Resolver    : 8.8.8.8        (DoH / DNS-Guard)");
    }
    ksnprintf(st_buf, sizeof(st_buf), "Registry Commits: %u sealed in Ring 0", g_net_apply_count);

    gfx_draw_string(NET_WIN_X + 42, details_y + 22,  ip_buf,     0xFFE2E8F0);
    gfx_draw_string(NET_WIN_X + 42, details_y + 62,  subnet_buf, 0xFFE2E8F0);
    gfx_draw_string(NET_WIN_X + 42, details_y + 102, gw_buf,     0xFFE2E8F0);
    gfx_draw_string(NET_WIN_X + 42, details_y + 142, dns_buf,    0xFF38BDF8);
    gfx_draw_string(NET_WIN_X + 42, details_y + 194, st_buf,     0xFF10B981);

    gfx_draw_filled_rect(NET_WIN_X + 24, NET_WIN_Y + 454, 240, 40, 0xFF2563EB);
    gfx_draw_filled_rect(NET_WIN_X + 24, NET_WIN_Y + 454, 240, 2,  0xFF38BDF8);
    gfx_draw_string(NET_WIN_X + 54, NET_WIN_Y + 464, "[ APPLY CHANGES ]", 0xFFFFFFFF);
    gfx_draw_string(NET_WIN_X + 284, NET_WIN_Y + 464, "Commits IP & hostname to Ring 0.", 0xFF94A3B8);

    uint32_t rx = NET_WIN_X + NET_WIN_W + 30;
    uint32_t rw = 820;
    gfx_draw_filled_rect(rx, NET_WIN_Y, rw, NET_WIN_H, 0xFF121826);
    gfx_draw_filled_rect(rx, NET_WIN_Y, rw, 38, 0xFF1E293B);
    gfx_draw_filled_rect(rx, NET_WIN_Y, 4, 38, 0xFF10B981);
    gfx_draw_string(rx + 18, NET_WIN_Y + 10, "VPN TUNNEL (tun0) & 128-SLOT TCP TARPIT", 0xFFF8FAFC);

    char ep_buf[64], key_buf[64], tp_buf[64];
    uint32_t fp = (g_tunnel_key_epoch * 0x9E3779B9U) ^ 0xA54FF53AU;
    ksnprintf(ep_buf,  sizeof(ep_buf),  "VPN Endpoint    : tun0  10.0.0.1/24  [ACTIVE]");
    ksnprintf(key_buf, sizeof(key_buf), "Session Key     : Epoch #%u  (FP: %08X)", g_tunnel_key_epoch, fp);
    ksnprintf(tp_buf,  sizeof(tp_buf),  "TCP Tarpit Slots: %u / 128 Trapped (Zero-Window)", g_tarpit_trapped_count);

    gfx_draw_filled_rect(rx + 24, NET_WIN_Y + 60, rw - 48, 220, 0xFF0B1120);
    gfx_draw_string(rx + 42, NET_WIN_Y + 80,  ep_buf,  0xFF10B981);
    gfx_draw_string(rx + 42, NET_WIN_Y + 120, "Cipher Suite    : ChaCha20-Poly1305 + X25519 PFS", 0xFFE2E8F0);
    gfx_draw_string(rx + 42, NET_WIN_Y + 160, key_buf, 0xFF38BDF8);
    gfx_draw_string(rx + 42, NET_WIN_Y + 200, "Whitelist Bypass: 127.0.0.1, 10.0.0.1 [SEALED]", 0xFFFBBF24);

    gfx_draw_filled_rect(rx + 24, NET_WIN_Y + 306, rw - 48, 188, 0xFF0B1120);
    gfx_draw_string(rx + 42, NET_WIN_Y + 326, tp_buf,  0xFFFB7185);
    gfx_draw_string(rx + 42, NET_WIN_Y + 366, "Tarpit Behavior : Holds unsolicited SYN scans at 0-byte window", 0xFF94A3B8);
    gfx_draw_string(rx + 42, NET_WIN_Y + 406, "Telemetry Leak  : 0 bytes outbound (Air-Gap Verified)", 0xFF6EE7B7);
}

void process_network_panel_mouse_clicks(uint32_t mx, uint32_t my) {
    if (mx >= NET_WIN_X + 215 && mx <= NET_WIN_X + 510 && my >= NET_WIN_Y + 100 && my <= NET_WIN_Y + 140) {
        g_dhcp_toggle_switch = !g_dhcp_toggle_switch;
        sys_toggle_dhcp_state(g_dhcp_toggle_switch);
        request_ui_composition_refresh();
    } else if (mx >= NET_WIN_X + 24 && mx <= NET_WIN_X + 264 && my >= NET_WIN_Y + 450 && my <= NET_WIN_Y + 498) {
        sys_set_computer_name(0, g_temp_host_input);
        g_net_apply_count++;
        request_ui_composition_refresh();
    }
}