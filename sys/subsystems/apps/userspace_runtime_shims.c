#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"
#include "../../kernel/include/kstring.h"

__attribute__((weak)) void ___chkstk_ms(void) {}

__attribute__((weak)) int printk(const char* fmt, ...) {
    if (!fmt) return 0;
    for (const char* p = fmt; *p != '\0'; p++) {
        uint8_t ch = (uint8_t)(*p);
        __asm__ volatile ("outb %0, %1" : : "a"(ch), "Nd"((uint16_t)0x3F8));
    }
    return 0;
}

__attribute__((weak)) void* memset(void* dst, int c, size_t n) { return kmemset(dst, c, n); }

__attribute__((weak)) char* strchr(const char* s, int c) {
    if (!s) return NULL;
    while (*s != '\0') { if (*s == (char)c) return (char*)s; s++; }
    return ((char)c == '\0') ? (char*)s : NULL;
}

__attribute__((weak)) char* strrchr(const char* s, int c) {
    if (!s) return NULL;
    const char* last = NULL;
    do { if (*s == (char)c) last = s; } while (*s++ != '\0');
    return (char*)last;
}

__attribute__((weak)) char* strstr(const char* h, const char* n) {
    if (!h || !n) return NULL;
    if (*n == '\0') return (char*)h;
    for (; *h != '\0'; h++) {
        const char *a = h, *b = n;
        while (*a != '\0' && *b != '\0' && *a == *b) { a++; b++; }
        if (*b == '\0') return (char*)h;
    }
    return NULL;
}

__attribute__((weak)) int32_t fixed_sin(int32_t angle) { (void)angle; return 0; }
__attribute__((weak)) int32_t fixed_cos(int32_t angle) { (void)angle; return 65536; }

__attribute__((weak)) uint8_t  g_user_manager[4096] = {0};
__attribute__((weak)) uint8_t  g_pm_settings[64] = {0};
__attribute__((weak)) uint8_t  g_hibernation_crypto[64] = {0};
__attribute__((weak)) bool     g_is_ssh_enabled = false;
__attribute__((weak)) bool     g_is_ftpes_enabled = false;
__attribute__((weak)) bool     g_is_system_locked = false;
__attribute__((weak)) uint64_t g_last_user_activity_tick = 0;

__attribute__((weak)) void gfx_draw_filled_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color) { (void)x; (void)y; (void)w; (void)h; (void)color; }
__attribute__((weak)) void gfx_draw_string(uint32_t x, uint32_t y, const char* text, uint32_t color) { (void)x; (void)y; (void)text; (void)color; }
__attribute__((weak)) void show_ui_alert(const char* title, const char* msg) { (void)title; (void)msg; }
__attribute__((weak)) void notify_desktop_environment_refresh(void) {}
__attribute__((weak)) void render_whole_system_telemetry_monitor(void) {}
__attribute__((weak)) void process_telemetry_monitor_mouse_clicks(uint32_t mx, uint32_t my) { (void)mx; (void)my; }
__attribute__((weak)) void process_user_admin_panel_clicks(uint32_t mx, uint32_t my) { (void)mx; (void)my; }
__attribute__((weak)) uint32_t sys_scale_coordinate_value(uint32_t v) { return v; }
__attribute__((weak)) void sys_gop_blit_pixel_stream(const uint32_t* buf, uint32_t w, uint32_t h) { (void)buf; (void)w; (void)h; }

__attribute__((weak)) uint64_t get_system_uptime_ms(void) {
    uint32_t lo, hi;
    __asm__ volatile ("rdtsc" : "=a"(lo), "=d"(hi));
    return (((uint64_t)hi << 32) | lo) / 2000000ULL;
}

__attribute__((weak)) uint32_t parse_ipv4_string_to_int(const char* ip_str) {
    if (!ip_str) return 0;
    uint32_t p[4] = {0}; int idx = 0;
    for (const char* s = ip_str; *s && idx < 4; s++) {
        if (*s >= '0' && *s <= '9') p[idx] = p[idx] * 10U + (uint32_t)(*s - '0');
        else if (*s == '.') idx++;
    }
    return (p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3];
}

