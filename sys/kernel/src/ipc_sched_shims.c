#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"
#include "kstring.h"
#include "kernel.h"

typedef struct {
    uint64_t thread_id;
    uint64_t process_id;
    uint64_t cpu_registers[16];
    void*    stack_pointer;
    uint32_t personality;
    uint32_t state;
} shim_tcb_t;

static kernel_thread_t g_boot_kernel_thread = { 1, 1, PERSONALITY_NATIVE, 1 };
static shim_tcb_t g_boot_tcb = { 1, 1, {0}, NULL, 0, 1 };
static uint32_t g_next_tid = 2;
static uint8_t  g_last_ipc_payload[512];
static uint32_t g_last_ipc_sender = 0;
static uint32_t g_last_ipc_len = 0;
static bool     g_has_ipc_msg = false;

void initialize_scheduler(void) { g_boot_kernel_thread.state = 1; g_boot_tcb.state = 1; }
kernel_thread_t* get_current_active_thread(void) { return &g_boot_kernel_thread; }
void* native_get_current_running_thread(void) { return (void*)&g_boot_tcb; }
void kernel_scheduler_yield(void) { __asm__ volatile ("pause"); }
int32_t thread_create(void (*thread_func)(void), const char* thread_name) { (void)thread_func; (void)thread_name; return (int32_t)(g_next_tid++); }
void native_terminate_thread(void* thread) { if (thread != NULL) ((shim_tcb_t*)thread)->state = 2; }
void spawn_user_space_daemon(const char* binary_vfs_path, uint64_t assigned_pid) { (void)binary_vfs_path; (void)assigned_pid; }
void sys_scheduler_spawn_user_process(uint32_t pid, const char* FHS_binary_path) { (void)pid; (void)FHS_binary_path; }
void invoke_subsystem_process(const char* path) { (void)path; }
void native_spawn_process_from_path(const char* path) { (void)path; }
void sandbox_inject_environment_variable(uint32_t pid, const char* key, const char* value) { (void)pid; (void)key; (void)value; }

void native_ipc_send(uint32_t target_pid, uint32_t cmd, const void* payload, size_t size) {
    (void)cmd;
    g_last_ipc_sender = target_pid;
    g_last_ipc_len = (size > sizeof(g_last_ipc_payload)) ? sizeof(g_last_ipc_payload) : (uint32_t)size;
    if (payload != NULL && g_last_ipc_len > 0) kmemcpy(g_last_ipc_payload, payload, g_last_ipc_len);
    else kmemset(g_last_ipc_payload, 0, sizeof(g_last_ipc_payload));
    g_has_ipc_msg = true;
}

void native_ipc_call_kernel_to_user(uint32_t target_pid, uint32_t cmd, void* send_buf, size_t size) { native_ipc_send(target_pid, cmd, send_buf, size); }
void native_ipc_forward_message(uint32_t target_pid, uint32_t cmd, void* payload, size_t size) { native_ipc_send(target_pid, cmd, payload, size); }
void native_ipc_send_from_isr(uint32_t target_pid, uint32_t cmd, void* payload, size_t size) { native_ipc_send(target_pid, cmd, payload, size); }
void native_ipc_send_to_subsystem(uint64_t subsystem_pid, uint32_t code, void* context) { native_ipc_send((uint32_t)subsystem_pid, code, context, context ? sizeof(uint64_t) : 0); }
void kernel_broadcast_ipc_message(uint32_t event_code, const char* details) { native_ipc_send(0xFFFFFFFFU, event_code, details, details ? (kstrlen(details) + 1) : 0); }

void native_ipc_receive_message(uint32_t target_pid, void* packet) {
    (void)target_pid;
    if (packet != NULL && g_has_ipc_msg && g_last_ipc_len > 0) kmemcpy(packet, g_last_ipc_payload, g_last_ipc_len);
}

int32_t sys_ipc_receive_message(uint32_t channel_id, uint32_t* sender_pid, uint8_t* buffer, uint32_t max_len) {
    (void)channel_id;
    if (!g_has_ipc_msg) return 0;
    if (sender_pid != NULL) *sender_pid = g_last_ipc_sender;
    uint32_t n = (g_last_ipc_len < max_len) ? g_last_ipc_len : max_len;
    if (buffer != NULL && n > 0) kmemcpy(buffer, g_last_ipc_payload, n);
    g_has_ipc_msg = false;
    return (int32_t)n;
}

void native_ipc_reply_message(uint64_t client_pid, void* packet) { native_ipc_send((uint32_t)client_pid, 0, packet, packet ? 64 : 0); }
void* native_kernel_get_last_ipc_response_payload(void) { return (void*)g_last_ipc_payload; }
void native_ipc_revoke_process_capabilities(uint64_t pid) { (void)pid; }

void lwip_init_stack(void) {}
void lwip_poll_timers(void) {}
void lwip_poll_packets(void) {}
void inject_packet_into_local_loopback(const uint8_t* raw_frame, uint32_t frame_len) { (void)raw_frame; (void)frame_len; }
void send_physical_network_packet(uint32_t destination_ip, const uint8_t* buffer, uint32_t length) { (void)destination_ip; (void)buffer; (void)length; }

uint32_t parse_ipv4_string_to_int(const char* ip_str) {
    if (ip_str == NULL) return 0;
    uint32_t parts[4] = {0, 0, 0, 0};
    int idx = 0;
    for (const char* p = ip_str; *p != '\0' && idx < 4; p++) {
        if (*p >= '0' && *p <= '9') parts[idx] = (parts[idx] * 10U) + (uint32_t)(*p - '0');
        else if (*p == '.') idx++;
    }
    return (parts[0] << 24) | (parts[1] << 16) | (parts[2] << 8) | parts[3];
}

const char* query_last_detected_attacker_ip(void) { return "0.0.0.0"; }

typedef struct {
    uint64_t total_packets_inspected;
    uint64_t total_packets_dropped;
    uint64_t total_tarpit_redirects;
} FirewallStatsRegistry;

static FirewallStatsRegistry g_fw_stats_registry = { 0, 0, 0 };

const FirewallStatsRegistry* sys_get_firewall_stats(void) {
    return &g_fw_stats_registry;
}

void set_net_ring_cpu_tuning_profile(uint32_t profile_id) { (void)profile_id; }


bool process_packet_in_tarpit(uint32_t src_ip, uint16_t src_port, uint16_t dst_port, uint8_t flags, uint32_t seq) { (void)src_ip; (void)src_port; (void)dst_port; (void)flags; (void)seq; return false; }
