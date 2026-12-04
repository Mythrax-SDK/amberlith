// SPDX-FileCopyrightText: Copyright 2014 ps2autotests project contributors
// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: ISC

// ps2autotests' tests/cpu/ee_simd/funnel.cpp (97469ff) in this program's C (docs/Autotests.md,
// "The port"): each u128 its asm writes a slot (ee_simd.h), in $12 from lq to sq around the suite's
// instructions; its $t6 and $t7 numbered $14 and $15; its templates macros; .set push and pop
// around its .set noreorder. The suite's notice is in ps2/autotests/LICENSE.md.

#include "ee_simd.h"

static alignas(16) u32 C_SHIFT_PATTERN1[4] = { 0x12345678, 0x9ABCDEF0, 0x11223344, 0xDEADBEEF };
static alignas(16) u32 C_SHIFT_PATTERN2[4] = { 0xAABBCCDD, 0x12121212, 0xFFFFFFFF, 0x1337C0DE };

// The suite's SET_SA_I<i>()
#define SET_SA_I(i)                                                                                \
    asm volatile("lui $14, %0\n"                                                                   \
                 "ori $14, $14, %1\n"                                                              \
                 "pcpyld $14, $14, $14\n"                                                          \
                 "mtsa $14\n"                                                                      \
                 :                                                                                 \
                 : "K"(((i) >> 16) & 0xFFFF), "K"((i) & 0xFFFF)                                    \
                 : "$14")

static void SET_SA_M(void *p) {
    asm volatile("ld $14, 0(%0)\n"
                 "sync\n"
                 "nop\n"
                 "mtsa $14\n"
                 :
                 : "r"(p)
                 : "$14");
}

static void PRINT_SA(bool newline) {
    AtReg r = { 0 };
    asm volatile("lq $12, 0(%0)\n"
                 "lui $12, 0x1234\n"
                 "ori $12, $12, 0xABCD\n"
                 "pcpyld $12, $12, $12\n"
                 "mfsa $12\n"
                 "sq $12, 0(%0)\n"
                 :
                 : "r"(r.w)
                 : "$12", "memory");
    PRINT_R(r, newline);
}

static void test_mfsa(void) {
    AtPrintf("mfsa:\n");

    SET_SA_I(0);
    AtPrintf("  mfsa 0: ");
    PRINT_SA(true);

    SET_SA_I(1);
    AtPrintf("  mfsa 1: ");
    PRINT_SA(true);

    SET_SA_I(8);
    AtPrintf("  mfsa 8: ");
    PRINT_SA(true);

    SET_SA_I(16);
    AtPrintf("  mfsa 16: ");
    PRINT_SA(true);

    SET_SA_I(0xFFFF);
    AtPrintf("  mfsa 0xFFFF: ");
    PRINT_SA(true);

    SET_SA_M(C_ZERO);
    AtPrintf("  mfsa C_ZERO: ");
    PRINT_SA(true);

    SET_SA_M(C_S16_MAX);
    AtPrintf("  mfsa C_S16_MAX: ");
    PRINT_SA(true);

    AtPrintf("\n");
}

static void test_mtsa(void) {
    AtPrintf("mtsa:\n");

    // Already largely tested mtsa in mfsa.  Let's test edge cases only.
    AtReg rd = { 0 };
    asm volatile(".set push\n"
                 ".set noreorder\n"
                 ".set nomacro\n"
                 "lq $12, 0(%0)\n"
                 "mtsa $0\n"
                 "lq $14, 0(%1)\n"
                 "sync\n"
                 "nop\n"
                 "ori $15, $0, 1\n"
                 "mtsa $15\n"
                 "qfsrv $12, $14, $14\n"
                 "sq $12, 0(%0)\n"
                 ".set pop\n"
                 :
                 : "r"(rd.w), "r"(C_SHIFT_PATTERN1)
                 : "$12", "$14", "$15", "memory");
    AtPrintf("  mtsa immediately before qfsrv: ");
    PRINT_R(rd, true);

    asm volatile(".set push\n"
                 ".set noreorder\n"
                 ".set nomacro\n"
                 "lq $12, 0(%0)\n"
                 "mtsa $0\n"
                 "lq $14, 0(%1)\n"
                 "sync\n"
                 "nop\n"
                 "ori $15, $0, 1\n"
                 "mtsa $15\n"
                 "nop\n"
                 "nop\n"
                 "nop\n"
                 "qfsrv $12, $14, $14\n"
                 "sq $12, 0(%0)\n"
                 ".set pop\n"
                 :
                 : "r"(rd.w), "r"(C_SHIFT_PATTERN1)
                 : "$12", "$14", "$15", "memory");
    AtPrintf("  mtsa with nops before qfsrv: ");
    PRINT_R(rd, true);

    AtPrintf("\n");
}

