// SPDX-FileCopyrightText: Copyright 2014 ps2autotests project contributors
// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: ISC

// ps2autotests' tests/cpu/vu0_macro/integer.cpp (97469ff) in this program's C (docs/Autotests.md,
// "The port"): the VU0's memory and its constants there as macros, the quadword copies as lq
// and sq. The suite's notice is in ps2/autotests/LICENSE.md.

#include <string.h>

#include "vu0_macro.h"

#define vu_mem0 ((u32 *)0x11004000)
[[maybe_unused]] static u32 vu_mem0_size = 0x1000;

[[maybe_unused]] static const alignas(16) u32 C_ZERO[4] = {0, 0, 0, 0};
[[maybe_unused]] static const alignas(16) u32 C_S16_MAX[4] = {0x7FFF, 0, 0, 0};
[[maybe_unused]] static const alignas(16) u32 C_S16_MIN[4] = {0xFFFF8000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF};
[[maybe_unused]] static const alignas(16) u32 C_S32_MAX[4] = {0x7FFFFFFF, 0, 0, 0};
[[maybe_unused]] static const alignas(16) u32 C_S32_MIN[4] = {0x80000000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF};
[[maybe_unused]] static const alignas(16) u32 C_S64_MAX[4] = {0xFFFFFFFF, 0x7FFFFFFF, 0, 0 };
[[maybe_unused]] static const alignas(16) u32 C_S64_MIN[4] = {0, 0x80000000, 0xFFFFFFFF, 0xFFFFFFFF};
[[maybe_unused]] static const alignas(16) u32 C_NEGONE[4] = {0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF};
[[maybe_unused]] static const alignas(16) u32 C_ONE[4] = {1, 0, 0, 0};
[[maybe_unused]] static const alignas(16) u32 C_GARBAGE1[4] = {0x1337, 0x1338, 0x1339, 0x133A};
[[maybe_unused]] static const alignas(16) u32 C_GARBAGE2[4] = {0xDEADBEEF, 0xDEADBEEE, 0xDEADBEED, 0xDEADBEEC};

#define CVI_ZERO (vu_mem0 + 0x0000)
#define CVI_S16_MAX (vu_mem0 + 0x0010)
#define CVI_S16_MIN (vu_mem0 + 0x0020)
#define CVI_S32_MAX (vu_mem0 + 0x0030)
#define CVI_S32_MIN (vu_mem0 + 0x0040)
#define CVI_S64_MAX (vu_mem0 + 0x0050)
#define CVI_S64_MIN (vu_mem0 + 0x0060)
#define CVI_NEGONE (vu_mem0 + 0x0070)
#define CVI_ONE (vu_mem0 + 0x0080)
#define CVI_GARBAGE1 (vu_mem0 + 0x0090)
#define CVI_GARBAGE2 (vu_mem0 + 0x00A0)

static void setup_vi_constants(void) {
    AT_COPYQ(CVI_ZERO, C_ZERO);
    AT_COPYQ(CVI_S16_MAX, C_S16_MAX);
    AT_COPYQ(CVI_S16_MIN, C_S16_MIN);
    AT_COPYQ(CVI_S32_MAX, C_S32_MAX);
    AT_COPYQ(CVI_S32_MIN, C_S32_MIN);
    AT_COPYQ(CVI_S64_MAX, C_S64_MAX);
    AT_COPYQ(CVI_S64_MIN, C_S64_MIN);
    AT_COPYQ(CVI_NEGONE, C_NEGONE);
    AT_COPYQ(CVI_ONE, C_ONE);
    AT_COPYQ(CVI_GARBAGE1, C_GARBAGE1);
    AT_COPYQ(CVI_GARBAGE2, C_GARBAGE2);
}

#define SET_VI(reg, i) \
    asm volatile ( \
        "lui $8, %0\n" \
        "ori $8, $8, %1\n" \
        "ctc2 $8, $" #reg "\n" \
        : : "K"(((i) >> 16) & 0xFFFF), "K"((i) & 0xFFFF) : "$8" \
    )
#define SET_VI_M(reg, m, lane) \
    SET_VI(reg, (u16)(((u8 *)m - (u8 *)vu_mem0) / 16)); \
    asm volatile ( \
        "vilwr." #lane " $" #reg ", ($" #reg ")\n" \
        "vnop\n" \
    )

