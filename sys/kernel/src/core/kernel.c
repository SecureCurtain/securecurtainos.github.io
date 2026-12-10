/* SecureCurtain OS - 64-bit Microkernel Core Entry
 * Author: Jared Busby (jb7572)
 * Target: x86_64 Long Mode (0xFFFFFFFF80000000)
 */

#include "kernel.h"
#include "multiboot2.h"
#include "drivers.h"
#include "pmm.h"
#include "vmm.h"
#include "heap.h"
#include "idt.h"
#include "sched.h"
#include "vfs.h"
#include "initrd.h"
#include "gdt.h"
#include "process.h"

extern void tss_init(uint64_t kernel_stack_top);
extern void apic_init(void);
extern void syscall_init(void);

/* COM1 0x3F8 Serial Port Implementation for QEMU & Real Hardware Terminal */
#define COM1_PORT 0x3F8

void serial_init(void) {
    outb(COM1_PORT + 1, 0x00);    // Disable all interrupts
    outb(COM1_PORT + 3, 0x80);    // Enable DLAB (set baud rate divisor)
    outb(COM1_PORT + 0, 0x01);    // Set divisor to 1 (115200 baud)
    outb(COM1_PORT + 1, 0x00);    // High byte
    outb(COM1_PORT + 3, 0x03);    // 8 bits, no parity, one stop bit (8N1)
    outb(COM1_PORT + 2, 0xC7);    // Enable FIFO, clear them, with 14-byte threshold
    outb(COM1_PORT + 4, 0x0B);    // IRQs enabled, RTS/DSR set
}

static int is_transmit_empty(void) {
    return inb(COM1_PORT + 5) & 0x20;
}

void serial_putc(char c) {
    while (is_transmit_empty() == 0);
    outb(COM1_PORT, c);
}

void serial_puts(const char *str) {
    if (!str) return;
    for (size_t i = 0; str[i] != '\0'; i++) {
        if (str[i] == '\n') {
            serial_putc('\r');
        }
        serial_putc(str[i]);
    }
}

/* VGA Text Mode Console (0xB8000) */
static volatile uint16_t *vga_buffer = (volatile uint16_t*)(KERNEL_VIRTUAL_BASE + 0xB8000);
static size_t vga_row = 0;
static size_t vga_col = 0;

static inline uint16_t vga_entry(unsigned char ch, uint8_t color) {
    return (uint16_t)ch | ((uint16_t)color << 8);
}

void vga_clear(void) {
    for (size_t y = 0; y < 25; y++) {
        for (size_t x = 0; x < 80; x++) {
            vga_buffer[y * 80 + x] = vga_entry(' ', 0x07);
        }
    }
    vga_row = 0;
    vga_col = 0;
}

void vga_puts(const char *data) {
    if (!data) return;
    for (size_t i = 0; data[i] != '\0'; i++) {
        char c = data[i];
        if (c == '\n') {
            vga_col = 0;
            if (++vga_row == 25) vga_row = 0;
        } else {
            vga_buffer[vga_row * 80 + vga_col] = vga_entry(c, 0x0A); // Bright Green
            if (++vga_col == 80) {
                vga_col = 0;
                if (++vga_row == 25) vga_row = 0;
            }
        }
    }
}

void kprintf(const char *fmt, ...) {
    /* Direct dual output to Serial COM1 & VGA Console */
    serial_puts(fmt);
    vga_puts(fmt);
}

void kernel_panic(const char *reason) {
    kprintf("\n[!!!] KERNEL PANIC: ");
    kprintf(reason);
    kprintf("\nSystem halted.\n");
    while (1) {
        __asm__ volatile ("cli; hlt");
    }
}

/* Stored Multiboot2 Memory Map tag for dynamic PMM initialization */
static struct multiboot_tag_mmap *boot_mmap_tag = NULL;
static struct multiboot_tag_module *boot_module_tag = NULL;

/* Parse Multiboot2 Tags */
static void parse_multiboot2(uint32_t magic, void *mb2_info) {
    kprintf("[*] Validating Multiboot2 bootstrap parameters...\n");
    if (magic != MULTIBOOT2_BOOTLOADER_MAGIC && magic != 0xE85250D6) {
        kprintf("[-] Warning: Unexpected Multiboot2 magic: 0x%x\n", magic);
    } else {
        kprintf("[+] Multiboot2 magic verified: 0x%x\n", magic);
    }

    if (!mb2_info) return;

    struct multiboot_tag *tag = (struct multiboot_tag *)((uint8_t *)mb2_info + 8);
    while (tag->type != MULTIBOOT2_TAG_TYPE_END) {
        switch (tag->type) {
            case MULTIBOOT2_TAG_TYPE_CMDLINE:
                kprintf("[+] Boot Command Line detected.\n");
                break;
            case MULTIBOOT2_TAG_TYPE_BOOT_LOADER_NAME:
                kprintf("[+] Bootloader Name parsed.\n");
                break;
            case MULTIBOOT2_TAG_TYPE_MMAP:
                kprintf("[+] Multiboot2 Physical Memory Map loaded.\n");
                boot_mmap_tag = (struct multiboot_tag_mmap *)tag;
                break;
            case MULTIBOOT2_TAG_TYPE_MODULE:
                kprintf("[+] Multiboot2 Initramfs Module detected.\n");
                boot_module_tag = (struct multiboot_tag_module *)tag;
                break;
            case MULTIBOOT2_TAG_TYPE_FRAMEBUFFER:
                kprintf("[+] GOP Linear Framebuffer metadata acquired.\n");
                break;
            default:
                break;
        }
        tag = (struct multiboot_tag *)((uint8_t *)tag + ((tag->size + 7) & ~7));
    }
}

