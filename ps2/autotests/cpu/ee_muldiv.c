// SPDX-FileCopyrightText: Copyright 2014 ps2autotests project contributors
// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: ISC

// ps2autotests' tests/cpu/ee/muldiv.cpp (97469ff) in this program's C (docs/Autotests.md, "The
// port"), its registers slots (ee.h): rd, rs and rt in $12, $13 and $14, the suite's instruction
// as it wrote it. The suite's notice is in ps2/autotests/LICENSE.md.

#include "ee.h"

struct HILOREGS {
    u64 hi;
    u64 lo;
    u64 hi1;
    u64 lo1;
};

static alignas(16) struct HILOREGS C_HILO = {0x0123456789ABCDEF, 0x123456789ABCDEF0, 0x23456789ABCDEF01, 0x456789ABCDEF0123};

[[maybe_unused]] static alignas(16) u32 C_ONEONEONEONE[4] = { 1, 1, 1, 1 };
[[maybe_unused]] static alignas(16) u32 C_TWOTWOTWOTWO[4] = { 2, 2, 2, 2 };

// The suite's rd, rs and rt, kept from case to case as its registers were
static AtReg rd, rs, rt;

#define RRHL(OP, rs, rt)                                                                           \
    asm volatile(".set push\n" ".set noreorder\n" ".set nomacro\n"                                 \
                 "lq $13, 0(%0)\n"                                                                 \
                 "lq $14, 0(%1)\n" #OP " $13, $14\n"                                               \
                 ".set pop\n"                                                                      \
                 :                                                                                 \
                 : "r"((rs).w), "r"((rt).w)                                                        \
                 : "$13", "$14")

// gas automatically inserts a divide by zero trap, annoyingly.                                    
#define RRHL_DIV(WORD, rs, rt)                                                                     \
    asm volatile("lq $13, 0(%0)\n"                                                                 \
                 "lq $14, 0(%1)\n"                                                                 \
                 "por $24, $0, $13\n"                                                              \
                 "por $25, $0, $14\n"                                                              \
                 ".word " WORD "\n"                                                                \
                 :                                                                                 \
                 : "r"((rs).w), "r"((rt).w)                                                        \
                 : "$13", "$14", "$24", "$25")
// "div $t8, $t9" and "divu $t8, $t9"
#define RRHL_div(rs, rt) RRHL_DIV("0x0319001A", rs, rt)
#define RRHL_divu(rs, rt) RRHL_DIV("0x0319001B", rs, rt)
// "div1 $t8, $t9" and "divu1 $t8, $t9", which GAS 2.4x refuses with two operands: MMI's opcode with
// div's and divu's funct, through t8 and t9 as the suite's div goes (its muldiv.elf holds div1 as
// 0x7230001A, div1 $17, $16 in GCC 3.2's registers)
#define RRHL_div1(rs, rt) RRHL_DIV("0x7319001A", rs, rt)
#define RRHL_divu1(rs, rt) RRHL_DIV("0x7319001B", rs, rt)

#define RRRHL(OP, rd, rs, rt)                                                                      \
    asm volatile(".set push\n" ".set noreorder\n" ".set nomacro\n" AT_LOAD3 #OP " $12, $13, $14\n" \
                 "sq $12, 0(%0)\n"                                                                 \
                 ".set pop\n"                                                                      \
                 :                                                                                 \
                 : AT_REGS(rd, rs, rt)                                                             \
                 : "$12", "$13", "$14", "memory")
#define ZRRHL(OP, rd, rs, rt)                                                                      \
    asm volatile(".set push\n" ".set noreorder\n" ".set nomacro\n" AT_LOAD3 #OP " $0, $13, $14\n"  \
                 "ori $12, $0, 0\n"                                                                \
                 "sq $12, 0(%0)\n"                                                                 \
                 ".set pop\n"                                                                      \
                 :                                                                                 \
                 : AT_REGS(rd, rs, rt)                                                             \
                 : "$12", "$13", "$14", "memory")
#define RHL(OP, rd)                                                                                \
    asm volatile(".set push\n" ".set noreorder\n" ".set nomacro\n" "lq $12, 0(%0)\n" #OP " $12\n"  \
                 "sq $12, 0(%0)\n"                                                                 \
                 ".set pop\n"                                                                      \
                 :                                                                                 \
                 : "r"((rd).w)                                                                     \
                 : "$12", "memory")
#define ZHL(OP, rd)                                                                                \
    asm volatile(".set push\n" ".set noreorder\n" ".set nomacro\n" "lq $12, 0(%0)\n" #OP " $0\n"   \
                 "ori $12, $0, 0\n"                                                                \
                 "sq $12, 0(%0)\n"                                                                 \
                 ".set pop\n"                                                                      \
                 :                                                                                 \
                 : "r"((rd).w)                                                                     \
                 : "$12", "memory")