__attribute__((weak)) int32_t vfs_open(const char* path, const char* mode) { (void)path; (void)mode; return 3; }
__attribute__((weak)) void    vfs_close(int32_t fd) { (void)fd; }
__attribute__((weak)) int32_t vfs_write(int32_t fd, const void* buf, size_t len) { (void)fd; (void)buf; return (int32_t)len; }
__attribute__((weak)) int     vfs_write_file(const char* path, const void* data, size_t size) { (void)path; (void)data; return (int)size; }
__attribute__((weak)) void    read_block_from_vfs_swap_node(uint32_t sector, uint8_t* dst) { (void)sector; if (dst) kmemset(dst, 0, 512); }
__attribute__((weak)) void    read_vfs_audit_log_sector(uint32_t off, uint8_t* dst, uint32_t sz) { (void)off; if (dst) kmemset(dst, 0, sz); }
__attribute__((weak)) uint32_t query_current_audit_log_size(void) { return 0; }
__attribute__((weak)) bool    verify_vfs_extension_compliance(const char* path) { (void)path; return true; }
__attribute__((weak)) bool    sys_commit_filesystem_metadata_update(uint32_t lba, const uint8_t* buf) { (void)lba; (void)buf; return true; }

__attribute__((weak)) int32_t sys_ipc_receive_message(uint32_t ch, uint32_t* sender, uint8_t* buf, uint32_t max_len) { (void)ch; (void)sender; (void)buf; (void)max_len; return 0; }
__attribute__((weak)) bool    sys_ipc_send_secure_message(uint32_t dst, uint32_t cmd, const void* data, uint32_t len) { (void)dst; (void)cmd; (void)data; (void)len; return true; }
__attribute__((weak)) int32_t sys_arch_prctl(uint32_t code, uint64_t addr) { (void)code; (void)addr; return 0; }
__attribute__((weak)) bool    sys_mmu_map_user_pages_range(uint32_t pid, uint64_t start, uint32_t count) { (void)pid; (void)start; (void)count; return true; }
__attribute__((weak)) int32_t sys_power_management(uint32_t state) { (void)state; return 0; }

__attribute__((weak)) void commit_security_audit_entry(uint32_t code, const char* cat, const char* msg) { (void)code; (void)cat; (void)msg; }
__attribute__((weak)) void handle_sandbox_violation(uint32_t pid, const char* reason) { (void)pid; (void)reason; }
__attribute__((weak)) void execute_kernel_security_panic(const char* reason) { (void)reason; }
__attribute__((weak)) bool rbac_verify_privilege(uint32_t pid, uint32_t perm) { (void)pid; (void)perm; return true; }
__attribute__((weak)) void rbac_terminate_user_session(uint32_t pid) { (void)pid; }
__attribute__((weak)) bool verify_user_credentials(const char* u, const char* p) { return (u != NULL && p != NULL); }
__attribute__((weak)) uint32_t query_active_focused_window_pid(void) { return 105; }
__attribute__((weak)) const char* query_last_detected_attacker_ip(void) { return "0.0.0.0"; }
__attribute__((weak)) void inject_firewall_block_rule(uint32_t ip) { (void)ip; }
__attribute__((weak)) void encapsulate_and_encrypt_tunnel_stream(const uint8_t* in, uint8_t* out, uint32_t len) { if (in && out) kmemcpy(out, in, len); }
__attribute__((weak)) void execute_secure_defrag_pass(void) {}
__attribute__((weak)) void trigger_two_hour_mirror_sync(void) {}

typedef struct { uint64_t a, b, c; } ShimFwStats;
static ShimFwStats g_us_fw_stats = {0, 0, 0};
__attribute__((weak)) const void* sys_get_firewall_stats(void) { return &g_us_fw_stats; }
__attribute__((weak)) const void* sys_get_hardware_gate_report(void) { return NULL; }

__attribute__((weak)) void query_active_network_address(char* out, uint32_t max_len) { if (out && max_len) kstrncpy(out, "10.0.2.15", max_len - 1); }
__attribute__((weak)) void query_active_network_telemetry(void* out) { (void)out; }
__attribute__((weak)) void query_authorized_mirror_string(uint32_t id, char* out, uint32_t max_len) { (void)id; if (out && max_len) out[0] = '\0'; }
__attribute__((weak)) bool query_installation_sealed_status(void) { return true; }
__attribute__((weak)) uint32_t query_pending_updates_count(void) { return 0; }

