// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

// The ported programs of ps2autotests and what the console printed for each, the suite's .expected
// files as they are, in ps2/autotests/expected/ (ISC, ps2/autotests/LICENSE.md), each taken in
// whole by the assembler and ended with a NUL.

#include "autotests.h"

#define AT_CONSOLE(symbol, path)                                                                   \
    asm(".section .rodata\n"                                                                       \
        ".balign 4\n"                                                                              \
        ".type " #symbol ", @object\n" #symbol ":\n"                                               \
        ".incbin \"ps2/autotests/expected/" path "\"\n"                                            \
        ".byte 0\n"                                                                                \
        ".size " #symbol ", . - " #symbol "\n"                                                     \
        ".previous\n");                                                                            \
    extern const char symbol[]

AT_CONSOLE(at_cpu_ee_alu, "cpu/ee/alu.expected");
AT_CONSOLE(at_cpu_ee_branch, "cpu/ee/branch.expected");
AT_CONSOLE(at_cpu_ee_branchdelay, "cpu/ee/branchdelay.expected");
AT_CONSOLE(at_cpu_ee_lsu, "cpu/ee/lsu.expected");
AT_CONSOLE(at_cpu_ee_lsudelay, "cpu/ee/lsudelay.expected");
AT_CONSOLE(at_cpu_ee_muldiv, "cpu/ee/muldiv.expected");
AT_CONSOLE(at_cpu_ee_cop0_performance, "cpu/ee_cop0/performance.expected");
AT_CONSOLE(at_cpu_ee_fpu_arithmetic, "cpu/ee_fpu/arithmetic.expected");
AT_CONSOLE(at_cpu_ee_fpu_branch, "cpu/ee_fpu/branch.expected");
AT_CONSOLE(at_cpu_ee_fpu_branchdelay, "cpu/ee_fpu/branchdelay.expected");
AT_CONSOLE(at_cpu_ee_fpu_compare, "cpu/ee_fpu/compare.expected");
AT_CONSOLE(at_cpu_ee_fpu_convert, "cpu/ee_fpu/convert.expected");
AT_CONSOLE(at_cpu_ee_fpu_fcr, "cpu/ee_fpu/fcr.expected");
AT_CONSOLE(at_cpu_ee_fpu_muldiv, "cpu/ee_fpu/muldiv.expected");
AT_CONSOLE(at_cpu_ee_fpu_sqrt, "cpu/ee_fpu/sqrt.expected");
AT_CONSOLE(at_cpu_ee_fpu_transfer, "cpu/ee_fpu/transfer.expected");
AT_CONSOLE(at_cpu_ee_simd_arithmetic, "cpu/ee_simd/arithmetic.expected");
AT_CONSOLE(at_cpu_ee_simd_compare, "cpu/ee_simd/compare.expected");
AT_CONSOLE(at_cpu_ee_simd_funnel, "cpu/ee_simd/funnel.expected");
AT_CONSOLE(at_cpu_ee_simd_logic, "cpu/ee_simd/logic.expected");
AT_CONSOLE(at_cpu_ee_simd_muldiv, "cpu/ee_simd/muldiv.expected");
AT_CONSOLE(at_cpu_ee_simd_shuffle, "cpu/ee_simd/shuffle.expected");
AT_CONSOLE(at_cpu_vu0_macro_integer, "cpu/vu0_macro/integer.expected");
AT_CONSOLE(at_cpu_vu0_macro_transfer, "cpu/vu0_macro/transfer.expected");

