// SPDX-FileCopyrightText: Copyright 2014 ps2autotests project contributors
// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: ISC

// ps2autotests' tests/cpu/ee_simd/muldiv.cpp (97469ff) in this program's C (docs/Autotests.md,
// "The port"), its registers slots (ee_simd.h). The suite's notice is in ps2/autotests/LICENSE.md.

#include "ee_simd.h"

struct HILOREGS {
    u64 hi;
    u64 lo;
    u64 hi1;
    u64 lo1;
};

// The suite's rd, rs and rt, kept from case to case as its registers were
static AtReg rd, rs, rt;

#define AT_SET ".set push\n" ".set noreorder\n" ".set nomacro\n"

// The suite's RRHL_##OP, RRRHL_##OP, ZRRHL_##OP, RHL_##IDENT and ZHL_##IDENT (the last two take the
// mnemonic as its string, "pmfhl.lw")
#define RRHL(OP, rs, rt)                                                                           \
    asm volatile(AT_SET "lq $13, 0(%0)\n"                                                          \
                        "lq $14, 0(%1)\n" #OP " $13, $14\n"                                        \
                        ".set pop\n"                                                               \
                 :                                                                                 \
                 : "r"((rs).w), "r"((rt).w)                                                        \
                 : "$13", "$14")
#define RRRHL(OP, rd, rs, rt)                                                                      \
    asm volatile(AT_SET AT_LOAD3 #OP " $12, $13, $14\n"                                            \
                                     "sq $12, 0(%0)\n"                                             \
                                     ".set pop\n"                                                  \
                 :                                                                                 \
                 : AT_REGS(rd, rs, rt)                                                             \
                 : "$12", "$13", "$14", "memory")
#define ZRRHL(OP, rd, rs, rt)                                                                      \
    asm volatile(AT_SET AT_LOAD3 #OP " $0, $13, $14\n"                                             \
                                     "por $12, $0, $0\n"                                           \
                                     "sq $12, 0(%0)\n"                                             \
                                     ".set pop\n"                                                  \
                 :                                                                                 \
                 : AT_REGS(rd, rs, rt)                                                             \
                 : "$12", "$13", "$14", "memory")
#define RHL(OP, rd)                                                                                \
    asm volatile(AT_SET "lq $12, 0(%0)\n" OP " $12\n"                                              \
                                             "sq $12, 0(%0)\n"                                     \
                                             ".set pop\n"                                          \
                 :                                                                                 \
                 : "r"((rd).w)                                                                     \
                 : "$12", "memory")
