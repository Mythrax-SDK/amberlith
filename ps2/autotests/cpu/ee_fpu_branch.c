// SPDX-FileCopyrightText: Copyright 2014 ps2autotests project contributors
// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: ISC

// ps2autotests' tests/cpu/ee_fpu/branch.cpp (97469ff) in this program's C (docs/Autotests.md,
// "The port"). The suite's notice is in ps2/autotests/LICENSE.md.

#include <tamtypes.h>

#include "../autotests.h"

enum BranchResultFlags {
    BRANCH_SKIPPED = 0,
    BRANCH_FOLLOWED = 1,
    BRANCH_SET_RA = 2,
    BRANCH_DELAY_SLOT = 4,
};

// The suite's asm between .set push and pop, which a newer GCC's own code after it needs
#define BO_OP(OP, result)                                                                          \
    asm volatile(".set push\n"                                                                     \
                 ".set noreorder\n"                                                                \
                 ""                                                                                \
                 "lui %0, 0\n"                                                                     \
                 "or $25, $0, $ra\n"                                                               \
                 "" #OP " " #OP "_branch%=\n"                                                      \
                 "ori %0, %0, 4\n"                                                                 \
                 ""                                                                                \
                 "b " #OP "_skip%=\n"                                                              \
                 "nop\n"                                                                           \
                 "" #OP "_branch%=:\n"                                                             \
                 "ori %0, %0, 1\n"                                                                 \
                 "" #OP "_skip%=:\n"                                                               \
                 "beq $25, $ra, " #OP "_done%=\n"                                                  \
                 "nop\n"                                                                           \
                 ""                                                                                \
                 "or $ra, $0, $25\n"                                                               \
                 "ori %0, %0, 2\n"                                                                 \
                 "" #OP "_done%=:\n"                                                               \
                 ".set pop\n"                                                                      \
                 : "=&r"(result)                                                                   \
                 :                                                                                 \
                 : "$25")

static inline void PRINT_BRANCH(const u32 result, bool newline) {
    AtPrintf("%s, ", (result & BRANCH_FOLLOWED) != 0 ? "followed" : "skipped");
    AtPrintf("%s, ", (result & BRANCH_SET_RA) != 0 ? "set ra" : "ignored ra");
    AtPrintf("%s", (result & BRANCH_DELAY_SLOT) != 0 ? "ran delay slot" : "skipped delay slot");
    if (newline) {
        AtPrintf("\n");
    }
}

static inline void SET_FC_I(int flag) {
    register u32 mask = ~(1u << 23);
    register u32 bit = (u32)flag << 23;

    asm volatile("cfc1 $14, $31\n"
                 "and $14, $14, %0\n"
                 "or $14, $14, %1\n"
                 "ctc1 $14, $31\n"
                 :
                 : "r"(mask), "r"(bit)
                 : "$14");
}

static inline void SET_FC_CMP_TRUE(void) {
    asm volatile("c.eq.s $f0, $f0\n");
}

static inline void SET_FC_CMP_FALSE(void) {
    asm volatile("c.f.s $f0, $f0\n");
}

#define TEST_BO_FUNC(OP)                                                                           \
    static void test_##OP(void) {                                                                  \
        u32 res;                                                                                   \
                                                                                                   \
        AtPrintf("%s:\n", #OP);                                                                    \
                                                                                                   \
        SET_FC_I(1);                                                                               \
        BO_OP(OP, res);                                                                            \
        AtPrintf("  %s 1: ", #OP);                                                                 \
        PRINT_BRANCH(res, true);                                                                   \
                                                                                                   \
        SET_FC_I(0);                                                                               \
        BO_OP(OP, res);                                                                            \
        AtPrintf("  %s 0: ", #OP);                                                                 \
        PRINT_BRANCH(res, true);                                                                   \
                                                                                                   \
        SET_FC_CMP_TRUE();                                                                         \
        BO_OP(OP, res);                                                                            \
        AtPrintf("  %s c.eq: ", #OP);                                                              \
        PRINT_BRANCH(res, true);                                                                   \
                                                                                                   \
        SET_FC_CMP_FALSE();                                                                        \
        BO_OP(OP, res);                                                                            \
        AtPrintf("  %s c.f: ", #OP);                                                               \
        PRINT_BRANCH(res, true);                                                                   \
                                                                                                   \
        AtPrintf("\n");                                                                            \
    }

TEST_BO_FUNC(bc1f)
TEST_BO_FUNC(bc1fl)
TEST_BO_FUNC(bc1t)
TEST_BO_FUNC(bc1tl)

void AtCpuEeFpuBranch(void) {
    AtPrintf("-- TEST BEGIN\n");

    test_bc1f();
    test_bc1fl();
    test_bc1t();
    test_bc1tl();

    AtPrintf("-- TEST END\n");
}