static void test_mtsab(void) {
    AtPrintf("mtsab:\n");

    AtReg rd = { 0 };
    asm volatile(".set push\n"
                 ".set noreorder\n"
                 ".set nomacro\n"
                 "lq $12, 0(%0)\n"
                 "mtsa $0\n"
                 "nop\n"
                 "nop\n"
                 "mfsa $12\n"
                 "mtsab $0, 1\n"
                 "sq $12, 0(%0)\n"
                 ".set pop\n"
                 :
                 : "r"(rd.w)
                 : "$12", "$14", "memory");
    AtPrintf("  mtsab next to mfsa: ");
    PRINT_R(rd, false);
    AtPrintf(" (");
    PRINT_SA(false);
    AtPrintf(")\n");

    asm volatile(".set push\n"
                 ".set noreorder\n"
                 ".set nomacro\n"
                 "lq $12, 0(%0)\n"
                 "mtsa $0\n"
                 "nop\n"
                 "nop\n"
                 "mfsa $12\n"
                 "nop\n"
                 "nop\n"
                 "mtsab $0, 1\n"
                 "sq $12, 0(%0)\n"
                 ".set pop\n"
                 :
                 : "r"(rd.w)
                 : "$12", "$14", "memory");
    AtPrintf("  mtsab with space after mfsa: ");
    PRINT_R(rd, false);
    AtPrintf(" (");
    PRINT_SA(false);
    AtPrintf(")\n");

    asm volatile("mtsab $0, 15\n");
    AtPrintf("  mtsab 15: ");
    PRINT_SA(true);

    asm volatile("mtsab $0, 16\n");
    AtPrintf("  mtsab 16: ");
    PRINT_SA(true);

    asm volatile("mtsab $0, 17\n");
    AtPrintf("  mtsab 17: ");
    PRINT_SA(true);

    asm volatile("ori $14, $0, 4\n"
                 "mtsab $14, 1\n"
                 :
                 :
                 : "$14");
    AtPrintf("  mtsab 4 ^ 1: ");
    PRINT_SA(true);

    asm volatile("ori $14, $0, 5\n"
                 "mtsab $14, 1\n"
                 :
                 :
                 : "$14");
    AtPrintf("  mtsab 5 ^ 1: ");
    PRINT_SA(true);

    AtPrintf("\n");
}

static void test_mtsah(void) {
    AtPrintf("mtsah:\n");

    AtReg rd = { 0 };
    asm volatile(".set push\n"
                 ".set noreorder\n"
                 ".set nomacro\n"
                 "lq $12, 0(%0)\n"
                 "mtsa $0\n"
                 "nop\n"
                 "nop\n"
                 "mfsa $12\n"
                 "mtsah $0, 1\n"
                 "sq $12, 0(%0)\n"
                 ".set pop\n"
                 :
                 : "r"(rd.w)
                 : "$12", "$14", "memory");
    AtPrintf("  mtsah next to mfsa: ");
    PRINT_R(rd, false);
    AtPrintf(" (");
    PRINT_SA(false);
    AtPrintf(")\n");

    asm volatile(".set push\n"
                 ".set noreorder\n"
                 ".set nomacro\n"
                 "lq $12, 0(%0)\n"
                 "mtsa $0\n"
                 "nop\n"
                 "nop\n"
                 "mfsa $12\n"
                 "nop\n"
                 "nop\n"
                 "mtsah $0, 1\n"
                 "sq $12, 0(%0)\n"
                 ".set pop\n"
                 :
                 : "r"(rd.w)
                 : "$12", "$14", "memory");
    AtPrintf("  mtsah with space after mfsa: ");
    PRINT_R(rd, false);
    AtPrintf(" (");
    PRINT_SA(false);
    AtPrintf(")\n");

    asm volatile("mtsah $0, 7\n");
    AtPrintf("  mtsah 7: ");
    PRINT_SA(true);

    asm volatile("mtsah $0, 8\n");
    AtPrintf("  mtsah 8: ");
    PRINT_SA(true);

    asm volatile("mtsah $0, 9\n");
    AtPrintf("  mtsah 9: ");
    PRINT_SA(true);

    asm volatile("ori $14, $0, 4\n"
                 "mtsah $14, 1\n"
                 :
                 :
                 : "$14");
    AtPrintf("  mtsah 4 ^ 1: ");
    PRINT_SA(true);

    asm volatile("ori $14, $0, 5\n"
                 "mtsah $14, 1\n"
                 :
                 :
                 : "$14");
    AtPrintf("  mtsah 5 ^ 1: ");
    PRINT_SA(true);

    AtPrintf("\n");
}

#define do_qdsrv_i(i)                                                                              \
    do {                                                                                           \
        AtReg rd = { 0 };                                                                          \
        asm volatile(".set push\n"                                                                 \
                     ".set noreorder\n"                                                            \
                     ".set nomacro\n"                                                              \
                     "lq $12, 0(%0)\n"                                                             \
                     "lq $14, 0(%1)\n"                                                             \
                     "lq $15, 0(%2)\n"                                                             \
                     "sync\n"                                                                      \
                     "mtsab $0, %3\n"                                                              \
                     "nop\n"                                                                       \
                     "nop\n"                                                                       \
                     "nop\n"                                                                       \
                     "qfsrv $12, $14, $15\n"                                                       \
                     "sq $12, 0(%0)\n"                                                             \
                     ".set pop\n"                                                                  \
                     :                                                                             \
                     : "r"(rd.w), "r"(C_SHIFT_PATTERN1), "r"(C_SHIFT_PATTERN2), "i"(i)             \
                     : "$12", "$14", "$15", "memory");                                             \
        AtPrintf("  qdsrv %d: ", i);                                                               \
        PRINT_R(rd, true);                                                                         \
    } while (0)

static void test_qdsrv(void) {
    AtPrintf("qdsrv:\n");

    do_qdsrv_i(0);
    do_qdsrv_i(1);
    do_qdsrv_i(2);
    do_qdsrv_i(3);
    do_qdsrv_i(4);
    do_qdsrv_i(7);
    do_qdsrv_i(8);
    do_qdsrv_i(9);
    do_qdsrv_i(15);
    do_qdsrv_i(16);
    do_qdsrv_i(17);

    AtPrintf("\n");
}

void AtCpuEeSimdFunnel(void) {
    AtPrintf("-- TEST BEGIN\n");

    test_mfsa();
    test_mtsa();
    test_mtsab();
    test_mtsah();
    test_qdsrv();

    AtPrintf("-- TEST END\n");
}
