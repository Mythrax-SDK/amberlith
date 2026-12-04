// SPDX-FileCopyrightText: Copyright 2014 ps2autotests project contributors
// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: ISC

// ps2autotests' tests/cpu/ee_fpu/transfer.cpp (97469ff) in this program's C (docs/Autotests.md,
// "The port"): its u128 registers slots, as ee.h's, loaded into $12 with lq before the suite's
// instructions and stored back with sq after them. The suite's notice is in
// ps2/autotests/LICENSE.md.

#include <string.h>

#include "ee_fpu.h"
#include "reg.h"

static float CF_PATTERN[3][4] = {
    { 0x45678123, 0x9ABCDEF0, 0xDEADBEEF, 0xC0DE1337 },
    { 0x23456789, 0xABCDEF01, 0xBEEFDEAD, 0xC0DEC0DE },
    { 0x8899AABB, 0xCCDDEEFF, 0x00112233, 0x44556677 },
};

#define LOADF(OP, res, address, offset)                                                            \
    asm volatile(#OP " %0, %2(%1)\n"                                                               \
                 "sync\n"                                                                          \
                 : "+&f"(res)                                                                      \
                 : "r"(address), "i"(offset)                                                       \
                 : "memory")

#define STOREF(OP, val, address, offset)                                                           \
    asm volatile(#OP " %0, %2(%1)\n"                                                               \
                 "sync\n"                                                                          \
                 :                                                                                 \
                 : "f"(val), "r"(address), "i"(offset)                                             \
                 : "memory")

static inline void PRINT_MF(const void *m, bool newline) {
    union FloatBits result;
    memcpy(&result, m, sizeof(result));

    AtPrintf("%08x/", (unsigned)result.u);
    printFloatString(&result);
    if (newline) {
        AtPrintf("\n");
    }
}

