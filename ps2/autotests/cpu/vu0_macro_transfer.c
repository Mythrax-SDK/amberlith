// SPDX-FileCopyrightText: Copyright 2014 ps2autotests project contributors
// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: ISC

// ps2autotests' tests/cpu/vu0_macro/transfer.cpp (97469ff) in this program's C (docs/Autotests.md,
// "The port"): its u128 registers slots (ee.h says why), loaded into $12 with lq before the suite's
// instructions and stored back with sq after them; the o32 $t0 and $t6 numbered $8 and $14; a VI
// register $vi1 where the suite's GAS took vi01, its name printed as the suite printed it. The
// suite's notice is in ps2/autotests/LICENSE.md.

#include <stdio.h>
#include <string.h>

#include "vu0_macro.h"

static alignas(16) u32 CF_PATTERN[3][4] = {
    { 0x45678123, 0x9ABCDEF0, 0xDEADBEEF, 0xC0DE1337 },
    { 0x23456789, 0xABCDEF01, 0xBEEFDEAD, 0xC0DEC0DE },
    { 0x8899AABB, 0xCCDDEEFF, 0x00112233, 0x44556677 },
};

static AtReg WRITE_BUFFER[3];

#define LOADF(OP, res, address, offset)                                                            \
    asm volatile("lq $12, 0(%0)\n"                                                                 \
                 "qmtc2 $12, $vf1\n" #OP " $vf1, %2(%1)\n"                                         \
                 "qmfc2 $12, $vf1\n"                                                               \
                 "sync\n"                                                                          \
                 "sq $12, 0(%0)\n"                                                                 \
                 :                                                                                 \
                 : "r"((res).w), "r"(address), "i"(offset)                                         \
                 : "$12", "memory")

#define STOREF(OP, val, address, offset)                                                           \
    asm volatile("lq $12, 0(%0)\n"                                                                 \
                 "qmtc2 $12, $vf1\n" #OP " $vf1, %2(%1)\n"                                         \
                 "sync\n"                                                                          \
                 :                                                                                 \
                 : "r"((val).w), "r"(address), "i"(offset)                                         \
                 : "$12", "memory")

// The suite's SET_U128(f, t): t, then its low 64 bits in both halves
#define SET_U128(f, t)                                                                             \
    do {                                                                                           \
        (f) = (AtReg){ .w = { (u32)(t), 0, 0, 0 } };                                               \
        asm volatile("lq $12, 0(%0)\n"                                                             \
                     "dsll32 $14, $12, 0\n"                                                        \
                     "or $14, $14, $12\n"                                                          \
                     "pcpyld $12, $14, $14\n"                                                      \
                     "sq $12, 0(%0)\n"                                                             \
                     :                                                                             \
                     : "r"((f).w)                                                                  \
                     : "$12", "$14", "memory");                                                    \
    } while (false)