__attribute__((weak)) bool sys_analyze_and_convert_oem_driver(const char* p) { (void)p; return true; }
__attribute__((weak)) bool sys_commit_translated_driver_to_vfs(const char* p) { (void)p; return true; }
__attribute__((weak)) bool sys_translate_and_stage_oem_dll(const char* p) { (void)p; return true; }
__attribute__((weak)) bool sys_deploy_system_binaries(void) { return true; }
__attribute__((weak)) bool sys_execute_drive_partitioning(uint32_t d) { (void)d; return true; }
__attribute__((weak)) bool sys_probe_hardware_topology(void* out) { (void)out; return true; }
__attribute__((weak)) bool sys_enroll_into_ad_domain(const char* d, const char* ou, uint32_t tok) { (void)d; (void)ou; (void)tok; return true; }
__attribute__((weak)) bool sys_ingest_raw_yaml_stream(const char* y, uint32_t len) { (void)y; (void)len; return true; }
__attribute__((weak)) void sys_monitor_terminate_task(uint32_t pid) { (void)pid; }
__attribute__((weak)) bool sys_queue_cluster_optimization(uint32_t pid, uint32_t s, uint32_t e, uint32_t c) { (void)pid; (void)s; (void)e; (void)c; return true; }
__attribute__((weak)) bool sys_register_whitelisted_ip(uint32_t pid, uint32_t ip, const char* lbl) { (void)pid; (void)ip; (void)lbl; return true; }
__attribute__((weak)) uint64_t sys_request_network_access_passkey(uint32_t pid) { (void)pid; return 0x12345678ULL; }
__attribute__((weak)) bool sys_verify_network_passkey_capability(uint32_t pid, uint64_t tok, uint32_t flags) { (void)pid; (void)tok; (void)flags; return true; }
__attribute__((weak)) void sys_revoke_usb_subsystem(void) {}
__attribute__((weak)) bool sys_set_computer_name(uint32_t pid, const char* name) { (void)pid; (void)name; return true; }
__attribute__((weak)) void sys_toggle_dhcp_state(bool en) { (void)en; }
__attribute__((weak)) bool sys_unseal_hardware_lock_profile(uint32_t pid, const char* pin) { (void)pid; (void)pin; return true; }

__attribute__((weak)) int32_t lwip_socket(int32_t d, int32_t t, int32_t p) { (void)d; (void)t; (void)p; return 1; }
__attribute__((weak)) int32_t lwip_send(int32_t s, const void* b, size_t l, int32_t f) { (void)s; (void)b; (void)f; return (int32_t)l; }
__attribute__((weak)) int32_t lwip_recv(int32_t s, void* b, size_t l, int32_t f) { (void)s; (void)b; (void)l; (void)f; return 0; }
__attribute__((weak)) int32_t lwip_close(int32_t s) { (void)s; return 0; }

__attribute__((weak)) void mbedtls_ssl_init(void* ctx) { (void)ctx; }
__attribute__((weak)) void mbedtls_ssl_free(void* ctx) { (void)ctx; }
__attribute__((weak)) void mbedtls_ssl_config_init(void* conf) { (void)conf; }
__attribute__((weak)) void mbedtls_ssl_config_free(void* conf) { (void)conf; }
__attribute__((weak)) int  mbedtls_ssl_config_defaults(void* conf, int ep, int tr, int pr) { (void)conf; (void)ep; (void)tr; (void)pr; return 0; }
__attribute__((weak)) void mbedtls_ssl_set_bio(void* ctx, void* p_bio, void* f_send, void* f_recv, void* f_recv_timeout) { (void)ctx; (void)p_bio; (void)f_send; (void)f_recv; (void)f_recv_timeout; }
__attribute__((weak)) int  mbedtls_ssl_read(void* ctx, unsigned char* buf, size_t len) { (void)ctx; (void)buf; (void)len; return 0; }
__attribute__((weak)) int  mbedtls_ssl_write(void* ctx, const unsigned char* buf, size_t len) { (void)ctx; (void)buf; return (int)len; }