#define PRINT_VI(reg, newline) \
    do { \
        u32 x__printvi; \
        asm volatile ( \
            "cfc2 %0, $" #reg "\n" \
            : "=&r"(x__printvi) \
        ); \
        AtPrintf("%04x", (unsigned)x__printvi); \
        if (newline) { \
            AtPrintf("\n"); \
        } \
    } while (false)

#define VDDD(OP, id, is, it) \
    asm volatile ( \
        #OP " $" #id ", $" #is ", $" #it "\n" \
    )

#define VZDD(OP, id, is, it) \
    asm volatile ( \
        #OP " $vi0, $" #is ", $" #it "\n" \
        "vior $" #id ", $vi0, $vi0\n" \
    )

#define VDDI(OP, id, is, t) \
    asm volatile ( \
        #OP " $" #id ", $" #is ", " #t "\n" \
    )

#define VZDI(OP, id, is, it) \
    asm volatile ( \
        #OP " $vi0, $" #is ", " #it "\n" \
        "vior $" #id ", $vi0, $vi0\n" \
    )

#define VDDD_OP_DO_III(OP, d, s, t) \
    do { \
        struct Vu0Flags flags; \
        Vu0FlagsInit(&flags); \
        SET_VI(vi1, d); \
        SET_VI(vi2, s); \
        SET_VI(vi3, t); \
        VDDD(OP, vi1, vi2, vi3); \
        AtPrintf("  %s %d, %d: ", #OP, (int)(s), (int)(t)); \
        PRINT_VI(vi1, false); \
        Vu0FlagsPrintChanges(&flags, true); \
    } while (false) \

#define VDDD_OP_DO_MMM(OP, d, s, t) \
    do { \
        struct Vu0Flags flags; \
        Vu0FlagsInit(&flags); \
        SET_VI_M(vi1, d, x); \
        SET_VI_M(vi2, s, x); \
        SET_VI_M(vi3, t, x); \
        VDDD(OP, vi1, vi2, vi3); \
        AtPrintf("  %s %s, %s: ", #OP, #s, #t); \
        PRINT_VI(vi1, false); \
        Vu0FlagsPrintChanges(&flags, true); \
    } while (false) \

#define TEST_VDDD_FUNC(OP) \
static void test_##OP(void) { \
    AtPrintf("%s:\n", #OP); \
     \
    VDDD_OP_DO_III(OP, 0x1337, 0, 0); \
    VDDD_OP_DO_III(OP, 0x1337, 0, 1); \
    VDDD_OP_DO_III(OP, 0x1337, 1, 1); \
    VDDD_OP_DO_III(OP, 0x1337, 1, 0); \
    VDDD_OP_DO_III(OP, 0x1337, 2, 2); \
    VDDD_OP_DO_III(OP, 0x1337, 0xFFFFFFFF, 1); \
    VDDD_OP_DO_III(OP, 0x1337, 0xFFFFFFFF, 0xFFFFFFFF); \
    VDDD_OP_DO_III(OP, 0x1337, 0xDEAD, 0xFFFF); \
    VDDD_OP_DO_III(OP, 0x1337, 0xDEAD, 0x0F0F); \
     \
    VDDD_OP_DO_MMM(OP, CVI_GARBAGE1, CVI_ZERO, CVI_ZERO); \
    VDDD_OP_DO_MMM(OP, CVI_GARBAGE1, CVI_ZERO, CVI_ONE); \
    VDDD_OP_DO_MMM(OP, CVI_GARBAGE1, CVI_ONE, CVI_ZERO); \
    VDDD_OP_DO_MMM(OP, CVI_GARBAGE1, CVI_ONE, CVI_ONE); \
    VDDD_OP_DO_MMM(OP, CVI_GARBAGE1, CVI_ONE, CVI_NEGONE); \
    VDDD_OP_DO_MMM(OP, CVI_GARBAGE1, CVI_S16_MAX, CVI_S16_MAX); \
    VDDD_OP_DO_MMM(OP, CVI_GARBAGE1, CVI_S16_MIN, CVI_S16_MIN); \
    VDDD_OP_DO_MMM(OP, CVI_GARBAGE1, CVI_S32_MAX, CVI_S32_MAX); \
    VDDD_OP_DO_MMM(OP, CVI_GARBAGE1, CVI_S32_MIN, CVI_S32_MIN); \
    VDDD_OP_DO_MMM(OP, CVI_GARBAGE1, CVI_S64_MAX, CVI_S64_MAX); \
    VDDD_OP_DO_MMM(OP, CVI_GARBAGE1, CVI_S64_MIN, CVI_S64_MIN); \
    VDDD_OP_DO_MMM(OP, CVI_GARBAGE1, CVI_GARBAGE1, CVI_GARBAGE2); \
    \
    SET_VI(vi1, 0x1337); \
    SET_VI(vi2, 0xDEAD); \
    SET_VI(vi3, 0x7331); \
    VZDD(OP, vi1, vi2, vi3); \
    AtPrintf("  %s -> $0: ", #OP); \
    PRINT_VI(vi1, true); \
    \
    AtPrintf("\n"); \
}

// The suite's VDDI cases call VDDD, and its VDDD tests' $0 case VZDI: each where the other's third
// operand goes, a register in one and an immediate in the other, which GAS 2.4x tells apart by the $
#define VDDI_OP_DO_III(OP, d, s, t) \
    do { \
        struct Vu0Flags flags; \
        Vu0FlagsInit(&flags); \
        SET_VI(vi1, d); \
        SET_VI(vi2, s); \
        VDDI(OP, vi1, vi2, t); \
        AtPrintf("  %s %d, %d: ", #OP, (int)(s), (int)(t)); \
        PRINT_VI(vi1, false); \
        Vu0FlagsPrintChanges(&flags, true); \
    } while (false)

#define VDDI_OP_DO_MMI(OP, d, s, t) \
    do { \
        struct Vu0Flags flags; \
        Vu0FlagsInit(&flags); \
        SET_VI_M(vi1, d, x); \
        SET_VI_M(vi2, s, x); \
        VDDI(OP, vi1, vi2, t); \
        AtPrintf("  %s %s, %s: ", #OP, #s, #t); \
        PRINT_VI(vi1, false); \
        Vu0FlagsPrintChanges(&flags, true); \
    } while (false)

static void test_viaddi(void) {
    AtPrintf("viaddi:\n");

    VDDI_OP_DO_III(viaddi, 0x1337, 0, 0);
    VDDI_OP_DO_III(viaddi, 0x1337, 1, 1);
    VDDI_OP_DO_III(viaddi, 0x1337, 0, 15);
    VDDI_OP_DO_III(viaddi, 0x1337, 0, -16);
    VDDI_OP_DO_III(viaddi, 0x1337, 1233, 1);

    VDDI_OP_DO_MMI(viaddi, CVI_GARBAGE1, CVI_ZERO, 0);
    VDDI_OP_DO_MMI(viaddi, CVI_GARBAGE1, CVI_ZERO, 1);
    VDDI_OP_DO_MMI(viaddi, CVI_GARBAGE1, CVI_ONE, 0);
    VDDI_OP_DO_MMI(viaddi, CVI_GARBAGE1, CVI_ONE, 1);
    VDDI_OP_DO_MMI(viaddi, CVI_GARBAGE1, CVI_ONE, -1);
    VDDI_OP_DO_MMI(viaddi, CVI_GARBAGE1, CVI_S16_MAX, 15);
    VDDI_OP_DO_MMI(viaddi, CVI_GARBAGE1, CVI_S16_MIN, -16);
    VDDI_OP_DO_MMI(viaddi, CVI_GARBAGE1, CVI_S32_MAX, 15);
    VDDI_OP_DO_MMI(viaddi, CVI_GARBAGE1, CVI_S32_MIN, -16);
    VDDI_OP_DO_MMI(viaddi, CVI_GARBAGE1, CVI_S64_MAX, 15);
    VDDI_OP_DO_MMI(viaddi, CVI_GARBAGE1, CVI_S64_MIN, -15);
    VDDI_OP_DO_MMI(viaddi, CVI_GARBAGE1, CVI_GARBAGE1, 3);

    SET_VI_M(vi1, CVI_GARBAGE1, y);
    SET_VI_M(vi2, CVI_GARBAGE1, z);
    VZDI(viaddi, vi1, vi2, 4);
    AtPrintf("  viaddi -> $0: ");
    PRINT_VI(vi1, true);

    AtPrintf("\n");
}

TEST_VDDD_FUNC(viadd)
TEST_VDDD_FUNC(viand)
TEST_VDDD_FUNC(vior)
TEST_VDDD_FUNC(visub)

void AtCpuVu0MacroInteger(void) {
    AtPrintf("-- TEST BEGIN\n");

    setup_vi_constants();

    test_viadd();
    test_viaddi();
    test_viand();
    test_vior();
    test_visub();

    AtPrintf("-- TEST END\n");
}
