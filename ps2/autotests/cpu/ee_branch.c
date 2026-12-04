// SPDX-FileCopyrightText: Copyright 2014 ps2autotests project contributors
// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: ISC

// ps2autotests' tests/cpu/ee/branch.cpp (97469ff) in this program's C (docs/Autotests.md, "The
// port"), its registers slots (ee.h): rs and rt loaded into $13 and $14 before the suite's branch.
// The suite's notice is in ps2/autotests/LICENSE.md.

#include "ee.h"

enum BranchResultFlags {
    BRANCH_SKIPPED = 0,
    BRANCH_FOLLOWED = 1,
    BRANCH_SET_RA = 2,
    BRANCH_DELAY_SLOT = 4,
};

// The suite's rs and rt, kept from case to case as its registers were
static AtReg rs, rt;

#define BRRO(OP, result, rs, rt)                                                                   \
    asm volatile(".set push\n"                                                                     \
                 ".set noreorder\n"                                                                \
                 "lq $13, 0(%1)\n"                                                                 \
                 "lq $14, 0(%2)\n"                                                                 \
                 "lui %0, 0\n"                                                                     \
                 "or $25, $0, $31\n" #OP " $13, $14, " #OP "_branch%=\n"                           \
                 "ori %0, %0, 4\n"                                                                 \
                 "b " #OP "_skip%=\n"                                                              \
                 "nop\n" #OP "_branch%=:\n"                                                        \
                 "ori %0, %0, 1\n" #OP "_skip%=:\n"                                                \
                 "beq $25, $31, " #OP "_done%=\n"                                                  \
                 "nop\n"                                                                           \
                 "or $31, $0, $25\n"                                                               \
                 "ori %0, %0, 2\n" #OP "_done%=:\n"                                                \
                 ".set pop\n"                                                                      \
                 : "=&r"(result)                                                                   \
                 : "r"((rs).w), "r"((rt).w)                                                        \
                 : "$13", "$14", "$25")

#define BRO(OP, result, rs)                                                                        \
    asm volatile(".set push\n"                                                                     \
                 ".set noreorder\n"                                                                \
                 "lq $13, 0(%1)\n"                                                                 \
                 "lui %0, 0\n"                                                                     \
                 "or $25, $0, $31\n" #OP " $13, " #OP "_branch%=\n"                                \
                 "ori %0, %0, 4\n"                                                                 \
                 "b " #OP "_skip%=\n"                                                              \
                 "nop\n" #OP "_branch%=:\n"                                                        \
                 "ori %0, %0, 1\n" #OP "_skip%=:\n"                                                \
                 "beq $25, $31, " #OP "_done%=\n"                                                  \
                 "nop\n"                                                                           \
                 "or $31, $0, $25\n"                                                               \
                 "ori %0, %0, 2\n" #OP "_done%=:\n"                                                \
                 ".set pop\n"                                                                      \
                 : "=&r"(result)                                                                   \
                 : "r"((rs).w)                                                                     \
                 : "$13", "$25")

#define BO(OP, result)                                                                             \
    asm volatile(".set push\n"                                                                     \
                 ".set noreorder\n"                                                                \
                 "lui %0, 0\n"                                                                     \
                 "or $25, $0, $31\n" #OP " " #OP "_branch\n"                                       \
                 "ori %0, %0, 4\n"                                                                 \
                 "b " #OP "_skip\n"                                                              \
                 "nop\n" #OP "_branch:\n"                                                        \
                 "ori %0, %0, 1\n" #OP "_skip:\n"                                                \
                 "beq $25, $31, " #OP "_done\n"                                                  \
                 "nop\n"                                                                           \
                 "or $31, $0, $25\n"                                                               \
                 "ori %0, %0, 2\n" #OP "_done:\n"                                                \
                 ".set pop\n"                                                                      \
                 : "=&r"(result)                                                                   \
                 :                                                                                 \
                 : "$25")

#define BRR(OP, result)                                                                            \
    asm volatile(".set push\n"                                                                     \
                 ".set noreorder\n"                                                                \
                 "lui %0, 0\n"                                                                     \
                 "la $24, " #OP "_branch\n"                                                        \
                 "or $25, $0, $0\n" #OP " $25, $24\n"                                              \
                 "ori %0, %0, 4\n"                                                                 \
                 "b " #OP "_skip\n"                                                                \
                 "nop\n" #OP "_branch:\n"                                                          \
                 "ori %0, %0, 1\n" #OP "_skip:\n"                                                  \
                 "beq $25, $0, " #OP "_done\n"                                                     \
                 "nop\n"                                                                           \
                 "ori %0, %0, 2\n" #OP "_done:\n"                                                  \
                 ".set pop\n"                                                                      \
                 : "=&r"(result)                                                                   \
                 :                                                                                 \
                 : "$24", "$25")

