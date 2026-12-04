// SPDX-FileCopyrightText: Copyright 2014 ps2autotests project contributors
// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: ISC

// ps2autotests' tests/cpu/ee_fpu/convert.cpp (97469ff) in this program's C (docs/Autotests.md,
// "The port"). The suite's notice is in ps2/autotests/LICENSE.md.

#include "ee_fpu.h"

#define FF_OP_FUNC(OP, IDENT)                                                                      \
    static inline void FF_##IDENT(float *fd, const float *fs) {                                    \
        asm volatile(OP " %0, %1\n" : "+f"(*fd) : "f"(*fs));                                       \
    }

#define FF_OP_DO_II(OP, IDENT, d, s)                                                               \
    SET_U32(fd, d);                                                                                \
    SET_U32(fs, s);                                                                                \
    FF_##IDENT(&fd, &fs);                                                                          \
    AtPrintf("  %s ", OP);                                                                         \
    PRINT_F(fs, false);                                                                            \
    AtPrintf(": ");                                                                                \
    PRINT_F(fd, true);

#define FF_OP_DO_MM(OP, IDENT, d, s)                                                               \
    SET_M(fd, d);                                                                                  \
    SET_M(fs, s);                                                                                  \
    FF_##IDENT(&fd, &fs);                                                                          \
    AtPrintf("  %s %s: ", OP, #s);                                                                 \
    PRINT_F(fd, true);

#define TEST_FF_FUNC(OP, IDENT)                                                                    \
    FF_OP_FUNC(OP, IDENT)                                                                          \
    static void test_##IDENT(void) {                                                               \
        float fd = 0.0f, fs = 0.0f;                                                                \
                                                                                                   \
        AtPrintf("%s:\n", OP);                                                                     \
                                                                                                   \
        FF_OP_DO_II(OP, IDENT, 0x1337, 0x00000000);                                                \
        FF_OP_DO_II(OP, IDENT, 0x1337, 0x80000000);                                                \
        FF_OP_DO_II(OP, IDENT, 0x1337, 0x3F800000);                                                \
        FF_OP_DO_II(OP, IDENT, 0x1337, 0x40000000);                                                \
        FF_OP_DO_II(OP, IDENT, 0x1337, 0x40400000);                                                \
        FF_OP_DO_II(OP, IDENT, 0x1337, 0x7FFFFFFF);                                                \
        FF_OP_DO_II(OP, IDENT, 0x1337, 0xFFFFFFFF);                                                \
        FF_OP_DO_II(OP, IDENT, 0x1337, 0x7F800000);                                                \
        FF_OP_DO_II(OP, IDENT, 0x1337, 0xFF800000);                                                \
        FF_OP_DO_II(OP, IDENT, 0x1337, 0x00000005);                                                \
        FF_OP_DO_II(OP, IDENT, 0x1337, 0x0000FFFF);                                                \
        FF_OP_DO_II(OP, IDENT, 0x1337, 0x4F000000);                                                \
        FF_OP_DO_II(OP, IDENT, 0x1337, 0xCF000000);                                                \
        FF_OP_DO_II(OP, IDENT, 0x1337, 0x4EFFFFFF);                                                \
        FF_OP_DO_II(OP, IDENT, 0x1337, 0xCEFFFFFF);                                                \
        FF_OP_DO_II(OP, IDENT, 0x1337, 0x3FBEB852);                                                \
        FF_OP_DO_II(OP, IDENT, 0x1337, 0x3FC00000);                                                \
        FF_OP_DO_II(OP, IDENT, 0x1337, 0x3FC147AE);                                                \
        FF_OP_DO_II(OP, IDENT, 0x1337, 0xBFBEB852);                                                \
        FF_OP_DO_II(OP, IDENT, 0x1337, 0xBFC00000);                                                \
        FF_OP_DO_II(OP, IDENT, 0x1337, 0xBFC147AE);                                                \
        FF_OP_DO_MM(OP, IDENT, CF_GARBAGE1, CF_ZERO);                                              \
        FF_OP_DO_MM(OP, IDENT, CF_GARBAGE1, CF_NEGZERO);                                           \
        FF_OP_DO_MM(OP, IDENT, CF_GARBAGE1, CF_ONE);                                               \
        FF_OP_DO_MM(OP, IDENT, CF_GARBAGE1, CF_NEGONE);                                            \
        FF_OP_DO_MM(OP, IDENT, CF_GARBAGE1, CF_MAX_MANTISSA);                                      \
        FF_OP_DO_MM(OP, IDENT, CF_GARBAGE1, CF_MAX_EXP);                                           \
        FF_OP_DO_MM(OP, IDENT, CF_GARBAGE1, CF_MIN_EXP);                                           \
        FF_OP_DO_MM(OP, IDENT, CF_GARBAGE1, CF_MAX);                                               \
        FF_OP_DO_MM(OP, IDENT, CF_GARBAGE1, CF_MIN);                                               \
        FF_OP_DO_MM(OP, IDENT, CF_GARBAGE1, CF_GARBAGE1);                                          \
        FF_OP_DO_MM(OP, IDENT, CF_GARBAGE1, CF_GARBAGE2);                                          \
                                                                                                   \
        AtPrintf("\n");                                                                            \
    }

TEST_FF_FUNC("cvt.w.s", cvtws)
TEST_FF_FUNC("cvt.s.w", cvtsw)

void AtCpuEeFpuConvert(void) {
    AtPrintf("-- TEST BEGIN\n");

    test_cvtws();
    test_cvtsw();

    AtPrintf("-- TEST END\n");
}