#define TEST_CTC2(name, reg)                                                                             \
    do {                                                                                           \
        u32 x__printvi;                                                                            \
        asm volatile("addiu $8, $0, -1\n"                                                          \
                     "vnop\n"                                                                      \
                     "ctc2 $8, $" #reg "\n"                                                         \
                     "vnop\n"                                                                      \
                     "cfc2 %0, $" #reg "\n"                                                         \
                     "sync\n"                                                                      \
                     : "=r"(x__printvi)                                                            \
                     :                                                                             \
                     : "$8");                                                                      \
        AtPrintf("ctc2 -> " #name ": %08x\n", (unsigned)x__printvi);                                \
    } while (false)

static void test_cfc2(void) {
    AtReg vi21 = { 0 };
    // Prepare tests (move ~0 in vi21)
    asm volatile("addiu $8, $0, -1\n"
                 "vnop\n"
                 "ctc2 $8, $vi21\n"
                 :
                 :
                 : "$8");
    SET_U128(vi21, 0x12345678);
    asm volatile("lq $12, 0(%0)\n"
                 "vnop\n"
                 "cfc2 $12, $vi21\n"
                 "sync\n"
                 "sq $12, 0(%0)\n"
                 :
                 : "r"(vi21.w)
                 : "$12", "memory");
    AtPrintf("cfc2: ");
    PRINT_R(vi21, true);

    asm volatile("lq $12, 0(%0)\n"
                 "vnop\n"
                 "cfc2 $0, $vi21\n"
                 "sync\n"
                 "por $12, $0, $0\n"
                 "sq $12, 0(%0)\n"
                 :
                 : "r"(vi21.w)
                 : "$12", "memory");
    AtPrintf("cfc2 -> $0: ");
    PRINT_R(vi21, true);
}

static void test_ctc2(void) {
    TEST_CTC2(vi00, vi0);
    TEST_CTC2(vi01, vi1);
    // Assuming the same for vi02 -> vi15
    TEST_CTC2(vi16, vi16); // Status flag
    TEST_CTC2(vi17, vi17); // MAC flag
    TEST_CTC2(vi18, vi18); // Clipping flag
    TEST_CTC2(vi19, vi19); // Reserved
    TEST_CTC2(vi20, vi20); // R
    TEST_CTC2(vi21, vi21); // I
    TEST_CTC2(vi22, vi22); // Q
    TEST_CTC2(vi23, vi23); // Reserved
    TEST_CTC2(vi24, vi24); // Reserved
    TEST_CTC2(vi25, vi25); // Reserved
    // TEST_CTC2(vi26, vi26);    //TPC - Not printed because it always changes
    TEST_CTC2(vi27, vi27); // CMSAR0
    TEST_CTC2(vi28, vi28); // FBRST
    TEST_CTC2(vi29, vi29); // VPU-STAT
    // TEST_CTC2(vi30, vi30);    //Reserved - Not printed because it always changes
    TEST_CTC2(vi31, vi31); // CMSAR1
}

static void test_cfc2_tpc(void) {
    // Setup a dummy microprogram in VU0 memory to test TPC register value
    u32 *const vu0_micro = (u32 *const)0x11000000;
    static const u32 size = 0x100;
    memset(vu0_micro, 0, size);
    // Write E bit before the end
    vu0_micro[(size - 0x14) / 4] = 0x40000000;

    u32 tpc = 0;
    asm volatile("vcallms 0\n"
                 "vnop\n"
                 "cfc2.i $0, $vi1\n"
                 "cfc2 %0, $vi26\n"
                 "sync\n"
                 : "+&r"(tpc)
                 :
                 : "memory");
    AtPrintf("TPC's value after executing VU subroutine: %08x\n", (unsigned)tpc);
}

static void test_qmfc2(void) {
    AtReg vf = { 0 };
    SET_U128(vf, 0x12345678);
    asm volatile("lq $12, 0(%0)\n"
                 "vnop\n"
                 "qmfc2 $12, $vf0\n"
                 "sync\n"
                 "sq $12, 0(%0)\n"
                 :
                 : "r"(vf.w)
                 : "$12", "memory");
    AtPrintf("qmfc2: ");
    PRINT_R(vf, true);

    asm volatile("lq $12, 0(%0)\n"
                 "vnop\n"
                 "qmfc2 $0, $vf0\n"
                 "sync\n"
                 "por $12, $0, $0\n"
                 "sq $12, 0(%0)\n"
                 :
                 : "r"(vf.w)
                 : "$12", "memory");
    AtPrintf("qmfc2 -> $0: ");
    PRINT_R(vf, true);
}

static void test_qmtc2(void) {
    AtReg vf = { 0 };
    SET_U128(vf, 0x12345678);
    asm volatile("lq $12, 0(%0)\n"
                 "vnop\n"
                 "qmtc2 $12, $vf1\n"
                 "vnop\n"
                 "qmfc2 $12, $vf1\n"
                 "sync\n"
                 "sq $12, 0(%0)\n"
                 :
                 : "r"(vf.w)
                 : "$12", "memory");
    AtPrintf("qmtc2: ");
    PRINT_R(vf, true);

    SET_U128(vf, 0x12345678);
    asm volatile("lq $12, 0(%0)\n"
                 "vnop\n"
                 "qmtc2 $12, $vf0\n"
                 "vnop\n"
                 "qmfc2 $12, $vf0\n"
                 "sync\n"
                 "sq $12, 0(%0)\n"
                 :
                 : "r"(vf.w)
                 : "$12", "memory");
    AtPrintf("qmtc2 -> $vf0: ");
    PRINT_R(vf, true);
}

#define LOADF_OP_DO_I(OP, t, s)                                                                    \
    {                                                                                              \
        AtReg vf;                                                                                  \
        SET_U128(vf, t);                                                                           \
        LOADF(OP, vf, CF_PATTERN[1], s);                                                           \
        AtPrintf("  %s %+d: ", #OP, (int)(u32)(s));                                                \
        PRINT_R(vf, true);                                                                         \
    }

#define STOREF_OP_DO_I(OP, t, s)                                                                   \
    {                                                                                              \
        AtReg vf;                                                                                  \
        memcpy(WRITE_BUFFER, CF_PATTERN, sizeof(WRITE_BUFFER));                                    \
        SET_U128(vf, t);                                                                           \
        STOREF(OP, vf, &WRITE_BUFFER[1], s);                                                       \
        AtPrintf("  %s %+d: ", #OP, (int)(u32)(s));                                                \
        PRINT_R(WRITE_BUFFER[1 + (s) / 16], true);                                                 \
    }

static void test_lqc2(void) {
    AtPrintf("lqc2:\n");

    LOADF_OP_DO_I(lqc2, 0x01234567, 0)
    LOADF_OP_DO_I(lqc2, 0x01234567, 16)
    LOADF_OP_DO_I(lqc2, 0x01234567, -16)

    {
        const void *address = CF_PATTERN;
        AtReg vf = { 0 };
        asm volatile("lq $12, 0(%0)\n"
                     "lqc2 $vf0, 0(%1)\n"
                     "vnop\n"
                     "qmfc2 $12, $vf0\n"
                     "sync\n"
                     "sq $12, 0(%0)\n"
                     :
                     : "r"(vf.w), "r"(address)
                     : "$12", "memory");
        AtPrintf("  lqc2 -> $vf0: ");
        PRINT_R(vf, true);
    }

    AtPrintf("\n");
}

static void test_sqc2(void) {
    AtPrintf("sqc2:\n");

    STOREF_OP_DO_I(sqc2, 0x01234567, 0)
    STOREF_OP_DO_I(sqc2, 0x89ABCDEF, 16)
    STOREF_OP_DO_I(sqc2, 0x76543210, -16)

    AtPrintf("\n");
}

void AtCpuVu0MacroTransfer(void) {
    AtPrintf("-- TEST BEGIN\n");

    test_lqc2();
    test_sqc2();

    test_cfc2();
    test_cfc2_tpc();
    test_ctc2();

    test_qmfc2();
    test_qmtc2();

    AtPrintf("-- TEST END\n");
}
