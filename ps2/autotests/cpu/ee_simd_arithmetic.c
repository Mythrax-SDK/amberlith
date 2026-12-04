// SPDX-FileCopyrightText: Copyright 2014 ps2autotests project contributors
// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: ISC

// ps2autotests' tests/cpu/ee_simd/arithmetic.cpp (97469ff) in this program's C (docs/Autotests.md,
// "The port"), its registers slots (ee_simd.h). The suite's notice is in ps2/autotests/LICENSE.md.

#include "ee_simd.h"

// The suite's rd, rs and rt, kept from case to case as its registers were
static AtReg rd, rs, rt;



#define RRR_OP_DO_III(OP, d, s, t) \
    SET_U32(rd, d); SET_U32(rs, s); SET_U32(rt, t); \
    RRR(OP, rd, rs, rt); \
    AtPrintf("  %s %d, %d: ", #OP, (int)LOW32(rs), (int)LOW32(rt)); PRINT_R(rd, true);

#define RRR_OP_DO_MMM(OP, d, s, t) \
    SET_M(rd, d); SET_M(rs, s); SET_M(rt, t); \
    RRR(OP, rd, rs, rt); \
    AtPrintf("  %s %s, %s: ", #OP, #s, #t); PRINT_R(rd, true);

#define TEST_RRR_FUNC(OP) \
static void test_##OP(void) { \
     \
    AtPrintf("%s:\n", #OP); \
     \
    RRR_OP_DO_III(OP, 0x1337, 0, 0); \
    RRR_OP_DO_III(OP, 0x1337, 0, 1); \
    RRR_OP_DO_III(OP, 0x1337, 1, 1); \
    RRR_OP_DO_III(OP, 0x1337, 1, 0); \
    RRR_OP_DO_III(OP, 0x1337, 2, 2); \
    RRR_OP_DO_III(OP, 0x1337, 0xFFFFFFFF, 1); \
    RRR_OP_DO_III(OP, 0x1337, 0xFFFFFFFF, 0xFFFFFFFF); \
     \
    RRR_OP_DO_MMM(OP, C_GARBAGE1, C_ZERO, C_ZERO); \
    RRR_OP_DO_MMM(OP, C_GARBAGE1, C_ZERO, C_ONE); \
    RRR_OP_DO_MMM(OP, C_GARBAGE1, C_ONE, C_ZERO); \
    RRR_OP_DO_MMM(OP, C_GARBAGE1, C_ONE, C_ONE); \
    RRR_OP_DO_MMM(OP, C_GARBAGE1, C_ONE, C_NEGONE); \
    RRR_OP_DO_MMM(OP, C_GARBAGE1, C_S16_MAX, C_S16_MAX); \
    RRR_OP_DO_MMM(OP, C_GARBAGE1, C_S16_MIN, C_S16_MIN); \
    RRR_OP_DO_MMM(OP, C_GARBAGE1, C_S32_MAX, C_S32_MAX); \
    RRR_OP_DO_MMM(OP, C_GARBAGE1, C_S32_MIN, C_S32_MIN); \
    RRR_OP_DO_MMM(OP, C_GARBAGE1, C_S64_MAX, C_S64_MAX); \
    RRR_OP_DO_MMM(OP, C_GARBAGE1, C_S64_MIN, C_S64_MIN); \
    RRR_OP_DO_MMM(OP, C_GARBAGE1, C_GARBAGE1, C_GARBAGE2); \
    RRR_OP_DO_MMM(OP, C_GARBAGE1, C_P_S8_A, C_P_S8_B); \
    RRR_OP_DO_MMM(OP, C_GARBAGE1, C_P_S16_A, C_P_S16_B); \
    RRR_OP_DO_MMM(OP, C_GARBAGE1, C_P_S32_A, C_P_S32_B); \
    RRR_OP_DO_MMM(OP, C_GARBAGE1, C_P_S32_B, C_P_S32_A); \
    RRR_OP_DO_MMM(OP, C_GARBAGE1, C_P_S32_C, C_P_S32_D); \
    RRR_OP_DO_MMM(OP, C_GARBAGE1, C_P_S32_D, C_P_S32_C); \
    RRR_OP_DO_MMM(OP, C_GARBAGE1, C_P_S32_E, C_P_S32_F); \
    RRR_OP_DO_MMM(OP, C_GARBAGE1, C_P_S32_F, C_P_S32_E); \
    \
    SET_M(rd, C_GARBAGE1); SET_M(rs, C_GARBAGE1); SET_M(rt, C_GARBAGE1); \
    ZRR(OP, rd, rs, rt); \
    AtPrintf("  %s -> $0: ", #OP); PRINT_R(rd, true); \
    AtPrintf("\n"); \
}

#define RR_OP_DO_II(OP, d, s) \
    SET_U32(rd, d); SET_U32(rs, s); \
    RR(OP, rd, rs); \
    AtPrintf("  %s %d: ", #OP, (int)LOW32(rs)); PRINT_R(rd, true);

#define RR_OP_DO_MM(OP, d, s) \
    SET_M(rd, d); SET_M(rs, s); \
    RR(OP, rd, rs); \
    AtPrintf("  %s %s: ", #OP, #s); PRINT_R(rd, true);

#define TEST_RR_FUNC(OP) \
static void test_##OP(void) { \
     \
    AtPrintf("%s:\n", #OP); \
     \
    RR_OP_DO_II(OP, 0x1337, 0); \
    RR_OP_DO_II(OP, 0x1337, 0); \
    RR_OP_DO_II(OP, 0x1337, 1); \
    RR_OP_DO_II(OP, 0x1337, 1); \
    RR_OP_DO_II(OP, 0x1337, 2); \
    RR_OP_DO_II(OP, 0x1337, 0xFFFFFFFF); \
    RR_OP_DO_II(OP, 0x1337, 0xFFFFFFFF); \
     \
    RR_OP_DO_MM(OP, C_GARBAGE1, C_ZERO); \
    RR_OP_DO_MM(OP, C_GARBAGE1, C_ZERO); \
    RR_OP_DO_MM(OP, C_GARBAGE1, C_ONE); \
    RR_OP_DO_MM(OP, C_GARBAGE1, C_ONE); \
    RR_OP_DO_MM(OP, C_GARBAGE1, C_ONE); \
    RR_OP_DO_MM(OP, C_GARBAGE1, C_S16_MAX); \
    RR_OP_DO_MM(OP, C_GARBAGE1, C_S16_MIN); \
    RR_OP_DO_MM(OP, C_GARBAGE1, C_S32_MAX); \
    RR_OP_DO_MM(OP, C_GARBAGE1, C_S32_MIN); \
    RR_OP_DO_MM(OP, C_GARBAGE1, C_S64_MAX); \
    RR_OP_DO_MM(OP, C_GARBAGE1, C_S64_MIN); \
    RR_OP_DO_MM(OP, C_GARBAGE1, C_GARBAGE1); \
    RR_OP_DO_MM(OP, C_GARBAGE1, C_P_S8_A); \
    RR_OP_DO_MM(OP, C_GARBAGE1, C_P_S16_A); \
    RR_OP_DO_MM(OP, C_GARBAGE1, C_P_S32_A); \
    RR_OP_DO_MM(OP, C_GARBAGE1, C_P_S32_E); \
    \
    SET_M(rd, C_GARBAGE1); SET_M(rs, C_GARBAGE1); \
    ZR(OP, rd, rs); \
    AtPrintf("  %s -> $0: ", #OP); PRINT_R(rd, true); \
    AtPrintf("\n"); \
}

TEST_RR_FUNC(pabsh)
TEST_RR_FUNC(pabsw)
TEST_RRR_FUNC(paddb)
TEST_RRR_FUNC(paddh)
TEST_RRR_FUNC(paddsb)
TEST_RRR_FUNC(paddsh)
TEST_RRR_FUNC(paddsw)
TEST_RRR_FUNC(paddub)
TEST_RRR_FUNC(padduh)
TEST_RRR_FUNC(padduw)
TEST_RRR_FUNC(paddw)
TEST_RRR_FUNC(padsbh)
TEST_RRR_FUNC(pmaxh)
TEST_RRR_FUNC(pmaxw)
TEST_RRR_FUNC(pminh)
TEST_RRR_FUNC(pminw)
TEST_RRR_FUNC(psubb)
TEST_RRR_FUNC(psubh)
TEST_RRR_FUNC(psubsb)
TEST_RRR_FUNC(psubsh)
TEST_RRR_FUNC(psubsw)
TEST_RRR_FUNC(psubub)
TEST_RRR_FUNC(psubuh)
TEST_RRR_FUNC(psubuw)
TEST_RRR_FUNC(psubw)

void AtCpuEeSimdArithmetic(void) {
    AtPrintf("-- TEST BEGIN\n");

    test_pabsh();
    test_pabsw();
    test_paddb();
    test_paddh();
    test_paddsb();
    test_paddsh();
    test_paddsw();
    test_paddub();
    test_padduh();
    test_padduw();
    test_paddw();
    test_padsbh();
    test_pmaxh();
    test_pmaxw();
    test_pminh();
    test_pminw();
    test_psubb();
    test_psubh();
    test_psubsb();
    test_psubsh();
    test_psubsw();
    test_psubub();
    test_psubuh();
    test_psubuw();
    test_psubw();

    AtPrintf("-- TEST END\n");
}
