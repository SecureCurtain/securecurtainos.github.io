OUTPUT_FORMAT("elf64-x86-64")
OUTPUT_ARCH(i386:x86-64)
ENTRY(_start)

KERNEL_VIRTUAL_BASE  = 0xFFFFFFFF80000000;
KERNEL_PHYSICAL_BASE = 0x00100000;

PHDRS
{
    boot PT_LOAD FLAGS(7);
    note PT_NOTE FLAGS(4);
    text PT_LOAD FLAGS(5);
    data PT_LOAD FLAGS(6);
}

SECTIONS
{
    . = KERNEL_PHYSICAL_BASE;

    .boot ALIGN(4K) :
    {
        KEEP(*(.multiboot_header))
        *(.boot)
        *boot.asm.o(.rodata .rodata.*)
        *boot.asm.o(.bss .bss.* COMMON)
    } :boot

    .note.pvh :
    {
        KEEP(*(.note.pvh))
    } :boot :note

    . += KERNEL_VIRTUAL_BASE;

    .text ALIGN(4K) : AT(ADDR(.text) - KERNEL_VIRTUAL_BASE)
    {
        _text_start = .;
        *(.text .text.*)
        _text_end = .;
    } :text

    .rodata ALIGN(4K) : AT(ADDR(.rodata) - KERNEL_VIRTUAL_BASE)
    {
        _rodata_start = .;
        *(.rodata .rodata.*)
        _rodata_end = .;
    } :text

    .data ALIGN(4K) : AT(ADDR(.data) - KERNEL_VIRTUAL_BASE)
    {
        _data_start = .;
        *(.data .data.*)
        _data_end = .;
    } :data

    .bss ALIGN(4K) : AT(ADDR(.bss) - KERNEL_VIRTUAL_BASE)
    {
        _bss_start = .;
        *(COMMON)
        *(.bss .bss.*)
        _bss_end = .;
    } :data

    _kernel_end = .;

    /DISCARD/ :
    {
        *(.comment)
        *(.eh_frame)
    }
}