#define LOADF_OP_DO_I(OP, t, s)                                                                    \
    SET_U32(ft, t);                                                                                \
    LOADF(OP, ft, CF_PATTERN[1], s);                                                               \
    AtPrintf("  %s %+d: ", #OP, (int)(u32)(s));                                                    \
    PRINT_F(ft, true);

#define LOADF_OP_DO_M(OP, t, s)                                                                    \
    SET_M(ft, t);                                                                                  \
    LOADF(OP, ft, CF_PATTERN[1], s);                                                               \
    AtPrintf("  %s +%d: ", #OP, (int)(u32)(s));                                                    \
    PRINT_F(ft, true);

static void test_lwc1(void) {
    float ft = 0.0f;
    SET_M(ft, CF_GARBAGE1);

    AtPrintf("%s:\n", "lwc1");

    LOADF_OP_DO_I(lwc1, 0x3F800001, 0);
    LOADF_OP_DO_I(lwc1, 0x3F800001, 4);
    LOADF_OP_DO_I(lwc1, 0x3F800001, -4);

    LOADF_OP_DO_M(lwc1, CF_GARBAGE1, 0);
    LOADF_OP_DO_M(lwc1, CF_GARBAGE1, 4);
    LOADF_OP_DO_M(lwc1, CF_GARBAGE1, -4);

    AtPrintf("\n");
}

#define STOREF_OP_DO_I(OP, t, s)                                                                   \
    memcpy(buffer, CF_PATTERN, sizeof(buffer));                                                    \
    SET_U32(ft, t);                                                                                \
    STOREF(OP, ft, &buffer[1], s);                                                                 \
    AtPrintf("  %s %+d: ", #OP, (int)(u32)(s));                                                    \
    PRINT_MF(&buffer[1 + (s) / 4], true);

#define STOREF_OP_DO_M(OP, t, s)                                                                   \
    memcpy(buffer, CF_PATTERN, sizeof(buffer));                                                    \
    SET_M(ft, t);                                                                                  \
    STOREF(OP, ft, &buffer[1], s);                                                                 \
    AtPrintf("  %s +%d: ", #OP, (int)(u32)(s));                                                    \
    PRINT_MF(&buffer[1 + (s) / 4], true);

static void test_swc1(void) {
    float buffer[3];
    float ft = 0.0f;
    SET_M(ft, CF_GARBAGE1);

    AtPrintf("%s:\n", "swc1");

    STOREF_OP_DO_I(swc1, 0x3F800001, 0);
    STOREF_OP_DO_I(swc1, 0x3F800001, 4);
    STOREF_OP_DO_I(swc1, 0x3F800001, -4);

    STOREF_OP_DO_M(swc1, CF_GARBAGE1, 0);
    STOREF_OP_DO_M(swc1, CF_GARBAGE1, 4);
    STOREF_OP_DO_M(swc1, CF_GARBAGE1, -4);

    AtPrintf("\n");
}

// The suite's register u128 set to a 32-bit value: its low word, the rest zero
static AtReg Reg(u32 low) {
    AtReg r = { .w = { low, 0, 0, 0 } };
    return r;
}

static void test_cfc1(void) {
    // Seems like 64-bit constants (ULL) compose incorrectly.
    // Compiler bug?  Oh well, let's build it manually.
    AtReg fcr31 = Reg(0x12345678);
    asm volatile("lq $12, 0(%0)\n"
                 "dsll32 $14, $12, 0\n"
                 "or $14, $14, $12\n"
                 "pcpyld $12, $14, $14\n"
                 "cfc1 $12, $31\n"
                 "sync\n"
                 "sq $12, 0(%0)\n"
                 :
                 : "r"(fcr31.w)
                 : "$12", "$14", "memory");

    AtPrintf("cfc1: ");
    PRINT_R(fcr31, true);

    asm volatile("lq $12, 0(%0)\n"
                 "cfc1 $0, $31\n"
                 "sync\n"
                 "por $12, $0, $0\n"
                 "sq $12, 0(%0)\n"
                 :
                 : "r"(fcr31.w)
                 : "$12", "$14", "memory");

    AtPrintf("cfc1 -> $0: ");
    PRINT_R(fcr31, true);
}

static void test_ctc1(void) {
    // Seems like 64-bit constants (ULL) compose incorrectly.
    // Compiler bug?  Oh well, let's build it manually.
    AtReg fcr31 = Reg(0xFFFFFFFF);
    asm volatile("lq $12, 0(%0)\n"
                 "dsll32 $14, $12, 0\n"
                 "or $14, $14, $12\n"
                 "pcpyld $12, $14, $14\n"
                 "ctc1 $12, $31\n"
                 "sync\n"
                 "cfc1 $12, $31\n"
                 "sync\n"
                 "sq $12, 0(%0)\n"
                 :
                 : "r"(fcr31.w)
                 : "$12", "$14", "memory");

    AtPrintf("ctc1: ");
    PRINT_R(fcr31, true);
}

static void test_mfc1(void) {
    float f = -1.0f;
    AtReg r = Reg(0x80F0000F);
    asm volatile("lq $12, 0(%0)\n"
                 "dsll32 $14, $12, 0\n"
                 "or $14, $14, $12\n"
                 "pcpyld $12, $14, $14\n"
                 "mfc1 $12, %1\n"
                 "sync\n"
                 "sq $12, 0(%0)\n"
                 :
                 : "r"(r.w), "f"(f)
                 : "$12", "$14", "memory");

    AtPrintf("mfc1 negative: ");
    PRINT_R(r, true);

    f = 1.0f;
    r = Reg(0x00F0000F);
    asm volatile("lq $12, 0(%0)\n"
                 "dsll32 $14, $12, 0\n"
                 "or $14, $14, $12\n"
                 "pcpyld $12, $14, $14\n"
                 "mfc1 $12, %1\n"
                 "sync\n"
                 "sq $12, 0(%0)\n"
                 :
                 : "r"(r.w), "f"(f)
                 : "$12", "$14", "memory");

    AtPrintf("mfc1 positive: ");
    PRINT_R(r, true);

    asm volatile("lq $12, 0(%0)\n"
                 "mfc1 $0, %1\n"
                 "sync\n"
                 "por $12, $0, $0\n"
                 "sq $12, 0(%0)\n"
                 :
                 : "r"(r.w), "f"(f)
                 : "$12", "$14", "memory");

    AtPrintf("mfc1 -> $0: ");
    PRINT_R(r, true);
}

static void test_mtc1(void) {
    float f = 1.0f;
    AtReg r = Reg(0x80F0000F);
    asm volatile("lq $12, 0(%1)\n"
                 "dsll32 $14, $12, 0\n"
                 "or $14, $14, $12\n"
                 "pcpyld $12, $14, $14\n"
                 "mtc1 $12, %0\n"
                 "sync\n"
                 : "+&f"(f)
                 : "r"(r.w)
                 : "$12", "$14", "memory");

    AtPrintf("mtc1 negative: ");
    PRINT_F(f, true);

    f = 1.0f;
    r = Reg(0x00F0000F);

    asm volatile("lq $12, 0(%1)\n"
                 "lui $14, 0xFFFF\n"
                 "ori $14, $14, 0xFFFF\n"
                 "dsll32 $14, $14, 0\n"
                 "or $14, $14, $12\n"
                 "pcpyld $12, $14, $14\n"
                 "mtc1 $12, %0\n"
                 "sync\n"
                 : "+&f"(f)
                 : "r"(r.w)
                 : "$12", "$14", "memory");

    AtPrintf("mtc1 positive: ");
    PRINT_F(f, true);
}

void AtCpuEeFpuTransfer(void) {
    AtPrintf("-- TEST BEGIN\n");

    test_lwc1();
    test_swc1();

    test_cfc1();
    test_ctc1();

    test_mfc1();
    test_mtc1();

    AtPrintf("-- TEST END\n");
}