#define BR(OP, result)                                                                             \
    asm volatile(".set push\n"                                                                     \
                 ".set noreorder\n"                                                                \
                 "lui %0, 0\n"                                                                     \
                 "la $24, " #OP "_branch\n"                                                        \
                 "or $25, $0, $31\n" #OP " $24\n"                                                  \
                 "ori %0, %0, 4\n"                                                                 \
                 "b " #OP "_skip\n"                                                              \
                 "nop\n" #OP "_branch:\n"                                                        \
                 "ori %0, %0, 1\n" #OP "_skip:\n"                                                \
                 "beq $25, $31, " #OP "_done\n"                                                  \
                 "nop\n"                                                                           \
                 "or $31, $0, $25\n"                                                               \
                 "ori %0, %0, 2\n" #OP "_done:\n"                                                \
                 ".set pop\n"                                                                      \
                 : "=&r"(result)                                                                   \
                 :                                                                                 \
                 : "$24", "$25")

static inline void PRINT_BRANCH(const u32 result, bool newline) {
    AtPrintf("%s, ", (result & BRANCH_FOLLOWED) != 0 ? "followed" : "skipped");
    AtPrintf("%s, ", (result & BRANCH_SET_RA) != 0 ? "set ra" : "ignored ra");
    AtPrintf("%s", (result & BRANCH_DELAY_SLOT) != 0 ? "ran delay slot" : "skipped delay slot");
    if (newline) {
        AtPrintf("\n");
    }
}

