# SPDX-FileCopyrightText: Copyright (c) 2020 Jakub Czekanski
# SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
# SPDX-License-Identifier: MIT
#
# The instructions ps1-tests' cpu/cop asks about (its main.cpp's inline asm), each a function of
# the suite's name for it that C calls (ps1/ps1tests/cpu_cop.c): the instruction, then the return,
# so an exception's handler comes back to the jr. A store's address is the caller's, in $a0.

    .set noreorder
    .set noat
    .text

    .macro asked name
    .globl \name
    .type \name, @function
\name:
    .endm

    .macro back name
    jr      $ra
    nop
    .size \name, . - \name
    .endm

# uint32_t cop0_valid(void)
    asked cop0_valid
    mfc0    $v0, $15
    back cop0_valid

# void cop0_invalid(void): cop0 0x1f
    asked cop0_invalid
    .word   ((16 << 26) | (0x1f << 21))
    back cop0_invalid

# void swc0(uint32_t address)
    asked swc0
    swc0    $1, 0($a0)
    back swc0

# void cop1_valid(void): cop1 000000
    asked cop1_valid
    .word   (17 << 26)
    back cop1_valid

# uint32_t cop2_valid(void)
    asked cop2_valid
    mfc2    $v0, $1
    back cop2_valid

# void cop2_invalid(void): cop2 0x1f
    asked cop2_invalid
    .word   ((18 << 26) | (0x1f << 21))
    back cop2_invalid

# void swc2(uint32_t address)
    asked swc2
    swc2    $1, 0($a0)
    back swc2

# void cop3_valid(void): cop3 000000
    asked cop3_valid
    .word   (19 << 26)
    back cop3_valid

# void swc3(uint32_t address)
    asked swc3
    swc3    $1, 0($a0)
    back swc3
