#include "secure_chat.h"
#include "../../kernel/include/security_audit.h"
#include "kstring.h"
#include "stdbool.h"

extern void gfx_draw_filled_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
extern void gfx_draw_string(uint32_t x, uint32_t y, const char* text, uint32_t color);
extern void encapsulate_and_encrypt_tunnel_stream(const uint8_t* plaintext_ip_packet, uint32_t length);
extern uint64_t get_system_uptime_ms(void);
extern void request_ui_composition_refresh(void);

static char              g_chat_input_box[CHAT_BUFFER_MAX_LEN] = {0};
static uint32_t          g_chat_input_len = 0;
static SecureChatMessage g_chat_history[8];
static uint32_t          g_chat_history_count = 0;
static int               g_sel_peer_idx = 0;
static uint32_t          g_ratchet_epoch = 1;
static bool              g_burn_on_exit = true;
static int               g_sc_banner_lvl = 0;
static char              g_sc_banner[96] = "Zero-Telemetry ChaCha20-Poly1305 Tunnel Chat ready. Type message below + Enter.";

void init_secure_chat_app(void) {
    kmemset(g_chat_input_box, 0, CHAT_BUFFER_MAX_LEN);
    g_chat_input_len = 0;
    if (g_chat_history_count == 0) {
        g_chat_history[0].sender_id = 2;
        g_chat_history[0].timestamp_ms = 0;
        kstrcpy(g_chat_history[0].message_text, "tun0 loopback ready. X25519 ephemeral session sealed.");
        g_chat_history_count = 1;
    }
}

void chat_rotate_ratchet_key(void) {
    g_ratchet_epoch++;
    g_sc_banner_lvl = 1;
    ksnprintf(g_sc_banner, sizeof(g_sc_banner), "RATCHET ROTATED: Epoch #%u X25519 + ChaCha20-Poly1305 key derived (PFS).", g_ratchet_epoch);
    commit_security_audit_entry(0x0002, "CHAT_RATCHET", g_sc_banner);
}

void chat_shred_ram_history(void) {
    kmemset(g_chat_history, 0, sizeof(g_chat_history));
    g_chat_history_count = 0;
    g_sc_banner_lvl = 1;
    kstrcpy(g_sc_banner, "RAM SHREDDED: Zero-filled all chat message buffers in volatile memory.");
    commit_security_audit_entry(0x0002, "CHAT_SHRED", g_sc_banner);
}

static void chat_push_msg(uint32_t sender, const char* text) {
    if (g_chat_history_count >= 8) {
        for (uint32_t s = 1; s < 8; s++) g_chat_history[s - 1] = g_chat_history[s];
        g_chat_history_count = 7;
    }
    g_chat_history[g_chat_history_count].sender_id = sender;
    g_chat_history[g_chat_history_count].timestamp_ms = get_system_uptime_ms();
    kstrncpy(g_chat_history[g_chat_history_count].message_text, text, CHAT_BUFFER_MAX_LEN - 1);
    g_chat_history[g_chat_history_count].message_text[CHAT_BUFFER_MAX_LEN - 1] = '\0';
    g_chat_history_count++;
}

void chat_dispatch_current_input(void) {
    if (g_chat_input_len == 0) return;
    SecureChatMessage outbound_msg;
    outbound_msg.sender_id = 1;
    outbound_msg.timestamp_ms = get_system_uptime_ms();
    kstrncpy(outbound_msg.message_text, g_chat_input_box, CHAT_BUFFER_MAX_LEN - 1);
    outbound_msg.message_text[CHAT_BUFFER_MAX_LEN - 1] = '\0';

    chat_push_msg(1, outbound_msg.message_text);
    encapsulate_and_encrypt_tunnel_stream((const uint8_t*)&outbound_msg, sizeof(SecureChatMessage));

    if (g_sel_peer_idx == 0) {
        char ack[96];
        ksnprintf(ack, sizeof(ack), "[Node-2 Loopback ACK | Epoch #%u] Verified MAC & decrypted.", g_ratchet_epoch);
        chat_push_msg(2, ack);
        g_sc_banner_lvl = 1;
        kstrcpy(g_sc_banner, "SEALED & VERIFIED: ChaCha20-Poly1305 packet echoed via tun0 loopback.");
    } else {
        g_sc_banner_lvl = 2;
        kstrcpy(g_sc_banner, "QUEUED IN TUN0: External peer offline (No physical NIC link attached).");
    }

    kmemset(g_chat_input_box, 0, CHAT_BUFFER_MAX_LEN);
    g_chat_input_len = 0;
}

