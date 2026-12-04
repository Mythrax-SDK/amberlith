// SPDX-FileCopyrightText: Copyright 2014 ps2autotests project contributors
// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: ISC

// ps2autotests' tests/cpu/ee_fpu/branchdelay.cpp (97469ff) in this program's C (docs/Autotests.md,
// "The port"). The suite's notice is in ps2/autotests/LICENSE.md.

#include "../autotests.h"

[[gnu::noinline]] static void test_bc1t(void) {
    int result = -1;

    // .set push and pop around the suite's .set noreorder: the code after the asm is the
    // compiler's, which a newer GCC writes for the assembler's reordering
    asm volatile(".set    push\n"
                 ".set    noreorder\n"

                 "c.eq.s  $f0, $f0\n"
                 "bc1t    target1_%=\n"
                 "bc1t    target2_%=\n"
                 "bc1t    target3_%=\n"
                 "bc1t    target4_%=\n"
                 "nop\n"

                 "target1_%=:\n"
                 "li      %0, 1\n"
                 "j       skip_%=\n"
                 "nop\n"

                 "target2_%=:\n"
                 "li      %0, 2\n"
                 "j       skip_%=\n"
                 "nop\n"

                 "target3_%=:\n"
                 "li      %0, 3\n"
                 "j       skip_%=\n"
                 "nop\n"

                 "target4_%=:\n"
                 "li      %0, 4\n"
                 "j       skip_%=\n"
                 "nop\n"

                 "skip_%=:\n"
                 ".set    pop\n"

                 : "+r"(result));

    AtPrintf("bc1t: delay branch: %08x\n", result);
}

[[gnu::noinline]] static void test_bc1tl(void) {
    int result = -1;

    // .set push and pop around the suite's .set noreorder: the code after the asm is the
    // compiler's, which a newer GCC writes for the assembler's reordering
    asm volatile(".set    push\n"
                 ".set    noreorder\n"

                 "c.eq.s  $f0, $f0\n"
                 "bc1tl   target1_%=\n"
                 "bc1tl   target2_%=\n"
                 "bc1tl   target3_%=\n"
                 "bc1tl   target4_%=\n"
                 "nop\n"

                 "target1_%=:\n"
                 "li      %0, 1\n"
                 "j       skip_%=\n"
                 "nop\n"

                 "target2_%=:\n"
                 "li      %0, 2\n"
                 "j       skip_%=\n"
                 "nop\n"

                 "target3_%=:\n"
                 "li      %0, 3\n"
                 "j       skip_%=\n"
                 "nop\n"

                 "target4_%=:\n"
                 "li      %0, 4\n"
                 "j       skip_%=\n"
                 "nop\n"

                 "skip_%=:\n"
                 ".set    pop\n"

                 : "+r"(result));

    AtPrintf("bc1tl: delay branch: %08x\n", result);
}

void AtCpuEeFpuBranchdelay(void) {
    AtPrintf("-- TEST BEGIN\n");

    test_bc1t();
    test_bc1tl();

    AtPrintf("-- TEST END\n");
}
