# SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The PS1's start (docs/PS1.md): what the BIOS jumps to once it has loaded the PS-X EXE. The EXE
# holds no zeroed data, so this clears it, sets the stack ps1/exe.ld puts at the top of the RAM and
# $gp, which newlib's small data is reached from, and calls main, whose value goes to _exit. Then the BIOS's A0h calls the frontend makes, each a
# jump to 0xA0 with its number in $t1, returning to the caller's $ra.

    .set noreorder
    .section .text.start, "ax", @progbits
    .globl _start
    .type _start, @function
_start:
    la      $t0, __bss_start
    la      $t1, __bss_end
1:
    beq     $t0, $t1, 2f
    nop
    sw      $zero, 0($t0)
    b       1b
    addiu   $t0, $t0, 4
2:
    la      $gp, _gp
    la      $sp, __stack_top
    jal     main
    nop
    jal     _exit
    move    $a0, $v0
3:
    b       3b
    nop
    .size _start, . - _start

    .text
# A(3Ch) putchar: the character in $a0 to the BIOS's TTY
    .globl Ps1BiosPutchar
    .type Ps1BiosPutchar, @function
Ps1BiosPutchar:
    li      $t2, 0xA0
    jr      $t2
    li      $t1, 0x3C
    .size Ps1BiosPutchar, . - Ps1BiosPutchar

# A(06h) exit: the program ends with the code in $a0, where the BIOS has somewhere to go
    .globl Ps1BiosExit
    .type Ps1BiosExit, @function
Ps1BiosExit:
    li      $t2, 0xA0
    jr      $t2
    li      $t1, 0x06
    .size Ps1BiosExit, . - Ps1BiosExit