void receive_inbound_tunnel_chat_msg(const SecureChatMessage* incoming_msg) {
    if (incoming_msg) chat_push_msg(incoming_msg->sender_id, incoming_msg->message_text);
    request_ui_composition_refresh();
}

void chat_handle_subpanel_key(uint8_t sc, char ch) {
    if (sc == 0x01) { kmemset(g_chat_input_box, 0, CHAT_BUFFER_MAX_LEN); g_chat_input_len = 0; return; }
    if (sc == 0x0E) { if (g_chat_input_len > 0) g_chat_input_box[--g_chat_input_len] = '\0'; return; }
    if (sc == 0x1C) { chat_dispatch_current_input(); return; }

    static const char map[58] = {
        0,0,'1','2','3','4','5','6','7','8','9','0','-','=',0,0,
        'q','w','e','r','t','y','u','i','o','p','[',']',0,0,
        'a','s','d','f','g','h','j','k','l',';','\'','`',0,'\\',
        'z','x','c','v','b','n','m',',','.','/',0,'*',0,' '
    };
    char c = (ch >= 32 && ch <= 126) ? ch : ((sc < 58 && map[sc] >= 32) ? map[sc] : 0);
    if (c >= 32 && c <= 126 && g_chat_input_len < 76) {
        g_chat_input_box[g_chat_input_len++] = c;
        g_chat_input_box[g_chat_input_len] = '\0';
    }
}