static inline void GET_HILO(struct HILOREGS *regs) {
    asm volatile("mfhi %0\n"
                 "mflo %1\n"
                 "mfhi1 %2\n"
                 "mflo1 %3\n"
                 : "+r"(regs->hi), "+r"(regs->lo), "+r"(regs->hi1), "+r"(regs->lo1));
}

static inline void SET_HILO(const struct HILOREGS *regs) {
    asm volatile("mthi %0\n"
                 "mtlo %1\n"
                 "mthi1 %2\n"
                 "mtlo1 %3\n"
                 :
                 : "r"(regs->hi), "r"(regs->lo), "r"(regs->hi1), "r"(regs->lo1));
}

// The suite's %016lx, a u64 in its ABI's long: %016llx in n32's
static inline void PRINT_HILO(const struct HILOREGS *regs, bool newline) {
    AtPrintf("H: %016llx %016llx L: %016llx %016llx", (unsigned long long)regs->hi,
             (unsigned long long)regs->hi1, (unsigned long long)regs->lo, (unsigned long long)regs->lo1);
    if (newline) {
        AtPrintf("\n");
    }
}

#define RRHL_OP_DO_II(OP, s, t)                                                                    \
    SET_U32(rs, s);                                                                                \
    SET_U32(rt, t);                                                                                \
    SET_HILO(&C_HILO);                                                                             \
    RRHL_##OP(rs, rt);                                                                             \
    GET_HILO(&hilo);                                                                               \
    AtPrintf("  %s %d, %d: ", #OP, (int)LOW32(rs), (int)LOW32(rt));                                \
    PRINT_HILO(&hilo, true);

#define RRHL_OP_DO_MM(OP, s, t)                                                                    \
    SET_M(rs, s);                                                                                  \
    SET_M(rt, t);                                                                                  \
    SET_HILO(&C_HILO);                                                                             \
    RRHL_##OP(rs, rt);                                                                             \
    GET_HILO(&hilo);                                                                               \
    AtPrintf("  %s %s, %s: ", #OP, #s, #t);                                                        \
    PRINT_HILO(&hilo, true);

#define TEST_RRHL_FUNC(OP)                                                                         \
    static void test_##OP(void) {                                                                  \
        struct HILOREGS hilo = { 0 };                                                              \
        AtPrintf("%s:\n", #OP);                                                                    \
        RRHL_OP_DO_II(OP, 0, 0);                                                                   \
        RRHL_OP_DO_II(OP, 0, 1);                                                                   \
        RRHL_OP_DO_II(OP, 1, 0);                                                                   \
        RRHL_OP_DO_II(OP, 1, 1);                                                                   \
        RRHL_OP_DO_II(OP, 2, 2);                                                                   \
        RRHL_OP_DO_II(OP, 53, 2);                                                                  \
        RRHL_OP_DO_II(OP, 53, 0);                                                                  \
        RRHL_OP_DO_II(OP, 0xFFFFFFFF, 1);                                                          \
        RRHL_OP_DO_II(OP, 1, 0xFFFFFFFF);                                                          \
        RRHL_OP_DO_II(OP, 0xFFFFFFFF, 0);                                                          \
        RRHL_OP_DO_II(OP, 0xFFFFFFCB, 0);                                                          \
        RRHL_OP_DO_II(OP, 0xFFFFFFFF, 0xFFFFFFFF);                                                 \
        RRHL_OP_DO_II(OP, 0x80000000, 0xFFFFFFFF);                                                 \
        RRHL_OP_DO_II(OP, 0x80000000, 0);                                                          \
        RRHL_OP_DO_II(OP, 0x12341234, 0x56785678);                                                 \
        RRHL_OP_DO_MM(OP, C_ZERO, C_ONE);                                                          \
        RRHL_OP_DO_MM(OP, C_ONE, C_ONE);                                                           \
        RRHL_OP_DO_MM(OP, C_ONE, C_NEGONE);                                                        \
        RRHL_OP_DO_MM(OP, C_S16_MAX, C_S16_MAX);                                                   \
        RRHL_OP_DO_MM(OP, C_S16_MIN, C_S16_MIN);                                                   \
        RRHL_OP_DO_MM(OP, C_S32_MAX, C_S32_MAX);                                                   \
        RRHL_OP_DO_MM(OP, C_S32_MIN, C_S32_MIN);                                                   \
        RRHL_OP_DO_MM(OP, C_S64_MAX, C_S64_MAX);                                                   \
        RRHL_OP_DO_MM(OP, C_S64_MIN, C_S64_MIN);                                                   \
        RRHL_OP_DO_MM(OP, C_GARBAGE1, C_GARBAGE2);                                                 \
        RRHL_OP_DO_MM(OP, C_TWOTWOTWOTWO, C_ONEONEONEONE);                                         \
        AtPrintf("\n");                                                                            \
    }

#define RRRHL_OP_DO_III(OP, d, s, t)                                                               \
    SET_U32(rd, d);                                                                                \
    SET_U32(rs, s);                                                                                \
    SET_U32(rt, t);                                                                                \
    SET_HILO(&C_HILO);                                                                             \
    RRRHL(OP, rd, rs, rt);                                                                         \
    GET_HILO(&hilo);                                                                               \
    AtPrintf("  %s %d, %d: ", #OP, (int)LOW32(rs), (int)LOW32(rt));                                \
    PRINT_R(rd, false);                                                                            \
    AtPrintf(" ");                                                                                 \
    PRINT_HILO(&hilo, true);

#define RRRHL_OP_DO_MMM(OP, d, s, t)                                                               \
    SET_M(rd, d);                                                                                  \
    SET_M(rs, s);                                                                                  \
    SET_M(rt, t);                                                                                  \
    SET_HILO(&C_HILO);                                                                             \
    RRRHL(OP, rd, rs, rt);                                                                         \
    GET_HILO(&hilo);                                                                               \
    AtPrintf("  %s %s, %s: ", #OP, #s, #t);                                                        \
    PRINT_R(rd, false);                                                                            \
    AtPrintf(" ");                                                                                 \
    PRINT_HILO(&hilo, true);

#define TEST_RRRHL_FUNC(OP)                                                                        \
    static void test_##OP(void) {                                                                  \
        struct HILOREGS hilo = { 0 };                                                              \
        AtPrintf("%s:\n", #OP);                                                                    \
        RRRHL_OP_DO_III(OP, 0x1337, 0, 0);                                                         \
        RRRHL_OP_DO_III(OP, 0x1337, 0, 1);                                                         \
        RRRHL_OP_DO_III(OP, 0x1337, 1, 0);                                                         \
        RRRHL_OP_DO_III(OP, 0x1337, 1, 1);                                                         \
        RRRHL_OP_DO_III(OP, 0x1337, 2, 2);                                                         \
        RRRHL_OP_DO_III(OP, 0x1337, 53, 2);                                                        \
        RRRHL_OP_DO_III(OP, 0x1337, 53, 0);                                                        \
        RRRHL_OP_DO_III(OP, 0x1337, 0xFFFFFFFF, 1);                                                \
        RRRHL_OP_DO_III(OP, 0x1337, 1, 0xFFFFFFFF);                                                \
        RRRHL_OP_DO_III(OP, 0x1337, 0xFFFFFFFF, 0xFFFFFFFF);                                       \
        RRRHL_OP_DO_III(OP, 0x1337, 0x80000000, 0xFFFFFFFF);                                       \
        RRRHL_OP_DO_III(OP, 0x1337, 0x80000000, 0);                                                \
        RRRHL_OP_DO_III(OP, 0x1337, 0x12341234, 0x56785678);                                       \
        RRRHL_OP_DO_MMM(OP, C_GARBAGE1, C_ZERO, C_ONE);                                            \
        RRRHL_OP_DO_MMM(OP, C_GARBAGE1, C_ONE, C_ONE);                                             \
        RRRHL_OP_DO_MMM(OP, C_GARBAGE1, C_ONE, C_NEGONE);                                          \
        RRRHL_OP_DO_MMM(OP, C_GARBAGE1, C_S16_MAX, C_S16_MAX);                                     \
        RRRHL_OP_DO_MMM(OP, C_GARBAGE1, C_S16_MIN, C_S16_MIN);                                     \
        RRRHL_OP_DO_MMM(OP, C_GARBAGE1, C_S32_MAX, C_S32_MAX);                                     \
        RRRHL_OP_DO_MMM(OP, C_GARBAGE1, C_S32_MIN, C_S32_MIN);                                     \
        RRRHL_OP_DO_MMM(OP, C_GARBAGE1, C_S64_MAX, C_S64_MAX);                                     \
        RRRHL_OP_DO_MMM(OP, C_GARBAGE1, C_S64_MIN, C_S64_MIN);                                     \
        RRRHL_OP_DO_MMM(OP, C_GARBAGE1, C_GARBAGE1, C_GARBAGE2);                                   \
        RRRHL_OP_DO_MMM(OP, C_GARBAGE1, C_TWOTWOTWOTWO, C_ONEONEONEONE);                           \
        SET_M(rd, C_GARBAGE1);                                                                     \
        SET_M(rs, C_GARBAGE1);                                                                     \
        SET_M(rt, C_GARBAGE1);                                                                     \
        ZRRHL(OP, rd, rs, rt);                                                                     \
        AtPrintf("  %s -> $0: ", #OP);                                                             \
        PRINT_R(rd, true);                                                                         \
        AtPrintf("\n");                                                                            \
    }

#define RHL_OP_DO_I(OP, d)                                                                         \
    SET_U32(rd, d);                                                                                \
    SET_HILO(&C_HILO);                                                                             \
    RHL(OP, rd);                                                                                   \
    GET_HILO(&hilo);                                                                               \
    AtPrintf("  %s %d: ", #OP, (int)(u32)(d));                                                     \
    PRINT_R(rd, false);                                                                            \
    AtPrintf(" ");                                                                                 \
    PRINT_HILO(&hilo, true);

#define RHL_OP_DO_M(OP, d)                                                                         \
    SET_M(rd, d);                                                                                  \
    SET_HILO(&C_HILO);                                                                             \
    RHL(OP, rd);                                                                                   \
    GET_HILO(&hilo);                                                                               \
    AtPrintf("  %s %s: ", #OP, #d);                                                                \
    PRINT_R(rd, false);                                                                            \
    AtPrintf(" ");                                                                                 \
    PRINT_HILO(&hilo, true);

#define TEST_RHL_FUNC(OP)                                                                          \
    static void test_##OP(void) {                                                                  \
        struct HILOREGS hilo = { 0 };                                                              \
        AtPrintf("%s:\n", #OP);                                                                    \
        RHL_OP_DO_I(OP, 0);                                                                        \
        RHL_OP_DO_I(OP, 1);                                                                        \
        RHL_OP_DO_I(OP, 2);                                                                        \
        RHL_OP_DO_I(OP, 53);                                                                       \
        RHL_OP_DO_I(OP, 0xFFFFFFFF);                                                               \
        RHL_OP_DO_I(OP, 0x80000000);                                                               \
        RHL_OP_DO_I(OP, 0x12341234);                                                               \
        RHL_OP_DO_M(OP, C_ZERO);                                                                   \
        RHL_OP_DO_M(OP, C_ONE);                                                                    \
        RHL_OP_DO_M(OP, C_NEGONE);                                                                 \
        RHL_OP_DO_M(OP, C_S16_MAX);                                                                \
        RHL_OP_DO_M(OP, C_S16_MIN);                                                                \
        RHL_OP_DO_M(OP, C_S32_MAX);                                                                \
        RHL_OP_DO_M(OP, C_S32_MIN);                                                                \
        RHL_OP_DO_M(OP, C_S64_MAX);                                                                \
        RHL_OP_DO_M(OP, C_S64_MIN);                                                                \
        RHL_OP_DO_M(OP, C_GARBAGE1);                                                               \
        RHL_OP_DO_M(OP, C_TWOTWOTWOTWO);                                                           \
        SET_M(rd, C_GARBAGE1);                                                                     \
        ZHL(OP, rd);                                                                               \
        AtPrintf("  %s -> $0: ", #OP);                                                             \
        PRINT_R(rd, true);                                                                         \
        AtPrintf("\n");                                                                            \
    }

TEST_RRHL_FUNC(div)
TEST_RRHL_FUNC(divu)
TEST_RRHL_FUNC(div1)
TEST_RRHL_FUNC(divu1)
TEST_RRRHL_FUNC(madd)
TEST_RRRHL_FUNC(maddu)
TEST_RRRHL_FUNC(madd1)
TEST_RRRHL_FUNC(maddu1)
TEST_RRRHL_FUNC(mult)
TEST_RRRHL_FUNC(multu)
TEST_RRRHL_FUNC(mult1)
TEST_RRRHL_FUNC(multu1)
TEST_RHL_FUNC(mfhi)
TEST_RHL_FUNC(mflo)
TEST_RHL_FUNC(mthi)
TEST_RHL_FUNC(mtlo)
TEST_RHL_FUNC(mfhi1)
TEST_RHL_FUNC(mflo1)
TEST_RHL_FUNC(mthi1)
TEST_RHL_FUNC(mtlo1)

void AtCpuEeMuldiv(void) {
    AtPrintf("-- TEST BEGIN\n");

    test_div();
    test_divu();
    test_div1();
    test_divu1();
    // madd writes rd's low 64 bits alone and keeps bits 64 to 127, which its first cases print: the
    // console's "madd 0, 0: 00000001 00000001 ..." shows them C_ONEONEONEONE's upper words before
    // madd (divu1's rt left them in the register the suite's build gave madd's rd), so rd starts
    // with them and each line checks they survived
    rd = rt;
    test_madd();
    test_maddu();
    test_madd1();
    test_maddu1();
    test_mult();
    test_multu();
    test_mult1();
    test_multu1();
    test_mfhi();
    test_mflo();
    test_mthi();
    test_mtlo();
    test_mfhi1();
    test_mflo1();
    test_mthi1();
    test_mtlo1();

    AtPrintf("-- TEST END\n");
}
