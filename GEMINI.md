# SecureCurtainOS Master Engineering & Auditing Ruleset

## 1. Non-Destructive & Targeted Edits Only
- **NEVER rewrite entire files.** Output targeted line-number diffs or isolated function patches only.
- **Automated Backups:** Before applying any edit to disk, always create a `.bak` copy of the target file (e.g., `kernel.c.bak`).
- **Verify Existing Files First:** Audit existing files in the repository before proposing new files, headers, or functions.

## 2. Language & Bare-Metal Environment Lock
- **Strict Language Lock:** Use **C** and **x86_64 Assembly** only. Do not introduce C++, Rust, Python, or external dependencies unless explicitly requested.
- **Freestanding Environment:** Assume `-ffreestanding -nostdlib`. Never include standard hosted headers (`<stdio.h>`, `<stdlib.h>`, `<string.h>`, `<unistd.h>`, etc.)—use only freestanding headers (`<stdint.h>`, `<stddef.h>`, `<stdbool.h>`) or project-local headers.

## 3. Low-Level Hardware, ABI & Memory Safety
- **System V AMD64 ABI Compliance:** Verify register preservation (`rbx`, `rbp`, `r12`–`r15`), argument passing (`rdi`, `rsi`, `rdx`, `rcx`, `r8`, `r9`), and **16-byte stack alignment** prior to every `call` instruction.
- **MMIO & Hardware Access:** Ensure all memory-mapped I/O pointers, hardware registers, and ISR-shared flags use `volatile`.
- **Struct Layout:** Verify `__attribute__((packed))` on all hardware tables (GDT, IDT, TSS, page tables, Multiboot2 headers, ACPI/PCI structures) and verify exact byte offsets.
- **Assembly Clobbers:** Audit all inline `asm volatile` blocks for accurate input/output operands, clobber lists, and `"memory"` barriers.

## 4. Build, Bundling & Syntax Verification
- **Syntax & Toolchain Check:** Verify clean compilation/assembly without warnings (`-Wall -Wextra -Werror`) and valid linker script (`linker.ld`) memory sections.
- **Build & Hydrator Integrity:** Cross-check `Makefile`, build scripts, and `hydrator.sh` to ensure every source and object file is included and nothing is omitted during bundling.