/* Master 64-bit Kernel Main Entry */
void kmain(uint32_t magic, void *mb2_info) {
    serial_init();
    vga_clear();

    kprintf("======================================================================\n");
    kprintf("  SECURECURTAIN OS - RING 0 NATIVE 64-BIT MICROKERNEL (v%s)\n", KERNEL_VERSION);
    kprintf("  Author: Jared Busby (jb7572) | Arch: x86_64 Long Mode\n");
    kprintf("======================================================================\n");

    /* Step 1: Parse Bootloader Information */
    parse_multiboot2(magic, mb2_info);

    /* Step 2: Initialize Core Memory Management (PMM, VMM, Heap) */
    kprintf("[*] Initializing Physical Memory Manager (Dynamic PMM Sizing)...\n");
    pmm_init((uint64_t)boot_mmap_tag, boot_mmap_tag ? boot_mmap_tag->size : 0);

    kprintf("[*] Initializing 4-Level Virtual Memory Manager (VMM PML4)...\n");
    vmm_init();

    kprintf("[*] Initializing Dynamic Kernel Heap & Slab Allocator...\n");
    heap_init();

    /* Step 3: Initialize CPU Interrupts, Stacks, APIC, and Syscalls */
    kprintf("[*] Initializing 64-bit IDT & Exception Handling...\n");
    idt_init();

    kprintf("[*] Configuring TSS Ring 0 Stack & IST...\n");
    tss_init(KERNEL_VIRTUAL_BASE + 0x100000);

    kprintf("[*] Initializing 64-bit GDT (Kernel & Ring 3 User Segments)...\n");
    gdt_init();

    kprintf("[*] Initializing Local APIC & Hardware Timers...\n");
    apic_init();

    kprintf("[*] Initializing Fast Syscall (LSTAR) Extensions...\n");
    syscall_init();

    /* Step 4: Initialize Hardware Bus & Peripherals */
    kprintf("[*] Enumerating PCIe / PCI buses...\n");
    pci_scan_bus();

    kprintf("[*] Initializing High-Performance Storage Subsystems...\n");
    nvme_init();
    ahci_init();

    kprintf("[*] Initializing USB 3.0 xHCI & PS/2 Controllers...\n");
    xhci_init();
    ps2_init();

    kprintf("[*] Initializing Network Interfaces (Intel e1000 + LDS Bridge)...\n");
    e1000_init();

    kprintf("[*] Initializing Hardware Security & TPM 2.0 Attestation...\n");
    tpm2_init();

    kprintf("[*] Bringing up Application Processors (SMP Multi-Core)...\n");
    smp_init();

    /* Step 5: Initialize Preemptive Multitasking & Kernel Threads */
    kprintf("[*] Initializing Preemptive Round-Robin Multitasking & Context Switcher...\n");
    sched_init();

    /* Step 6: Initialize Virtual File System & Boot Ramdisk */
    kprintf("[*] Initializing Virtual File System (VFS Namespace)...\n");
    vfs_init();

    if (boot_module_tag) {
        uintptr_t initrd_virt = KERNEL_VIRTUAL_BASE + boot_module_tag->mod_start;
        size_t initrd_len = (size_t)(boot_module_tag->mod_end - boot_module_tag->mod_start);
        struct vfs_node *initrd_node = initrd_init(initrd_virt, initrd_len);
        if (initrd_node) {
            vfs_mount("/initrd", initrd_node);
        }
    }

    /* Step 7: Initialize Process Manager & Dual-Persona Ring 3 Subsystem */
    kprintf("[*] Initializing Process Manager & Dual-Persona Ring 3 Subsystem...\n");
    process_init();

    /* Check for init executable payload in boot ramdisk (ELF or Windows PE) */
    struct vfs_node *init_node = vfs_open("/initrd/init.elf", 0);
    if (!init_node) {
        init_node = vfs_open("/initrd/init.exe", 0);
    }
    if (init_node) {
        kprintf("[*] Found boot init payload: %s, launching Ring 3 task...\n", init_node->name);
        process_spawn(init_node->name, PERSONALITY_NATIVE);
    }

    /* Spawn background kernel heartbeat thread */
    sched_create_task("heartbeat", (task_entry_t)pci_scan_bus, 5);

    kprintf("\n[✓] SecureCurtain OS Microkernel Core is 100%% Operational.\n");
    kprintf("[✓] Preemptive Multitasking armed. Ready for userland payloads.\n\n");

    /* Enable Interrupts and Enter Scheduler Dispatch Loop */
    __asm__ volatile ("sti");

    while (1) {
        sched_yield();
        __asm__ volatile ("hlt");
    }
}

