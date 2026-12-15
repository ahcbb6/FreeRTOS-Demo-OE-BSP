/* SPDX-License-Identifier: MIT */
ENTRY(_start)

MEMORY
{
    RAM (rwx) : ORIGIN = 0x00100000, LENGTH = 127M
}

SECTIONS
{
    .multiboot : { KEEP(*(.multiboot)) } > RAM
    .text : { *(.text.boot) *(.text .text.*) } > RAM
    .rodata : { *(.rodata .rodata.*) } > RAM
    .data : { *(.data .data.*) } > RAM
    .bss (NOLOAD) : ALIGN(32)
    {
        __bss_start = .;
        *(.bss .bss.*) *(COMMON)
        . = ALIGN(4);
        __bss_end = .;
    } > RAM
    .stack (NOLOAD) : ALIGN(32)
    {
        . += 16384;
        __stack_top = .;
    } > RAM
    /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}
