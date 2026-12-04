// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

// The ported programs of ps1-tests and what a console printed for each, the suite's psx.log files
// as they are, in ps1/ps1tests/expected/ (MIT, ps1/ps1tests/LICENSE.md), each taken in whole by the
// assembler and ended with a NUL.

#include "ps1tests.h"

#define PT_CONSOLE(symbol, path)                                                                   \
    asm(".section .rodata\n"                                                                       \
        ".balign 4\n"                                                                              \
        ".type " #symbol ", @object\n" #symbol ":\n"                                               \
        ".incbin \"ps1/ps1tests/expected/" path "\"\n"                                                \
        ".byte 0\n"                                                                                \
        ".size " #symbol ", . - " #symbol "\n"                                                     \
        ".previous\n");                                                                            \
    extern const char symbol[]

PT_CONSOLE(pt_cpu_code_in_io, "cpu/code-in-io.log");
PT_CONSOLE(pt_cpu_cop, "cpu/cop.log");
PT_CONSOLE(pt_dma_dpcr, "dma/dpcr.log");
PT_CONSOLE(pt_dma_otc_test, "dma/otc-test.log");
PT_CONSOLE(pt_gpu_gp0_e1, "gpu/gp0-e1.log");
PT_CONSOLE(pt_gpu_mask_bit, "gpu/mask-bit.log");
PT_CONSOLE(pt_spu_memory_transfer, "spu/memory-transfer.log");

const PtProgram PT_PROGRAMS[] = {
    { "cpu/code-in-io", PtCpuCodeInIo, pt_cpu_code_in_io, nullptr },
    // Each line of cpu/cop's psx.log starts with "% ", the mark of the tool that saved it
    { "cpu/cop", PtCpuCop, pt_cpu_cop, "% " },
    { "dma/dpcr", PtDmaDpcr, pt_dma_dpcr, nullptr },
    { "dma/otc-test", PtDmaOtcTest, pt_dma_otc_test, nullptr },
    { "gpu/gp0-e1", PtGpuGp0E1, pt_gpu_gp0_e1, nullptr },
    { "gpu/mask-bit", PtGpuMaskBit, pt_gpu_mask_bit, nullptr },
    { "spu/memory-transfer", PtSpuMemoryTransfer, pt_spu_memory_transfer, nullptr },
};
const size_t PT_PROGRAM_COUNT = sizeof(PT_PROGRAMS) / sizeof(PT_PROGRAMS[0]);