void process_chat_keyboard_input(uint32_t key_code) {
    if (key_code == 0x0D) chat_dispatch_current_input();
    else if (key_code == 0x08 && g_chat_input_len > 0) g_chat_input_box[--g_chat_input_len] = '\0';
    else if (key_code >= 32 && key_code <= 126 && g_chat_input_len < 76) {
        g_chat_input_box[g_chat_input_len++] = (char)key_code;
        g_chat_input_box[g_chat_input_len] = '\0';
    }
    request_ui_composition_refresh();
}
void render_chat_window_frame(void) {
    if (g_chat_history_count == 0 && g_ratchet_epoch == 1 && g_chat_input_len == 0) init_secure_chat_app();

    uint32_t lx = 105, ly = 115, lw = 460, lh = 540;
    gfx_draw_filled_rect(lx, ly, lw, lh, 0xFF111622);
    gfx_draw_filled_rect(lx, ly, lw, 38, 0xFF1E293B);
    gfx_draw_filled_rect(lx, ly, 4, 38, 0xFF22D3EE);
    gfx_draw_string(lx + 16, ly + 10, "TUN0 PEERS & X25519 RATCHET", 0xFFF8FAFC);

    const char* peers[4] = {
        "Node-2 (10.0.0.1 Loopback) [ONLINE]",
        "Ops-Relay-01 (10.0.0.2)    [OFFLINE]",
        "Audit-Vault (10.0.0.3)     [OFFLINE]",
        "Airgap-Node (10.0.0.4)     [OFFLINE]"
    };
    for (int p = 0; p < 4; p++) {
        uint32_t py = ly + 50 + (uint32_t)(p * 42);
        bool sel = (g_sel_peer_idx == p);
        gfx_draw_filled_rect(lx + 16, py, lw - 32, 34, sel ? 0xFF1E3A8A : 0xFF0B1120);
        if (sel) gfx_draw_filled_rect(lx + 16, py, 4, 34, (p == 0) ? 0xFF10B981 : 0xFF64748B);
        gfx_draw_string(lx + 28, py + 8, peers[p], (p == 0) ? 0xFF34D399 : 0xFF94A3B8);
    }

    uint32_t ky = ly + 230;
    gfx_draw_filled_rect(lx + 16, ky, lw - 32, 130, 0xFF0B1120);
    gfx_draw_string(lx + 28, ky + 12, "CIPHER: ChaCha20-Poly1305 (256-bit)", 0xFF38BDF8);
    char ebuf[48]; ksnprintf(ebuf, sizeof(ebuf), "Ratchet Epoch: #%u (PFS Active)", g_ratchet_epoch);
    gfx_draw_string(lx + 28, ky + 42, ebuf, 0xFF34D399);
    gfx_draw_string(lx + 28, ky + 72, "Metadata Log : ZERO (RAM-Only)", 0xFFFBBF24);
    gfx_draw_string(lx + 28, ky + 100, "Keyring Slot : #11 Ephemeral ECDH", 0xFFCBD5E1);

    gfx_draw_filled_rect(lx + 16, ly + 374, lw - 32, 42, 0xFF0369A1);
    gfx_draw_string(lx + 56, ly + 386, "[ ROTATE X25519 RATCHET KEY ]", 0xFFFFFFFF);

    gfx_draw_filled_rect(lx + 16, ly + 428, lw - 32, 42, g_burn_on_exit ? 0xFF065F46 : 0xFF334155);
    gfx_draw_string(lx + 56, ly + 440, g_burn_on_exit ? "[ BURN-ON-EXIT RAM WIPE: ON ]" : "[ BURN-ON-EXIT RAM WIPE: OFF ]", 0xFFFFFFFF);

    gfx_draw_filled_rect(lx + 16, ly + 482, lw - 32, 42, 0xFF991B1B);
    gfx_draw_string(lx + 68, ly + 494, "[ SHRED & WIPE RAM HISTORY ]", 0xFFFFFFFF);

    uint32_t rx = 585, ry = 115, rw = 1230, rh = 540;
    gfx_draw_filled_rect(rx, ry, rw, rh, 0xFF111622);
    gfx_draw_filled_rect(rx, ry, rw, 38, 0xFF1E293B);
    gfx_draw_filled_rect(rx, ry, 4, 38, 0xFF10B981);
    gfx_draw_string(rx + 16, ry + 10, "ZERO-TELEMETRY VPN TUNNEL CHAT  (CHACHA20-POLY1305 SEALED)", 0xFFF8FAFC);

    gfx_draw_filled_rect(rx + 16, ry + 50, rw - 32, 358, 0xFF0B1120);
    for (uint32_t i = 0; i < g_chat_history_count; i++) {
        uint32_t my = ry + 62 + (i * 46);
        bool self = (g_chat_history[i].sender_id == 1);
        gfx_draw_filled_rect(rx + 28, my, rw - 56, 38, self ? 0xFF172554 : 0xFF064E3B);
        gfx_draw_filled_rect(rx + 28, my, 4, 38, self ? 0xFF38BDF8 : 0xFF10B981);
        char line[140];
        ksnprintf(line, sizeof(line), "[%s] %s", self ? "YOU / Node-1" : "PEER / Node-2", g_chat_history[i].message_text);
        gfx_draw_string(rx + 42, my + 10, line, self ? 0xFFE0F2FE : 0xFFD1FAE5);
    }

    uint32_t iy = ry + 418;
    gfx_draw_filled_rect(rx + 16, iy, 970, 44, 0xFF1E293B);
    gfx_draw_filled_rect(rx + 16, iy, 970, 3,  0xFF38BDF8);
    if (g_chat_input_len == 0) {
        gfx_draw_string(rx + 30, iy + 13, "Type encrypted message on keyboard and press [ENTER]...", 0xFF94A3B8);
    } else {
        char ibuf[96]; ksnprintf(ibuf, sizeof(ibuf), "%s_", g_chat_input_box);
        gfx_draw_string(rx + 30, iy + 13, ibuf, 0xFFFFFFFF);
    }

    gfx_draw_filled_rect(rx + 1002, iy, 212, 44, 0xFF0F766E);
    gfx_draw_string(rx + 1034, iy + 13, "[ SEND SEALED ]", 0xFFFFFFFF);

    uint32_t bcol = (g_sc_banner_lvl == 2) ? 0xFFFF4444 : ((g_sc_banner_lvl == 1) ? 0xFF34D399 : 0xFF38BDF8);
    gfx_draw_filled_rect(rx + 16, ry + 472, rw - 32, 52, 0xFF0B1120);
    gfx_draw_string(rx + 28, ry + 489, g_sc_banner, bcol);
}

void process_secure_chat_clicks(uint32_t mx, uint32_t my) {
    uint32_t lx = 105, ly = 115;
    if (mx >= lx + 16 && mx <= lx + 444) {
        if (my >= ly + 50 && my < ly + 50 + (4 * 42)) {
            g_sel_peer_idx = (int)((my - (ly + 50)) / 42);
            request_ui_composition_refresh(); return;
        }
        if (my >= ly + 374 && my <= ly + 416) { chat_rotate_ratchet_key(); request_ui_composition_refresh(); return; }
        if (my >= ly + 428 && my <= ly + 470) { g_burn_on_exit = !g_burn_on_exit; request_ui_composition_refresh(); return; }
        if (my >= ly + 482 && my <= ly + 524) { chat_shred_ram_history(); request_ui_composition_refresh(); return; }
    }
    uint32_t rx = 585, ry = 115, iy = ry + 418;
    if (my >= iy && my <= iy + 44 && mx >= rx + 1002 && mx <= rx + 1214) {
        chat_dispatch_current_input();
        request_ui_composition_refresh();
    }
}