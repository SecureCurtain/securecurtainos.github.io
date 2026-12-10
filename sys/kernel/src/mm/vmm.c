/* SecureCurtain OS - 4-Level PML4 Virtual Memory Manager (VMM)
 * Author: Jared Busby (jb7572)
 * Architecture: x86_64 Long Mode (48-bit Canonical Addressing)
 */

#include "vmm.h"
#include "pmm.h"
#include "kernel.h"

#define PAGE_TABLE_ENTRIES 512
#define PML4_INDEX(addr) (((addr) >> 39) & 0x1FF)
#define PDPT_INDEX(addr) (((addr) >> 30) & 0x1FF)
#define PD_INDEX(addr)   (((addr) >> 21) & 0x1FF)
#define PT_INDEX(addr)   (((addr) >> 12) & 0x1FF)

static uint64_t *kernel_pml4 = NULL;

static inline uint64_t read_cr2(void) {
    uint64_t cr2;
    __asm__ volatile ("mov %%cr2, %0" : "=r"(cr2));
    return cr2;
}

static inline uint64_t read_cr3(void) {
    uint64_t cr3;
    __asm__ volatile ("mov %%cr3, %0" : "=r"(cr3));
    return cr3;
}

static inline void write_cr3(uint64_t cr3) {
    __asm__ volatile ("mov %0, %%cr3" : : "r"(cr3) : "memory");
}

void vmm_init(void) {
    serial_puts("[VMM] Initializing 4-Level Paging Subsystem...\n");

    // Allocate kernel PML4 root table
    uintptr_t pml4_phys = pmm_alloc_frame();
    kernel_pml4 = (uint64_t *)(KERNEL_VIRTUAL_BASE + pml4_phys);

    for (size_t i = 0; i < PAGE_TABLE_ENTRIES; i++) {
        kernel_pml4[i] = 0;
    }

    // Identity-map lower 16MB for BIOS/hardware compatibility
    for (uintptr_t addr = 0; addr < (16 * 1024 * 1024); addr += PAGE_SIZE) {
        vmm_map_page(addr, addr, VMM_PAGE_PRESENT | VMM_PAGE_WRITABLE);
    }

    // Higher-half map 128MB kernel space starting at 0xFFFFFFFF80000000
    for (uintptr_t addr = 0; addr < (128 * 1024 * 1024); addr += PAGE_SIZE) {
        vmm_map_page(KERNEL_VIRTUAL_BASE + addr, addr, VMM_PAGE_PRESENT | VMM_PAGE_WRITABLE);
    }

    // Switch to new Kernel PML4
    write_cr3(pml4_phys);
    serial_puts("[VMM] Kernel PML4 activated. Virtual memory initialized.\n");
}

int vmm_map_page(uintptr_t virt_addr, uintptr_t phys_addr, uint64_t flags) {
    if (!kernel_pml4) return -1;

    size_t pml4_i = PML4_INDEX(virt_addr);
    size_t pdpt_i = PDPT_INDEX(virt_addr);
    size_t pd_i   = PD_INDEX(virt_addr);
    size_t pt_i   = PT_INDEX(virt_addr);

    // 1. PML4 -> PDPT
    if (!(kernel_pml4[pml4_i] & VMM_PAGE_PRESENT)) {
        uintptr_t new_pdpt = pmm_alloc_frame();
        kernel_pml4[pml4_i] = new_pdpt | VMM_PAGE_PRESENT | VMM_PAGE_WRITABLE;
        uint64_t *pdpt_ptr = (uint64_t *)(KERNEL_VIRTUAL_BASE + new_pdpt);
        for (int i = 0; i < PAGE_TABLE_ENTRIES; i++) pdpt_ptr[i] = 0;
    }

    uint64_t *pdpt = (uint64_t *)(KERNEL_VIRTUAL_BASE + (kernel_pml4[pml4_i] & ~0xFFFULL));

    // 2. PDPT -> PD
    if (!(pdpt[pdpt_i] & VMM_PAGE_PRESENT)) {
        uintptr_t new_pd = pmm_alloc_frame();
        pdpt[pdpt_i] = new_pd | VMM_PAGE_PRESENT | VMM_PAGE_WRITABLE;
        uint64_t *pd_ptr = (uint64_t *)(KERNEL_VIRTUAL_BASE + new_pd);
        for (int i = 0; i < PAGE_TABLE_ENTRIES; i++) pd_ptr[i] = 0;
    }

    uint64_t *pd = (uint64_t *)(KERNEL_VIRTUAL_BASE + (pdpt[pdpt_i] & ~0xFFFULL));

    // 3. PD -> PT
    if (!(pd[pd_i] & VMM_PAGE_PRESENT)) {
        uintptr_t new_pt = pmm_alloc_frame();
        pd[pd_i] = new_pt | VMM_PAGE_PRESENT | VMM_PAGE_WRITABLE;
        uint64_t *pt_ptr = (uint64_t *)(KERNEL_VIRTUAL_BASE + new_pt);
        for (int i = 0; i < PAGE_TABLE_ENTRIES; i++) pt_ptr[i] = 0;
    }

    uint64_t *pt = (uint64_t *)(KERNEL_VIRTUAL_BASE + (pd[pd_i] & ~0xFFFULL));

    // 4. Map PT entry to Physical Address
    pt[pt_i] = (phys_addr & ~0xFFFULL) | (flags & 0xFFFULL) | VMM_PAGE_PRESENT;

    vmm_invlpg(virt_addr);
    return 0;
}

