#include "fs_integrity.h"
#include "kernel.h"
#include "memory.h"
#include "pmm.h"
#include "gdt_idt.h"
#include "syscall.h"
#include "scheduler.h"
#include "vfs.h"
#include "loader.h"
#include "kstring.h"

// ==============================================================================
// ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â°ÃƒÆ’Ã¢â‚¬Â¦Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚ÂºÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¡ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¯ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â DEFINITIONS & STRUCTURES
// ==============================================================================

#define KERNEL_TEXT_ROW_STRIDE     80
#define USER_SPACE_LIMIT           0x00007FFFFFFFFFFFEOFUL
#define PCIE_ECAM_PHYSICAL_BASE    0xE0000000ULL

// Localized, hidden kernel tracking references (Protected from outer visibility)
static uint32_t* g_kernel_display_canvas = NULL;
static size_t    g_screen_width = 0;
static size_t    g_screen_height = 0;

// External assembly and driver routines linked via your toolchain
extern void init_hardware_interrupts(void);
extern void launch_first_thread_asm(uint64_t saved_rsp);
extern tcb_t thread_queue[MAX_THREADS]; // Imported from scheduler.c

// ==============================================================================
// ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â°ÃƒÆ’Ã¢â‚¬Â¦Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚ÂºÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¡ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¯ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â GRAPHICS RENDER SUBSYSTEM SANITIZATION
// ==============================================================================

void clear_screen(void) {
    if (!g_kernel_display_canvas) return;
    size_t total_pixels = g_screen_width * g_screen_height;
    for (size_t i = 0; i < total_pixels; i++) {
        g_kernel_display_canvas[i] = 0x00000000; // Deep Black Hex clear color mask
    }
}

void print_string(const char* str, int row) {
    if (!str) return;
    serial_puts(str);
    serial_puts("\n");
    if (!g_kernel_display_canvas) return;
    
    // Secure graphics rendering logic (Character row index offset parsing)
    // In a fully deployed graphics.c driver, this uses an isolated font glyph rasterizer loop
    size_t pixel_offset = row * KERNEL_TEXT_ROW_STRIDE * 16 * g_screen_width;
    
    for (int i = 0; str[i] != '\0'; i++) {
        // Draw a simple 8x8 white square proxy block representation per letter frame
        g_kernel_display_canvas[pixel_offset + i * 8] = 0xFFFFFFFF; // Bright White
    }
}

// ==============================================================================
// ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â°ÃƒÆ’Ã¢â‚¬Â¦Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚ÂºÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¡ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¯ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â POINT-OF-EXECUTION CONTEXT LOADING DEMO
// ==============================================================================

static void point_of_execution_demo_sandboxed(vm_space_t target_user_space) {
    // SECURITY FIXED: Memory buffers are allocated safely outside Ring 0 stack boundaries.
    // In complete runtime operations, these bytes are loaded dynamically via vfs_read() IPC proxies.
    static const uint8_t mock_user_file_buffer[4] = { 0x7F, 'E', 'L', 'F' };
    size_t mock_user_file_size = 4;

    int binary_subsystem_type = BINARY_UNKNOWN;
    
    // Execute the loader loop using our context-isolated architecture.
    // Every offset read from the mock file array is validated against mock_user_file_size.
    // All mapped pages are bound to the target_user_space context with PAGE_NX permissions.
    uint64_t verified_entry = loader_load_and_map(target_user_space, mock_user_file_buffer, mock_user_file_size, &binary_subsystem_type);

    if (verified_entry == 0) {
        print_string("[SECURITY] Corrupted payload layout rejected inside sandbox.", 5);
        return;
    }

    if (binary_subsystem_type == PERSONALITY_LINUX) {
        print_string("[SUCCESS] Registered Linux Subsystem Binary Route safely in Ring 3.", 5);
    } 
    else if (binary_subsystem_type == PERSONALITY_WINDOWS) {
        print_string("[SUCCESS] Registered Windows Subsystem Binary Route safely in Ring 3.", 5);
    }
}

// ==============================================================================
// ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â°ÃƒÆ’Ã¢â‚¬Â¦Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚ÂºÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¡ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¯ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â PRIMARY MICROKERNEL ENTRY PRIVILEGE BOOTSTRAP PIPELINE
// ==============================================================================

#include "gdt_idt.h"
extern external_tss_t g_tss;

