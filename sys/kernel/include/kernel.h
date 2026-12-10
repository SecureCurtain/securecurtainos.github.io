#pragma once
#include "stdint.h"
#include "stddef.h"
#include "pmm.h"

// Environment personality flags matching your loader.bin expectations
#ifndef PERSONALITY_NATIVE_DEFINED
#define PERSONALITY_NATIVE_DEFINED
typedef enum {
    PERSONALITY_NATIVE  = 0,
    PERSONALITY_WINDOWS = 1
} os_personality_t;
#endif

// Thread definition hook extension
typedef struct {
    uint64_t         thread_id;
    uint64_t         process_id;
    os_personality_t personality; // Explicitly tracks if thread belongs to the win32 sandbox
    uint32_t         state;       // 0=Ready, 1=Running, 2=Blocked
} kernel_thread_t;

// ðŸ›¡ï¸ SECURITY CONFIGURATION: Structure layout mapping the modern, authenticated UEFI parameter frame
typedef struct {
    uintptr_t               framebuffer_address;     // Physical base address of the GPU canvas
    uint32_t                screen_width;
    uint32_t                screen_height;
    uint32_t                pixels_per_scan_line;
    
    pmm_memory_map_entry_t* firmware_memory_map;    // UEFI-passed structural layout segments array
    size_t                  memory_map_entry_count;  // Precise hardware fragment entry count
    uintptr_t               bitmap_target_physical;  // Dynamically computed physical tracking address
} boot_parameters_t;

// --- Primary Microkernel Diagnostic and Entry API ---

/**
 * ðŸ›¡ï¸ Clears the graphics canvas framebuffer with a zeroed mask.
 */
void clear_screen(void);

/**
 * ðŸ›¡ï¸ Renders white text output onto the diagnostics canvas at a specified row stride.
 */
void print_string(const char* str, int row);

/**
 * ðŸ›¡ï¸ PRIMARY BOOTSTRAP PIPELINE & COMPATIBILITY ENTRY POINTS
 */
void kmain(boot_parameters_t* params);
void kernel_main(boot_parameters_t* params);
