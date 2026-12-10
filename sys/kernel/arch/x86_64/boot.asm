; SecureCurtain OS - 64-bit Multiboot2 Kernel Entry & Long Mode Setup
; Author: Jared Busby (jb7572)
; Target Architecture: x86_64 (Higher-Half Virtual Address: 0xFFFFFFFF80000000)

section .multiboot_header
align 8
multiboot_header_start:
    dd 0xE85250D6                ; Multiboot2 magic number
    dd 0                         ; Architecture 0 (protected mode i386)
    dd multiboot_header_end - multiboot_header_start ; Header length
    ; Checksum: -(magic + architecture + length)
    dd -(0xE85250D6 + 0 + (multiboot_header_end - multiboot_header_start))

    ; Optional Framebuffer Request Tag
    align 8
    dw 5                         ; Type 5: Framebuffer tag
    dw 0                         ; Flags
    dd 20                        ; Size
    dd 1920                      ; Preferred Width
    dd 1080                      ; Preferred Height
    dd 32                        ; Preferred Depth (bpp)

    ; End Tag
    align 8
    dw 0                         ; Type 0: End
    dw 0                         ; Flags
    dd 8                         ; Size
multiboot_header_end:

; -----------------------------------------------------------------------------
; 32-bit Protected Mode Bootstrap
; -----------------------------------------------------------------------------
section .boot
bits 32
global _start
extern kmain

_start:
    cli                          ; Disable interrupts
    cld

    ; Save Multiboot2 arguments passed in EAX (magic) and EBX (info structure)
    mov [mb2_magic], eax
    mov [mb2_info], ebx

    ; Set up initial temporary 32-bit stack
    mov esp, initial_stack_top

    ; 1. Verify CPUID support
    call check_cpuid
    ; 2. Verify 64-bit Long Mode support
    call check_long_mode
    ; 3. Setup early 4-level paging tables (Identity & Higher-Half)
    call setup_page_tables
    ; 4. Enable PAE, Long Mode, and Paging
    call enable_paging

    ; 5. Load 64-bit Global Descriptor Table
    lgdt [gdt64_ptr]

    ; 6. Far jump into 64-bit code segment
    jmp 0x08:long_mode_entry

; --- CPUID Verification ---
check_cpuid:
    pushfd
    pop eax
    mov ecx, eax
    xor eax, 1 << 21             ; Flip ID bit in EFLAGS
    push eax
    popfd
    pushfd
    pop eax
    push ecx
    popfd
    xor eax, ecx
    jz .no_cpuid
    ret
.no_cpuid:
    mov al, "1"
    jmp error_hang

; --- Long Mode CPUID Check ---
check_long_mode:
    mov eax, 0x80000000
    cpuid
    cmp eax, 0x80000001
    jb .no_long_mode
    mov eax, 0x80000001
    cpuid
    test edx, 1 << 29            ; LM bit in EDX
    jz .no_long_mode
    ret
.no_long_mode:
    mov al, "2"
    jmp error_hang

; --- Early Paging Setup ---
setup_page_tables:
    ; Point PML4[0] (identity) and PML4[511] (higher-half) to PDPT
    mov eax, pdpt_table
    or eax, 0x03                 ; Present + Writable
    mov [pml4_table], eax
    mov [pml4_table + 511 * 8], eax

    ; Point PDPT[0] (identity) and PDPT[510] (higher-half -2GB) to Page Directory
    mov eax, pd_table
    or eax, 0x03                 ; Present + Writable
    mov [pdpt_table], eax
    mov [pdpt_table + 510 * 8], eax

    ; Map first 1GB with 2MB huge pages (512 entries * 2MB = 1GB)
    mov ecx, 0
.map_pd:
    mov eax, 0x200000            ; 2MB
    mul ecx
    or eax, 0x83                 ; Present + Writable + Huge Page (bit 7)
    mov [pd_table + ecx * 8], eax
    inc ecx
    cmp ecx, 512
    jne .map_pd
    ret

; --- Enable Long Mode & Paging ---
enable_paging:
    ; Load PML4 address into CR3
    mov eax, pml4_table
    mov cr3, eax

    ; Enable Physical Address Extension (PAE) in CR4
    mov eax, cr4
    or eax, 1 << 5
    mov cr4, eax

    ; Enable Long Mode (LME) in EFER MSR (0xC0000080)
    mov ecx, 0xC0000080
    rdmsr
    or eax, 1 << 8
    wrmsr

    ; Enable Paging (PG) and Protected Mode (PE) in CR0
    mov eax, cr0
    or eax, (1 << 31) | (1 << 0)
    mov cr0, eax
    ret

error_hang:
    ; Write error code to VGA text buffer
    mov dword [0xb8000], 0x4f524f45 ; "ER" red on white
    mov byte [0xb8004], al
.hang:
    hlt
    jmp .hang

; -----------------------------------------------------------------------------
; 64-bit Long Mode Transition
; -----------------------------------------------------------------------------
section .text
bits 64
long_mode_entry:
    ; Reload data segments with 64-bit data selector (0x10)
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax

    ; Setup higher-half stack
    mov rsp, stack_top

    ; Pass Multiboot2 parameters in RDI and RSI (System V AMD64 ABI)
    mov edi, [mb2_magic]
    mov esi, [mb2_info]

    ; Call main kernel entry
    call kmain

.infinite_halt:
    cli
    hlt
    jmp .infinite_halt

; -----------------------------------------------------------------------------
; BSS / Page Tables & Stacks
; -----------------------------------------------------------------------------
section .bss
align 4096
pml4_table:
    resb 4096
pdpt_table:
    resb 4096
pd_table:
    resb 4096

align 16
initial_stack_bottom:
    resb 16384                   ; 16 KB early boot stack
initial_stack_top:

stack_bottom:
    resb 65536                   ; 64 KB main kernel stack
stack_top:

mb2_magic:
    resd 1
mb2_info:
    resd 1

; -----------------------------------------------------------------------------
; 64-bit Global Descriptor Table
; -----------------------------------------------------------------------------
section .rodata
align 8
gdt64:
    dq 0                         ; Null descriptor
.code: equ $ - gdt64
    dq (1<<43) | (1<<44) | (1<<47) | (1<<53) ; 64-bit Kernel Code: Present, Ring 0, Executable, Long Mode
.data: equ $ - gdt64
    dq (1<<44) | (1<<47) | (1<<41)           ; 64-bit Kernel Data: Present, Ring 0, Writable
gdt64_ptr:
    dw $ - gdt64 - 1
    dq gdt64

