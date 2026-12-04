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

PT_CONSOLE(pt_dma_otc_test, "dma/otc-test.log");
PT_CONSOLE(pt_gpu_gp0_e1, "gpu/gp0-e1.log");
PT_CONSOLE(pt_gpu_mask_bit, "gpu/mask-bit.log");

const PtProgram PT_PROGRAMS[] = {
    { "dma/otc-test", PtDmaOtcTest, pt_dma_otc_test },
    { "gpu/gp0-e1", PtGpuGp0E1, pt_gpu_gp0_e1 },
    { "gpu/mask-bit", PtGpuMaskBit, pt_gpu_mask_bit },
};
const size_t PT_PROGRAM_COUNT = sizeof(PT_PROGRAMS) / sizeof(PT_PROGRAMS[0]);
