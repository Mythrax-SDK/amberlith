# SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The BIOS's system calls the ported programs make (docs/Autotests.md, "ps1-tests on the PS1"), as psx-spx's
# "BIOS Function Summary" gives them: the SYSCALL instruction with the call's number in $a0, 1 EnterCriticalSection
# and 2 ExitCriticalSection, which the BIOS's handler answers in $v0. Each a function C calls, so the C holds no
# instruction of its own.

    .set noreorder

    .section .text.PtEnterCriticalSection, "ax", @progbits
    .globl PtEnterCriticalSection
    .type PtEnterCriticalSection, @function
PtEnterCriticalSection:
    li      $a0, 1
    syscall
    jr      $ra
    nop
    .size PtEnterCriticalSection, . - PtEnterCriticalSection

    .section .text.PtExitCriticalSection, "ax", @progbits
    .globl PtExitCriticalSection
    .type PtExitCriticalSection, @function
PtExitCriticalSection:
    li      $a0, 2
    syscall
    jr      $ra
    nop
    .size PtExitCriticalSection, . - PtExitCriticalSection
