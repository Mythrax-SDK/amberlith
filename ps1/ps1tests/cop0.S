# SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
# SPDX-License-Identifier: GPL-3.0-or-later
#
# What the ported programs of ps1-tests need of the processor itself (ps1/ps1tests/exception.h),
# each a function C calls: COP0's status register, the BIOS's FlushCache, a call to an address, and
# the exception handler the vector at 0x80000080 is pointed at while a program asks which
# instructions raise one (psx-spx, "COP0 - Exception Handling").

    .set noreorder
    .set noat
    .text

# uint32_t PtCop0Status(void): SR, cop0r12
    .globl PtCop0Status
    .type PtCop0Status, @function
PtCop0Status:
    mfc0    $v0, $12
    jr      $ra
    nop
    .size PtCop0Status, . - PtCop0Status

# void PtSetCop0Status(uint32_t status)
    .globl PtSetCop0Status
    .type PtSetCop0Status, @function
PtSetCop0Status:
    mtc0    $a0, $12
    jr      $ra
    nop
    .size PtSetCop0Status, . - PtSetCop0Status

# void FlushCache(void): the BIOS's A(44h), which empties the instruction cache
    .globl FlushCache
    .type FlushCache, @function
FlushCache:
    li      $t2, 0xA0
    jr      $t2
    li      $t1, 0x44
    .size FlushCache, . - FlushCache

# void PtCall(uint32_t address): a jump to the code at @address, which returns to the caller with
# its own jr $ra, as a call through the suite's pointer to a function does
    .globl PtCall
    .type PtCall, @function
PtCall:
    jr      $a0
    nop
    .size PtCall, . - PtCall

# The exception handler. An interrupt (code 0) and a system call (8) are the BIOS's, by the jump
# its vector held, which PtExceptionHook kept at g_exception + 8. Any other is the program's
# answer: its code goes to g_exception's two words (thrown, never 0 then, and type), and the
# program goes on after the instruction, or at $ra when the instruction could not be fetched (6, a
# bus error on an instruction), as the suite's handler has it. $k0 and $k1 are the kernel's.
    .globl PtExceptionEntry
    .type PtExceptionEntry, @function
PtExceptionEntry:
    mfc0    $k0, $13
    nop
    andi    $k0, $k0, 0x7C
    beqz    $k0, 1f
    addiu   $k1, $k0, -0x20
    beqz    $k1, 1f
    srl     $k0, $k0, 2
    lui     $k1, %hi(g_exception)
    addiu   $k1, $k1, %lo(g_exception)
    sw      $k0, 0($k1)
    sw      $k0, 4($k1)
    addiu   $k0, $k0, -6
    bnez    $k0, 2f
    nop
    jr      $ra
    rfe
2:
    mfc0    $k0, $14
    nop
    addiu   $k0, $k0, 4
    jr      $k0
    rfe
1:
    lui     $k0, %hi(g_exception + 8)
    addiu   $k0, $k0, %lo(g_exception + 8)
    jr      $k0
    nop
    .size PtExceptionEntry, . - PtExceptionEntry
