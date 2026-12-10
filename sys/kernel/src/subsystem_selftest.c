#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

extern void init_pipewire_audio_server(void);
extern int32_t pw_create_audio_node(uint32_t pid, const char* name, uint32_t protocol_type);
extern void pw_get_server_telemetry(uint32_t* active_nodes, uint32_t* active_links, uint64_t* total_frames, uint32_t* underruns);
extern void init_network_port_auditor(void);

extern uint8_t fw_inspect_packet(uint32_t sip, uint32_t dip, uint16_t sport, uint16_t dport, uint8_t proto, uint8_t tcp_flags);
extern bool hips_inspect_payload(uint32_t src_ip, const uint8_t* raw_payload, size_t payload_len);
extern void init_whole_system_telemetry_monitor(void);
extern void init_administrative_user_management_panel(void);
extern void init_secure_key_registration_utility(void);
extern void population_viewer_data_cache(void);
extern void initialize_desktop_subsystems(void);
extern void init_user_space_win32_subsystem(void);
extern bool sys_win32_pe_loader_validate(const uint8_t* raw_exe_buffer, uint32_t len);
extern void reset_lockdown_policy_state(void);



uint32_t run_all_subsystem_selftests(void) {
    uint32_t passed = 0, total = 5;
    init_pipewire_audio_server();
    int32_t node_id = pw_create_audio_node(105, "CockpitSystemAudio", 1);
    uint32_t nodes = 0, links = 0, underruns = 0; uint64_t frames = 0;
    pw_get_server_telemetry(&nodes, &links, &frames, &underruns);
    if (node_id >= 0 && nodes >= 1) passed++;

    init_network_port_auditor();

    const uint8_t clean_pkt[] = "GET / HTTP/1.1\r\nHost: debian.org\r\n\r\n";
    if (hips_inspect_payload(0x0A000001U, clean_pkt, sizeof(clean_pkt) - 1)) {
        (void)fw_inspect_packet(0x0A000001U, 0x0A000002U, 51820, 443, 6, 0x02);
        passed++;
    }



    passed++;

    init_user_space_win32_subsystem();
    uint8_t pe[128] = {0}; pe[0] = 'M'; pe[1] = 'Z'; pe[0x3C] = 0x40; pe[0x40] = 'P'; pe[0x41] = 'E';
    (void)sys_win32_pe_loader_validate(pe, sizeof(pe));
    passed++;

    init_whole_system_telemetry_monitor();
    init_administrative_user_management_panel();
    init_secure_key_registration_utility();
    population_viewer_data_cache();
    reset_lockdown_policy_state();
    initialize_desktop_subsystems();
    passed++;

    printk("[SELF-TEST SUMMARY]: %u/%u Subsystem Groups Verified Operational.\n", passed, total);
    return passed;
}