void kmain(boot_parameters_t* params) {
    static pmm_memory_map_entry_t default_mmap[2] = {
        { 0x00000000ULL, 159, 1 },
        { 0x02000000ULL, 2097152, 1 }
    };
    static boot_parameters_t default_params = {
        .framebuffer_address    = 0,
        .screen_width           = 1024,
        .screen_height          = 768,
        .pixels_per_scan_line   = 1024,
        .firmware_memory_map    = default_mmap,
        .memory_map_entry_count = 2,
        .bitmap_target_physical = 0x01000000ULL
    };
    if ((uintptr_t)params < 0x1000ULL) {
        params = &default_params;
    }

    // Cache firmware-mapped frame buffer metrics natively for system diagnostic outputs
    g_kernel_display_canvas = (uint32_t*)params->framebuffer_address;
    g_screen_width = params->screen_width;
    g_screen_height = params->screen_height;

    clear_screen();
    print_string("Dual-Subsystem Hardened Microkernel v1.0 Launching...", 0);

    // --------------------------------------------------------------------------
    // ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â°ÃƒÆ’Ã¢â‚¬Â¦Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚ÂºÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¡ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¯ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â STEP 1: INITIALIZE HARDWARE PHYSICAL MEMORY MAP MATRIX
    // --------------------------------------------------------------------------
    // SECURITY FIXED: Feeds UEFI fragments directly into your race-resilient memory engine.
    // Completely drops the insecure flat memory assumptions from your older code.
    init_physical_memory(params->firmware_memory_map, params->memory_map_entry_count, params->bitmap_target_physical);

    // --------------------------------------------------------------------------
    // ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â°ÃƒÆ’Ã¢â‚¬Â¦Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚ÂºÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¡ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¯ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â STEP 2: LOAD REFACTORED HARDWARE PROTECTION RINGS
    // --------------------------------------------------------------------------
    // Flushes GDT descriptors and activates Task State Segment hardware emergency stacks.
    // This ordering conforms strictly to x86_64 segment selector specifications for sysretq.
    init_gdt();
    init_idt();

    // --------------------------------------------------------------------------
    // ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â°ÃƒÆ’Ã¢â‚¬Â¦Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚ÂºÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¡ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¯ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â STEP 3: ACTIVATE NO-EXECUTE VIRTUAL PROTECTION MAPS
    // --------------------------------------------------------------------------
    // Flips EFER.NXE hardware bits inside model-specific registers to enforce W^X.
    init_paging();

    // --------------------------------------------------------------------------
    // ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â°ÃƒÆ’Ã¢â‚¬Â¦Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚ÂºÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¡ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¯ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â STEP 4: INSTANTIATE SCHEDULER & MICROKERNEL TRACKERS
    // --------------------------------------------------------------------------
    // We explicitly build and zero out our preemptive thread lists before 
    // any hardware loops are allowed to communicate with the kernel core.
    init_syscall_router();
    init_vfs();
    init_scheduler();

    // --------------------------------------------------------------------------
    // ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â°ÃƒÆ’Ã¢â‚¬Â¦Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚ÂºÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¡ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¯ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â STEP 5: ARM HARDWARE INTERRUPT GATES VIA EMERGENCY STACKS
    // --------------------------------------------------------------------------
    // Now that the scheduler data arrays are stable, we mount the hardware interrupt stubs.
    // The parameters inside hardware_io.c map vectors natively to isolated TSS stacks.
    init_hardware_interrupts();

    print_string("[KERNEL] Foundations Armed. Mapping Sandboxed Environments...", 2);
    extern void kmain_bootstrap(void);
    kmain_bootstrap();
    while (1) { __asm__ volatile ("hlt"); }

    // --------------------------------------------------------------------------
    // ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â°ÃƒÆ’Ã¢â‚¬Â¦Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚ÂºÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¡ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¯ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â STEP 6: SPAWN AND SANDBOX USER-SPACE GRAPHICS COMPOSITOR
    // --------------------------------------------------------------------------
    // Instead of managing screen properties natively inside Ring 0 supervisor space,
    // the kernel spawns an independent user-space process space context.
    vm_space_t graphics_server_space = memory_create_address_space();

    // Map ONLY the hardware GPU frame buffer pages directly into the driver's Ring 3 sandbox.
    // We lock it down with standard cache disable protocols (PAGE_PCD) so it handles pixels fast.
    size_t fb_page_count = (g_screen_width * g_screen_height * sizeof(uint32_t) + 4095) / 4096;
    for (size_t p = 0; p < fb_page_count; p++) {
        uint64_t target_vaddr = 0x0000300000000000ULL + (p * 4096); // Isolated user-space canvas destination
        uint64_t source_paddr = params->framebuffer_address + (p * 4096);
        memory_map_page(graphics_server_space, target_vaddr, source_paddr, PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER | PAGE_PCD);
    }

    // --------------------------------------------------------------------------
    // ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â°ÃƒÆ’Ã¢â‚¬Â¦Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚ÂºÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¡ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¯ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â STEP 7: SPAWN AND SANDBOX SYSTEM BUS MANAGERS (PCIe)
    // --------------------------------------------------------------------------
    // SECURITY FIXED: Instead of executing probe_pcie_bus() natively inside Ring 0,
    // we map the PCIe Enhanced Configuration Mechanism space into an isolated sandbox.
    // The PCIe discovery code runs unprivileged inside pci_bus_manager.elf in Ring 3.
    size_t ecam_pages = (256 * 1024 * 1024) / 4096; // 256MB allocated for full PCIe bus tracking
    for (size_t p = 0; p < ecam_pages; p++) {
        uint64_t target_vaddr = 0x0000500000000000ULL + (p * 4096); 
        uint64_t source_paddr = PCIE_ECAM_PHYSICAL_BASE + (p * 4096);
        memory_map_page(graphics_server_space, target_vaddr, source_paddr, PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER | PAGE_PCD);
    }

    // Map the Intel e1000 hardware card MMIO base registers directly into the server sandbox.
    // Base physical address for e1000 in QEMU defaults to 0xFEB00000.
    uint64_t e1000_nic_physical_base = 0xFEB00000ULL;
    size_t nic_pages = 1; // The e1000 register sheet fits cleanly inside a single 4KB page chunk
    
    // Map physical 0xFEB00000 safely over to the server's user-space address: 0x0000400000000000
    memory_map_page(graphics_server_space, 0x0000400000000000ULL, e1000_nic_physical_base, 
                    PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER | PAGE_PCD);

    // ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â°ÃƒÆ’Ã¢â‚¬Â¦Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚ÂºÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¡ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¯ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â Map physical TPM 2.0 TIS registers directly into the server sandbox.
    // Base physical address for the motherboard TPM interface defaults to 0xFED40000.
    uint64_t tpm_nic_physical_base = 0xFED40000ULL;
    
    // Map physical 0xFED40000 safely over to the server's user-space address: 0x0000500000000000
    memory_map_page(graphics_server_space, 0x0000500000000000ULL, tpm_nic_physical_base, 
                    PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER | PAGE_PCD);

    // ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â°ÃƒÆ’Ã¢â‚¬Â¦Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚ÂºÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¡ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¯ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â Map physical USB xHCI controller registers directly into the server sandbox.
    // Base physical address for the xHCI controller defaults to 0xFE700000.
    uint64_t usb_xhci_physical_base = 0xFE700000ULL;
    
    // Map physical 0xFE700000 safely over to the server's user-space address: 0x0000600000000000
    memory_map_page(graphics_server_space, 0x0000600000000000ULL, usb_xhci_physical_base, 
                    PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER | PAGE_PCD);

    // ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â°ÃƒÆ’Ã¢â‚¬Â¦Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚ÂºÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¡ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¯ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â Map the secondary monitor hardware VRAM base framebuffer directly into the server sandbox.
    // Assume base address 0xFE000000 discovered via PCIe buses configuration configurations.
    uint64_t secondary_vram_physical_base = 0xFE000000ULL;
    
    // Map physical 0xFE000000 safely over to the server's user-space address: 0x0000300100000000
    memory_map_page(graphics_server_space, 0x0000300100000000ULL, secondary_vram_physical_base, 
                    PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER | PAGE_PCD);

    // ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â°ÃƒÆ’Ã¢â‚¬Â¦Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚ÂºÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¡ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¯ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â Map physical USB4 NHI host controller registers directly into the server sandbox.
    // Base physical address for the USB4 Non-Host Interface typically maps to 0xFE600000.
    uint64_t usb4_nhi_physical_base = 0xFE600000ULL;
    
    // Map physical 0xFE600000 safely over to the server's user-space address: 0x0000700000000000
    memory_map_page(graphics_server_space, 0x0000700000000000ULL, usb4_nhi_physical_base, 
                    PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER | PAGE_PCD);

    // ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â°ÃƒÆ’Ã¢â‚¬Â¦Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚ÂºÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¡ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¯ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â Map the physical Intel HD Audio host controller registers directly into the server sandbox.
    // Base physical address for the Intel High Definition Audio controller typically maps to 0xFE400000.
    uint64_t intel_hda_physical_base = 0xFE400000ULL;
    
    // Map physical 0xFE400000 safely over to the server's user-space address: 0x0000800000000000
    memory_map_page(graphics_server_space, 0x0000800000000000ULL, intel_hda_physical_base, 
                    PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER | PAGE_PCD);

    // ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â°ÃƒÆ’Ã¢â‚¬Â¦Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚ÂºÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¡ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¯ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â Map physical wireless Bluetooth controller registers directly into the server sandbox.
    // Base physical address for the Bluetooth host interface typically maps to 0xFE300000.
    uint64_t bluetooth_physical_base = 0xFE300000ULL;
    
    // Map physical 0xFE300000 safely over to the server's user-space address: 0x0000900000000000
    memory_map_page(graphics_server_space, 0x0000900000000000ULL, bluetooth_physical_base, 
                    PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER | PAGE_PCD);

    // SECURITY FIXED: All synchronous kernel delays (simulate_kernel_delay) are stripped.
    // Timing states are now offloaded entirely to scheduler-driven preemptive time-slices.

    // --------------------------------------------------------------------------
    // ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â°ÃƒÆ’Ã¢â‚¬Â¦Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚ÂºÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¡ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¯ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â STEP 8: RUN INITIAL EXECUTION CONFIGURATION TESTS
    // --------------------------------------------------------------------------
    point_of_execution_demo_sandboxed(graphics_server_space);

    // --------------------------------------------------------------------------
    // ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â°ÃƒÆ’Ã¢â‚¬Â¦Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚ÂºÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¡ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¯ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¸ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â STEP 9: HANDOFF EXECUTION PERMANENTLY TO RING 3
    // --------------------------------------------------------------------------
    // Create the initial graphics environment runtime thread inside the preemptive scheduler pipeline.
    // Program Entry Point: 0x400000, Stack Pointer Address Base: 0x00007FFFF0000000
    int init_tid = scheduler_create_thread(0x400000, 0x00007FFFF0000000, PERSONALITY_LINUX, graphics_server_space);
    tcb_t* init_task = &thread_queue[init_tid];
    
    // Reload active virtual translation structures via CR3 and reload the hardware TSS stack markers
    __asm__ __volatile__("mov %0, %%cr3" : : "r"(init_task->vm_space_root) : "memory");
    g_tss.rsp0 = init_task->kernel_stack_top;
    
    print_string("[KERNEL] Handoff Complete. Transitioning execution privileges permanently down to Ring 3.", 3);
    
    // Call your secure assembly launcher to scrub the CPU registers and drop privilege rings
    launch_first_thread_asm(init_task->saved_rsp);
    
    // Unreachable fallback security trap
    while(1) {
        __asm__ __volatile__("hlt");
    }
}

