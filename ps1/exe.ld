/* SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors */
/* SPDX-License-Identifier: GPL-3.0-or-later */

/* The PS1's program in its 2 MiB of RAM (docs/PS1.md): from 0x80010000, past the BIOS's memory,
   the code, its constants, its data and its zeroed data, which ps1/start.S clears; the heap from
   the end of that up to the stack's 64 KiB at the top of the RAM. tools/ps1-exe.py makes the
   PS-X EXE of what loads. The program's objects come with -G0; newlib puts its _impure_ptr in .sdata
   on MIPS all the same, reached from $gp, which ps1/start.S sets to _gp: .sdata and .sbss sit
   together, within the 64 KiB a 16-bit offset from it reaches. */

OUTPUT_ARCH(mips)
ENTRY(_start)

__stack_top = 0x801FFFF0;
__stack_bottom = 0x801F0000;

MEMORY {
    RAM (rwx) : ORIGIN = 0x80010000, LENGTH = 0x801F0000 - 0x80010000
}

SECTIONS {
    .text : {
        KEEP(*(.text.start))
        *(.text .text.*)
    } > RAM
    .rodata : {
        *(.rodata .rodata.* .rodata1)
    } > RAM
    .data : {
        *(.data .data.*)
    } > RAM
    .sdata : {
        _gp = . + 0x7FF0;
        *(.sdata .sdata.*)
        . = ALIGN(4);
    } > RAM
    .bss (NOLOAD) : {
        __bss_start = .;
        *(.sbss .sbss.* .scommon)
        *(.bss .bss.* COMMON)
        . = ALIGN(4);
        __bss_end = .;
    } > RAM
    . = ALIGN(8);
    end = .;
    __heap_start = .;

    /DISCARD/ : {
        *(.reginfo .MIPS.abiflags .MIPS.options .pdr .comment .gnu.attributes .note.*)
    }
}