void AtCpuEeAlu(void);
void AtCpuEeBranch(void);
void AtCpuEeBranchdelay(void);
void AtCpuEeLsu(void);
void AtCpuEeLsudelay(void);
void AtCpuEeMuldiv(void);
void AtCpuEeCop0Performance(void);
void AtCpuEeFpuArithmetic(void);
void AtCpuEeFpuBranch(void);
void AtCpuEeFpuBranchdelay(void);
void AtCpuEeFpuCompare(void);
void AtCpuEeFpuConvert(void);
void AtCpuEeFpuFcr(void);
void AtCpuEeFpuMuldiv(void);
void AtCpuEeFpuSqrt(void);
void AtCpuEeFpuTransfer(void);
void AtCpuEeSimdArithmetic(void);
void AtCpuEeSimdCompare(void);
void AtCpuEeSimdFunnel(void);
void AtCpuEeSimdLogic(void);
void AtCpuEeSimdMuldiv(void);
void AtCpuEeSimdShuffle(void);
void AtCpuVu0MacroInteger(void);
void AtCpuVu0MacroTransfer(void);

const AtProgram AT_CPU[] = {
    { "cpu/ee/alu", AtCpuEeAlu, at_cpu_ee_alu, false },
    { "cpu/ee/branch", AtCpuEeBranch, at_cpu_ee_branch, false },
    { "cpu/ee/branchdelay", AtCpuEeBranchdelay, at_cpu_ee_branchdelay, false },
    { "cpu/ee/lsu", AtCpuEeLsu, at_cpu_ee_lsu, false },
    { "cpu/ee/lsudelay", AtCpuEeLsudelay, at_cpu_ee_lsudelay, false },
    { "cpu/ee/muldiv", AtCpuEeMuldiv, at_cpu_ee_muldiv, false },
    { "cpu/ee_cop0/performance", AtCpuEeCop0Performance, at_cpu_ee_cop0_performance, false },
    { "cpu/ee_fpu/arithmetic", AtCpuEeFpuArithmetic, at_cpu_ee_fpu_arithmetic, true },
    { "cpu/ee_fpu/branch", AtCpuEeFpuBranch, at_cpu_ee_fpu_branch, false },
    { "cpu/ee_fpu/branchdelay", AtCpuEeFpuBranchdelay, at_cpu_ee_fpu_branchdelay, false },
    { "cpu/ee_fpu/compare", AtCpuEeFpuCompare, at_cpu_ee_fpu_compare, true },
    { "cpu/ee_fpu/convert", AtCpuEeFpuConvert, at_cpu_ee_fpu_convert, true },
    { "cpu/ee_fpu/fcr", AtCpuEeFpuFcr, at_cpu_ee_fpu_fcr, false },
    { "cpu/ee_fpu/muldiv", AtCpuEeFpuMuldiv, at_cpu_ee_fpu_muldiv, true },
    { "cpu/ee_fpu/sqrt", AtCpuEeFpuSqrt, at_cpu_ee_fpu_sqrt, true },
    { "cpu/ee_fpu/transfer", AtCpuEeFpuTransfer, at_cpu_ee_fpu_transfer, true },
    { "cpu/ee_simd/arithmetic", AtCpuEeSimdArithmetic, at_cpu_ee_simd_arithmetic, false },
    { "cpu/ee_simd/compare", AtCpuEeSimdCompare, at_cpu_ee_simd_compare, false },
    { "cpu/ee_simd/funnel", AtCpuEeSimdFunnel, at_cpu_ee_simd_funnel, false },
    { "cpu/ee_simd/logic", AtCpuEeSimdLogic, at_cpu_ee_simd_logic, false },
    { "cpu/ee_simd/muldiv", AtCpuEeSimdMuldiv, at_cpu_ee_simd_muldiv, false },
    { "cpu/ee_simd/shuffle", AtCpuEeSimdShuffle, at_cpu_ee_simd_shuffle, false },
    { "cpu/vu0_macro/integer", AtCpuVu0MacroInteger, at_cpu_vu0_macro_integer, false },
    { "cpu/vu0_macro/transfer", AtCpuVu0MacroTransfer, at_cpu_vu0_macro_transfer, false },
};
const size_t AT_CPU_COUNT = sizeof(AT_CPU) / sizeof(AT_CPU[0]);