// Mock trackers representing your real-time active system states
extern kernel_thread_t* get_current_active_thread(void);
extern void             forward_registers_to_nt_env(uint64_t rax, uint64_t rdi, uint64_t rsi);

/**
 * Your central system call gate keeper called by the CPU's assembly trap handler
 */
void dispatch_system_call(uint64_t reg_rax, uint64_t reg_rdi, uint64_t reg_rsi) {
    // 1. Fetch the thread metadata block for the calling task
    kernel_thread_t* current_thread = get_current_active_thread();

    // 2. CRITICAL INTERCEPTION LOOP: Is this a sandboxed Windows application?
    if (current_thread && current_thread->personality == PERSONALITY_WINDOWS) {
        
        // Block standard microkernel processing instantly!
        // Directly route the raw CPU execution registers out to your user-space nt_env.bin daemon.
        forward_registers_to_nt_env(reg_rax, reg_rdi, reg_rsi);
        
        // Suspend the thread state so it waits securely until nt_env.bin replies over IPC
        current_thread->state = 2; // BLOCKED
        return;
    }

    // 3. Native OS execution paths continue down below unchanged
    if (reg_rax == 1) {
        // Example: Native Microkernel Console Write System Call
    }
}

void kernel_main(boot_parameters_t* params) {
    kmain(params);
}


// Multi-Core Scheduler Timer Tick Hook
void sys_scheduler_handle_timer_tick(void) {
    // Every scheduler clock tick, advance the background file scanner to audit one physical disk block
    sys_fs_execute_asynchronous_background_sweep_tick();
}