#define ZHL(OP, rd)                                                                                \
    asm volatile(AT_SET "lq $12, 0(%0)\n" OP " $0\n"                                               \
                                             "por $12, $0, $0\n"                                   \
                                             "sq $12, 0(%0)\n"                                     \
                                             ".set pop\n"                                          \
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



[[maybe_unused]] static alignas(16) struct HILOREGS C_HILO = {0x0123456789ABCDEF, 0x123456789ABCDEF0, 0x23456789ABCDEF01, 0x456789ABCDEF0123};
[[maybe_unused]] static alignas(16) struct HILOREGS C_HILO_ZERO = {0x0000000000000000, 0x0000000000000000, 0x0000000000000000, 0x0000000000000000};
[[maybe_unused]] static alignas(16) struct HILOREGS C_HILO_PATTERN = {0x0000000000000000, 0x0000000010001234, 0x0000000000000000, 0x00000000F000ABCD};

[[maybe_unused]] static alignas(16) u32 C_ONEONEONEONE[4] = {1, 1, 1, 1};
[[maybe_unused]] static alignas(16) u32 C_TWOTWOTWOTWO[4] = {2, 2, 2, 2};







#define RRHL_OP_DO_II(OP, s, t) \
    SET_U32(rs, s); SET_U32(rt, t); \
    SET_HILO(&C_HILO); \
    RRHL(OP, rs, rt); \
    GET_HILO(&hilo); \
    AtPrintf("  %s %d, %d: ", #OP, (int)LOW32(rs), (int)LOW32(rt)); PRINT_HILO(&hilo, true);

#define RRHL_OP_DO_MM(OP, s, t) \
    SET_M(rs, s); SET_M(rt, t); \
    SET_HILO(&C_HILO); \
    RRHL(OP, rs, rt); \
    GET_HILO(&hilo); \
    AtPrintf("  %s %s, %s: ", #OP, #s, #t); PRINT_HILO(&hilo, true);

#define TEST_RRHL_FUNC(OP) \
static void test_##OP(void) { \
    struct HILOREGS hilo = { 0 }; \
     \
    AtPrintf("%s:\n", #OP); \
     \
    RRHL_OP_DO_II(OP, 0, 0); \
    RRHL_OP_DO_II(OP, 0, 1); \
    RRHL_OP_DO_II(OP, 1, 0); \
    RRHL_OP_DO_II(OP, 1, 1); \
    RRHL_OP_DO_II(OP, 2, 2); \
    RRHL_OP_DO_II(OP, 53, 2); \
    RRHL_OP_DO_II(OP, 53, 0); \
    RRHL_OP_DO_II(OP, 0xFFFFFFFF, 1); \
    RRHL_OP_DO_II(OP, 1, 0xFFFFFFFF); \
    RRHL_OP_DO_II(OP, 0xFFFFFFFF, 0); \
    RRHL_OP_DO_II(OP, 0xFFFFFFCB, 0); \
    RRHL_OP_DO_II(OP, 0xFFFFFFFF, 0xFFFFFFFF); \
    RRHL_OP_DO_II(OP, 0x80000000, 0xFFFFFFFF); \
    RRHL_OP_DO_II(OP, 0x80000000, 0); \
    RRHL_OP_DO_II(OP, 0x12341234, 0x56785678); \
     \
    RRHL_OP_DO_MM(OP, C_ZERO, C_ONE); \
    RRHL_OP_DO_MM(OP, C_ONE, C_ONE); \
    RRHL_OP_DO_MM(OP, C_ONE, C_NEGONE); \
    RRHL_OP_DO_MM(OP, C_S16_MAX, C_S16_MAX); \
    RRHL_OP_DO_MM(OP, C_S16_MIN, C_S16_MIN); \
    RRHL_OP_DO_MM(OP, C_S32_MAX, C_S32_MAX); \
    RRHL_OP_DO_MM(OP, C_S32_MIN, C_S32_MIN); \
    RRHL_OP_DO_MM(OP, C_S64_MAX, C_S64_MAX); \
    RRHL_OP_DO_MM(OP, C_S64_MIN, C_S64_MIN); \
    RRHL_OP_DO_MM(OP, C_GARBAGE1, C_GARBAGE2); \
    RRHL_OP_DO_MM(OP, C_TWOTWOTWOTWO, C_ONEONEONEONE); \
    RRHL_OP_DO_MM(OP, C_P_S8_A, C_P_S8_B); \
    RRHL_OP_DO_MM(OP, C_P_S16_A, C_P_S16_B); \
    RRHL_OP_DO_MM(OP, C_P_S32_A, C_P_S32_B); \
    RRHL_OP_DO_MM(OP, C_P_S32_B, C_P_S32_A); \
    RRHL_OP_DO_MM(OP, C_P_S32_C, C_P_S32_D); \
    RRHL_OP_DO_MM(OP, C_P_S32_D, C_P_S32_C); \
    RRHL_OP_DO_MM(OP, C_P_S32_E, C_P_S32_F); \
    RRHL_OP_DO_MM(OP, C_P_S32_F, C_P_S32_E); \
    \
    AtPrintf("\n"); \
}

#define RRRHL_OP_DO_III(OP, d, s, t) \
    SET_U32(rd, d); SET_U32(rs, s); SET_U32(rt, t); \
    SET_HILO(&C_HILO); \
    RRRHL(OP, rd, rs, rt); \
    GET_HILO(&hilo); \
    AtPrintf("  %s %d, %d: ", #OP, (int)LOW32(rs), (int)LOW32(rt)); PRINT_R(rd, false); AtPrintf(" "); PRINT_HILO(&hilo, true);

#define RRRHL_OP_DO_MMM(OP, d, s, t) \
    SET_M(rd, d); SET_M(rs, s); SET_M(rt, t); \
    SET_HILO(&C_HILO); \
    RRRHL(OP, rd, rs, rt); \
    GET_HILO(&hilo); \
    AtPrintf("  %s %s, %s: ", #OP, #s, #t); PRINT_R(rd, false); AtPrintf(" "); PRINT_HILO(&hilo, true);

#define TEST_RRRHL_FUNC(OP) \
static void test_##OP(void) { \
    struct HILOREGS hilo = { 0 }; \
     \
    AtPrintf("%s:\n", #OP); \
     \
    RRRHL_OP_DO_III(OP, 0x1337, 0, 0); \
    RRRHL_OP_DO_III(OP, 0x1337, 0, 1); \
    RRRHL_OP_DO_III(OP, 0x1337, 1, 0); \
    RRRHL_OP_DO_III(OP, 0x1337, 1, 1); \
    RRRHL_OP_DO_III(OP, 0x1337, 2, 2); \
    RRRHL_OP_DO_III(OP, 0x1337, 53, 2); \
    RRRHL_OP_DO_III(OP, 0x1337, 53, 0); \
    RRRHL_OP_DO_III(OP, 0x1337, 0xFFFFFFFF, 1); \
    RRRHL_OP_DO_III(OP, 0x1337, 1, 0xFFFFFFFF); \
    RRRHL_OP_DO_III(OP, 0x1337, 0xFFFFFFFF, 0xFFFFFFFF); \
    RRRHL_OP_DO_III(OP, 0x1337, 0x80000000, 0xFFFFFFFF); \
    RRRHL_OP_DO_III(OP, 0x1337, 0x80000000, 0); \
    RRRHL_OP_DO_III(OP, 0x1337, 0x12341234, 0x56785678); \
     \
    RRRHL_OP_DO_MMM(OP, C_GARBAGE1, C_ZERO, C_ONE); \
    RRRHL_OP_DO_MMM(OP, C_GARBAGE1, C_ONE, C_ONE); \
    RRRHL_OP_DO_MMM(OP, C_GARBAGE1, C_ONE, C_NEGONE); \
    RRRHL_OP_DO_MMM(OP, C_GARBAGE1, C_S16_MAX, C_S16_MAX); \
    RRRHL_OP_DO_MMM(OP, C_GARBAGE1, C_S16_MIN, C_S16_MIN); \
    RRRHL_OP_DO_MMM(OP, C_GARBAGE1, C_S32_MAX, C_S32_MAX); \
    RRRHL_OP_DO_MMM(OP, C_GARBAGE1, C_S32_MIN, C_S32_MIN); \
    RRRHL_OP_DO_MMM(OP, C_GARBAGE1, C_S64_MAX, C_S64_MAX); \
    RRRHL_OP_DO_MMM(OP, C_GARBAGE1, C_S64_MIN, C_S64_MIN); \
    RRRHL_OP_DO_MMM(OP, C_GARBAGE1, C_GARBAGE1, C_GARBAGE2); \
    RRRHL_OP_DO_MMM(OP, C_GARBAGE1, C_TWOTWOTWOTWO, C_ONEONEONEONE); \
    RRRHL_OP_DO_MMM(OP, C_GARBAGE1, C_P_S8_A, C_P_S8_B); \
    RRRHL_OP_DO_MMM(OP, C_GARBAGE1, C_P_S16_A, C_P_S16_B); \
    RRRHL_OP_DO_MMM(OP, C_GARBAGE1, C_P_S32_A, C_P_S32_B); \
    RRRHL_OP_DO_MMM(OP, C_GARBAGE1, C_P_S32_B, C_P_S32_A); \
    RRRHL_OP_DO_MMM(OP, C_GARBAGE1, C_P_S32_C, C_P_S32_D); \
    RRRHL_OP_DO_MMM(OP, C_GARBAGE1, C_P_S32_D, C_P_S32_C); \
    RRRHL_OP_DO_MMM(OP, C_GARBAGE1, C_P_S32_E, C_P_S32_F); \
    RRRHL_OP_DO_MMM(OP, C_GARBAGE1, C_P_S32_F, C_P_S32_E); \
    \
    SET_M(rd, C_GARBAGE1); SET_M(rs, C_GARBAGE1); SET_M(rt, C_GARBAGE1); \
    ZRRHL(OP, rd, rs, rt); \
    AtPrintf("  %s -> $0: ", #OP); PRINT_R(rd, true); \
    AtPrintf("\n"); \
}

#define RHL_OP_DO_I(OP, IDENT, hl, d) \
    SET_U32(rd, d); \
    SET_HILO(&hl); \
    RHL(OP, rd); \
    GET_HILO(&hilo); \
    AtPrintf("  %s %d (%s): ", OP, (u32)d, #hl); PRINT_R(rd, false); AtPrintf(" "); PRINT_HILO(&hilo, true);

#define RHL_OP_DO_M(OP, IDENT, hl, d) \
    SET_M(rd, d); \
    SET_HILO(&hl); \
    RHL(OP, rd); \
    GET_HILO(&hilo); \
    AtPrintf("  %s %s (%s): ", OP, #d, #hl); PRINT_R(rd, false); AtPrintf(" "); PRINT_HILO(&hilo, true);

#define TEST_RHL_FUNC(OP, IDENT) \
static void test_##IDENT(void) { \
    struct HILOREGS hilo = { 0 }; \
     \
    AtPrintf("%s:\n", OP); \
     \
    RHL_OP_DO_I(OP, IDENT, C_HILO, 0); \
    RHL_OP_DO_I(OP, IDENT, C_HILO, 1); \
    RHL_OP_DO_I(OP, IDENT, C_HILO, 2); \
    RHL_OP_DO_I(OP, IDENT, C_HILO, 53); \
    RHL_OP_DO_I(OP, IDENT, C_HILO, 0xFFFFFFFF); \
    RHL_OP_DO_I(OP, IDENT, C_HILO, 0x80000000); \
    RHL_OP_DO_I(OP, IDENT, C_HILO, 0x12341234); \
    RHL_OP_DO_I(OP, IDENT, C_HILO_ZERO, 0x00000000); \
    RHL_OP_DO_I(OP, IDENT, C_HILO_ZERO, 0x12341234); \
    RHL_OP_DO_I(OP, IDENT, C_HILO_ZERO, 0xFFFFFFFF); \
    RHL_OP_DO_I(OP, IDENT, C_HILO_PATTERN, 0x00000000); \
    RHL_OP_DO_I(OP, IDENT, C_HILO_PATTERN, 0x12341234); \
    RHL_OP_DO_I(OP, IDENT, C_HILO_PATTERN, 0xFFFFFFFF); \
     \
    RHL_OP_DO_M(OP, IDENT, C_HILO, C_ZERO); \
    RHL_OP_DO_M(OP, IDENT, C_HILO, C_ONE); \
    RHL_OP_DO_M(OP, IDENT, C_HILO, C_NEGONE); \
    RHL_OP_DO_M(OP, IDENT, C_HILO, C_S16_MAX); \
    RHL_OP_DO_M(OP, IDENT, C_HILO, C_S16_MIN); \
    RHL_OP_DO_M(OP, IDENT, C_HILO, C_S32_MAX); \
    RHL_OP_DO_M(OP, IDENT, C_HILO, C_S32_MIN); \
    RHL_OP_DO_M(OP, IDENT, C_HILO, C_S64_MAX); \
    RHL_OP_DO_M(OP, IDENT, C_HILO, C_S64_MIN); \
    RHL_OP_DO_M(OP, IDENT, C_HILO, C_GARBAGE1); \
    RHL_OP_DO_M(OP, IDENT, C_HILO, C_TWOTWOTWOTWO); \
    RHL_OP_DO_M(OP, IDENT, C_HILO, C_P_S8_A); \
    RHL_OP_DO_M(OP, IDENT, C_HILO, C_P_S16_A); \
    RHL_OP_DO_M(OP, IDENT, C_HILO, C_P_S32_A); \
    RHL_OP_DO_M(OP, IDENT, C_HILO, C_P_S32_E); \
    \
    SET_M(rd, C_GARBAGE1); \
    ZHL(OP, rd); \
    AtPrintf("  %s -> $0: ", OP); PRINT_R(rd, true); \
    AtPrintf("\n"); \
}

TEST_RRHL_FUNC(pdivbw)
TEST_RRHL_FUNC(pdivuw)
TEST_RRHL_FUNC(pdivw)

TEST_RRRHL_FUNC(phmadh)
TEST_RRRHL_FUNC(phmsbh)
TEST_RRRHL_FUNC(pmaddh)
TEST_RRRHL_FUNC(pmadduw)
TEST_RRRHL_FUNC(pmaddw)
TEST_RRRHL_FUNC(pmsubh)
TEST_RRRHL_FUNC(pmsubw)
TEST_RRRHL_FUNC(pmulth)
TEST_RRRHL_FUNC(pmultuw)
TEST_RRRHL_FUNC(pmultw)

TEST_RHL_FUNC("pmfhi", pmfhi)
TEST_RHL_FUNC("pmfhl.lh", pmfhl_lh)
TEST_RHL_FUNC("pmfhl.lw", pmfhl_lw)
TEST_RHL_FUNC("pmfhl.sh", pmfhl_sh)
TEST_RHL_FUNC("pmfhl.slw", pmfhl_slw)
TEST_RHL_FUNC("pmfhl.uw", pmfhl_uw)
TEST_RHL_FUNC("pmflo", pmflo)
TEST_RHL_FUNC("pmthi", pmthi)
TEST_RHL_FUNC("pmthl.lw", pmthl_lw)
TEST_RHL_FUNC("pmtlo", pmtlo)

void AtCpuEeSimdMuldiv(void) {
    AtPrintf("-- TEST BEGIN\n");

    test_pdivbw();
    test_pdivuw();
    test_pdivw();

    test_phmadh();
    test_phmsbh();
    test_pmaddh();
    test_pmadduw();
    test_pmaddw();
    test_pmsubh();
    test_pmsubw();
    test_pmulth();
    test_pmultuw();
    test_pmultw();

    test_pmfhi();
    test_pmfhl_lh();
    test_pmfhl_lw();
    test_pmfhl_sh();
    test_pmfhl_slw();
    test_pmfhl_uw();
    test_pmflo();
    test_pmthi();
    test_pmthl_lw();
    test_pmtlo();

    AtPrintf("-- TEST END\n");
}
