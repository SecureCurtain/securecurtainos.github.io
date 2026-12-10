section .text
bits 64

; Export our cleaned-up hardware entry stubs
global irq0_timer_stub
global irq1_keyboard_stub
global irq12_mouse_stub

extern core_hardware_interrupt_handler
extern scheduler_context_switch

; --- IRQ 0: Preemptive Hardware Timer Interrupt Stub ---
align 16
irq0_timer_stub:
    ; 1. Save general-purpose registers onto the active kernel stack frame
    push rbp
    push rdi
    push rsi
    push rdx
    push rcx
    push rbx
    push rax
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15

    ; 2. Call the scheduling manager, passing the current stack pointer as an argument
    mov rdi, rsp                ; RDI = Pointer to our saved cpu_state_t register frame
    call scheduler_context_switch
    
    ; 3. Use the return value (RAX) to point the CPU stack pointer to the NEW thread's frame
    mov rsp, rax                ; RSP is now safely reloaded with the new thread's stack context

    ; 4. Restore the new thread's registers
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rax
    pop rbx
    pop rcx
    pop rdx
    pop rsi
    pop rdi
    pop rbp

    ; 5. Send End-Of-Interrupt to the hardware master PIC controller chip
    push rax
    mov al, 0x20
    out 0x20, al
    pop rax

    iretq

; ------------------------------------------------------------------------------
; ðŸ›¡ï¸ CENTRALIZED INTERRUPT WRAPPER MECHANISM
; ------------------------------------------------------------------------------
; Instead of repeating code, each individual stub pushes its unique vector identification
; number and then branches to this unified macro engine.
; ------------------------------------------------------------------------------
%macro INTERRUPT_COMMON_GATE 0
    ; At this point, the CPU has triggered an explicit hardware swapgs (via IST mapping)
    ; or is safely running on our isolated Ring 0 TSS Interrupt Stack.
    
    ; 1. Preserve full application context 
    push rbp
    push rdi
    push rsi
    push rdx
    push rcx
    push rbx
    push rax
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15

    ; 2. Route arguments cleanly to our C handler
    ; The individual stub pushed the vector index, which is currently located 
    ; at [rsp + 120] (15 pushed registers * 8 bytes = 120 bytes)
    mov rdi, [rsp + 120]        ; Argument 1 (RDI) = IRQ Vector ID Number
    mov rsi, rsp                ; Argument 2 (RSI) = Pointer to saved cpu_state_t struct
    
    call core_hardware_interrupt_handler

    ; 3. Restore application context
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rax
    pop rbx
    pop rcx
    pop rdx
    pop rsi
    pop rdi
    pop rbp

    ; 4. Clear the temporary IRQ Vector identification number from the stack frame
    add rsp, 8

    ; 5. Sanitize execution registers to avoid information leaks
    xor rax, rax
    xor rbx, rbx
    xor rcx, rcx
    xor rdx, rdx

    ; Hardware automatically re-enables interrupts by restoring the RFLAGS register 
    ; stored inside the interrupt frame, and handles privilege switches back to Ring 3.
    iretq
%endmacro

; ------------------------------------------------------------------------------
; ðŸ“¡ CONCRETE HARDWARE DEVICE ENTRY ROUTE VECTORS
; ------------------------------------------------------------------------------

; --- IRQ 1: Physical Keyboard Interception Stub ---
align 16
irq1_keyboard_stub:
    push qword 1                ; Push IRQ identity number onto stack
    INTERRUPT_COMMON_GATE       ; Expand our hardened security macro inline

; --- IRQ 12: Physical Mouse Interception Stub ---
align 16
irq12_mouse_stub:
    push qword 12               ; Push IRQ identity number onto stack
    INTERRUPT_COMMON_GATE       ; Expand our hardened security macro inline