void vmm_unmap_page(uintptr_t virt_addr) {
    if (!kernel_pml4) return;

    size_t pml4_i = PML4_INDEX(virt_addr);
    size_t pdpt_i = PDPT_INDEX(virt_addr);
    size_t pd_i   = PD_INDEX(virt_addr);
    size_t pt_i   = PT_INDEX(virt_addr);

    if (!(kernel_pml4[pml4_i] & VMM_PAGE_PRESENT)) return;
    uint64_t *pdpt = (uint64_t *)(KERNEL_VIRTUAL_BASE + (kernel_pml4[pml4_i] & ~0xFFFULL));

    if (!(pdpt[pdpt_i] & VMM_PAGE_PRESENT)) return;
    uint64_t *pd = (uint64_t *)(KERNEL_VIRTUAL_BASE + (pdpt[pdpt_i] & ~0xFFFULL));

    if (!(pd[pd_i] & VMM_PAGE_PRESENT)) return;
    uint64_t *pt = (uint64_t *)(KERNEL_VIRTUAL_BASE + (pd[pd_i] & ~0xFFFULL));

    pt[pt_i] = 0;
    vmm_invlpg(virt_addr);
}

uintptr_t vmm_virt_to_phys(uintptr_t virt_addr) {
    if (!kernel_pml4) return 0;

    size_t pml4_i = PML4_INDEX(virt_addr);
    size_t pdpt_i = PDPT_INDEX(virt_addr);
    size_t pd_i   = PD_INDEX(virt_addr);
    size_t pt_i   = PT_INDEX(virt_addr);

    if (!(kernel_pml4[pml4_i] & VMM_PAGE_PRESENT)) return 0;
    uint64_t *pdpt = (uint64_t *)(KERNEL_VIRTUAL_BASE + (kernel_pml4[pml4_i] & ~0xFFFULL));

    if (!(pdpt[pdpt_i] & VMM_PAGE_PRESENT)) return 0;
    uint64_t *pd = (uint64_t *)(KERNEL_VIRTUAL_BASE + (pdpt[pdpt_i] & ~0xFFFULL));

    if (!(pd[pd_i] & VMM_PAGE_PRESENT)) return 0;
    uint64_t *pt = (uint64_t *)(KERNEL_VIRTUAL_BASE + (pd[pd_i] & ~0xFFFULL));

    if (!(pt[pt_i] & VMM_PAGE_PRESENT)) return 0;
    return (pt[pt_i] & ~0xFFFULL) | (virt_addr & 0xFFF);
}

void page_fault_handler(uint64_t fault_addr, uint64_t error_code) {
    uint64_t cr2 = read_cr2();
    serial_puts("\n[!] EXCEPTION 14: PAGE FAULT (#PF)\n");
    if (error_code & 1) serial_puts("  Cause: Page-protection violation\n");
    else serial_puts("  Cause: Non-present page\n");

    if (error_code & 2) serial_puts("  Operation: Write\n");
    else serial_puts("  Operation: Read\n");

    if (error_code & 4) serial_puts("  Privilege: User-mode\n");
    else serial_puts("  Privilege: Kernel-mode (Ring 0)\n");

    kernel_panic("Unrecoverable Page Fault");
}