#define BRRO_OP_DO_II(OP, s, t)                                                                    \
    SET_U32(rs, s);                                                                                \
    SET_U32(rt, t);                                                                                \
    BRRO(OP, res, rs, rt);                                                                         \
    AtPrintf("  %s %d, %d: ", #OP, (int)LOW32(rs), (int)LOW32(rt));                                \
    PRINT_BRANCH(res, true);

#define BRRO_OP_DO_MM(OP, s, t)                                                                    \
    SET_M(rs, s);                                                                                  \
    SET_M(rt, t);                                                                                  \
    BRRO(OP, res, rs, rt);                                                                         \
    AtPrintf("  %s %s, %s: ", #OP, #s, #t);                                                        \
    PRINT_BRANCH(res, true);

#define TEST_BRRO_FUNC(OP)                                                                         \
    static void test_##OP(void) {                                                                  \
        u32 res;                                                                                   \
                                                                                                   \
        AtPrintf("%s:\n", #OP);                                                                    \
        BRRO_OP_DO_II(OP, 0, 0);                                                                   \
        BRRO_OP_DO_II(OP, 0, 1);                                                                   \
        BRRO_OP_DO_II(OP, 1, 1);                                                                   \
        BRRO_OP_DO_II(OP, 1, 0);                                                                   \
        BRRO_OP_DO_II(OP, 2, 2);                                                                   \
        BRRO_OP_DO_II(OP, 0xFFFFFFFF, 1);                                                          \
        BRRO_OP_DO_II(OP, 0xFFFFFFFF, 0xFFFFFFFF);                                                 \
        BRRO_OP_DO_MM(OP, C_ZERO, C_ZERO);                                                         \
        BRRO_OP_DO_MM(OP, C_ZERO, C_ONE);                                                          \
        BRRO_OP_DO_MM(OP, C_ONE, C_ZERO);                                                          \
        BRRO_OP_DO_MM(OP, C_ONE, C_ONE);                                                           \
        BRRO_OP_DO_MM(OP, C_ONE, C_NEGONE);                                                        \
        BRRO_OP_DO_MM(OP, C_S16_MAX, C_S16_MAX);                                                   \
        BRRO_OP_DO_MM(OP, C_S16_MIN, C_S16_MIN);                                                   \
        BRRO_OP_DO_MM(OP, C_S32_MAX, C_S32_MAX);                                                   \
        BRRO_OP_DO_MM(OP, C_S32_MIN, C_S32_MIN);                                                   \
        BRRO_OP_DO_MM(OP, C_S64_MAX, C_S64_MAX);                                                   \
        BRRO_OP_DO_MM(OP, C_S64_MIN, C_S64_MIN);                                                   \
        BRRO_OP_DO_MM(OP, C_GARBAGE1, C_GARBAGE2);                                                 \
                                                                                                   \
        AtPrintf("\n");                                                                            \
    }

#define BRO_OP_DO_I(OP, s)                                                                         \
    SET_U32(rs, s);                                                                                \
    BRO(OP, res, rs);                                                                              \
    AtPrintf("  %s %d: ", #OP, (int)LOW32(rs));                                                    \
    PRINT_BRANCH(res, true);

#define BRO_OP_DO_M(OP, s)                                                                         \
    SET_M(rs, s);                                                                                  \
    BRO(OP, res, rs);                                                                              \
    AtPrintf("  %s %s: ", #OP, #s);                                                                \
    PRINT_BRANCH(res, true);

#define TEST_BRO_FUNC(OP)                                                                          \
    static void test_##OP(void) {                                                                  \
        u32 res;                                                                                   \
                                                                                                   \
        AtPrintf("%s:\n", #OP);                                                                    \
        BRO_OP_DO_I(OP, 0);                                                                        \
        BRO_OP_DO_I(OP, 1);                                                                        \
        BRO_OP_DO_I(OP, 2);                                                                        \
        BRO_OP_DO_I(OP, 0xFFFFFFFF);                                                               \
        BRO_OP_DO_I(OP, 0x7FFFFFFF);                                                               \
        BRO_OP_DO_I(OP, 0x80000000);                                                               \
        BRO_OP_DO_M(OP, C_ZERO);                                                                   \
        BRO_OP_DO_M(OP, C_ONE);                                                                    \
        BRO_OP_DO_M(OP, C_NEGONE);                                                                 \
        BRO_OP_DO_M(OP, C_S16_MAX);                                                                \
        BRO_OP_DO_M(OP, C_S16_MIN);                                                                \
        BRO_OP_DO_M(OP, C_S32_MAX);                                                                \
        BRO_OP_DO_M(OP, C_S32_MIN);                                                                \
        BRO_OP_DO_M(OP, C_S64_MAX);                                                                \
        BRO_OP_DO_M(OP, C_S64_MIN);                                                                \
        BRO_OP_DO_M(OP, C_GARBAGE1);                                                               \
        BRO_OP_DO_M(OP, C_GARBAGE2);                                                               \
                                                                                                   \
        AtPrintf("\n");                                                                            \
    }

#define TEST_BO_FUNC(OP)                                                                           \
    static void test_##OP(void) {                                                                  \
        u32 res;                                                                                   \
                                                                                                   \
        AtPrintf("%s:\n", #OP);                                                                    \
                                                                                                   \
        BO(OP, res);                                                                               \
        AtPrintf("  %s: ", #OP);                                                                   \
        PRINT_BRANCH(res, true);                                                                   \
                                                                                                   \
        AtPrintf("\n");                                                                            \
    }

#define TEST_BRR_FUNC(OP)                                                                          \
    static void test_##OP(void) {                                                                  \
        u32 res;                                                                                   \
                                                                                                   \
        AtPrintf("%s:\n", #OP);                                                                    \
                                                                                                   \
        BRR(OP, res);                                                                              \
        AtPrintf("  %s: ", #OP);                                                                   \
        PRINT_BRANCH(res, true);                                                                   \
                                                                                                   \
        AtPrintf("\n");                                                                            \
    }

#define TEST_BR_FUNC(OP)                                                                           \
    static void test_##OP(void) {                                                                  \
        u32 res;                                                                                   \
                                                                                                   \
        AtPrintf("%s:\n", #OP);                                                                    \
                                                                                                   \
        BR(OP, res);                                                                               \
        AtPrintf("  %s: ", #OP);                                                                   \
        PRINT_BRANCH(res, true);                                                                   \
                                                                                                   \
        AtPrintf("\n");                                                                            \
    }

TEST_BRRO_FUNC(beq)
TEST_BRRO_FUNC(beql)
TEST_BRO_FUNC(bgez)
TEST_BRO_FUNC(bgezal)
TEST_BRO_FUNC(bgezall)
TEST_BRO_FUNC(bgezl)
TEST_BRO_FUNC(bgtz)
TEST_BRO_FUNC(bgtzl)
TEST_BRO_FUNC(blez)
TEST_BRO_FUNC(blezl)
TEST_BRO_FUNC(bltz)
TEST_BRO_FUNC(bltzal)
TEST_BRO_FUNC(bltzall)
TEST_BRO_FUNC(bltzl)
TEST_BRRO_FUNC(bne)
TEST_BRRO_FUNC(bnel)
TEST_BO_FUNC(j)
TEST_BO_FUNC(jal)
TEST_BRR_FUNC(jalr)
TEST_BR_FUNC(jr)

void AtCpuEeBranch(void) {
    AtPrintf("-- TEST BEGIN\n");

    test_beq();
    test_beql();
    test_bgez();
    test_bgezal();
    test_bgezall();
    test_bgezl();
    test_bgtz();
    test_bgtzl();
    test_blez();
    test_blezl();
    test_bltz();
    test_bltzal();
    test_bltzall();
    test_bltzl();
    test_bne();
    test_bnel();
    test_j();
    test_jal();
    test_jalr();
    test_jr();

    AtPrintf("-- TEST END\n");
}
