// SPDX-FileCopyrightText: Copyright 2014 ps2autotests project contributors
// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: ISC

// ps2autotests' tests/cpu/ee_fpu/shared.h (97469ff) in this program's C (docs/Autotests.md, "The
// port"): every asm as the suite wrote it, its templates as macros. The suite's notice is in
// ps2/autotests/LICENSE.md.

#pragma once

#include <stdint.h>
#include <string.h>
#include <tamtypes.h>

#include "../autotests.h"

union FloatBits {
    float f;
    u32 u;
};

[[maybe_unused]] static u32 CF_ZERO[1] = { 0x00000000 };
[[maybe_unused]] static u32 CF_NEGZERO[1] = { 0x80000000 };
[[maybe_unused]] static u32 CF_MAX[1] = { 0x7FFFFFFF };
[[maybe_unused]] static u32 CF_MIN[1] = { 0xFFFFFFFF };
[[maybe_unused]] static u32 CF_MAX_MANTISSA[1] = { 0x3FFFFFFF };
[[maybe_unused]] static u32 CF_MAX_EXP[1] = { 0x7F800001 };
[[maybe_unused]] static u32 CF_MIN_EXP[1] = { 0x00000001 };
[[maybe_unused]] static u32 CF_NEGONE[1] = { 0xBF800000 };
[[maybe_unused]] static u32 CF_ONE[1] = { 0x3F800000 };
[[maybe_unused]] static u32 CF_GARBAGE1[4] = { 0x00001337 };
[[maybe_unused]] static u32 CF_GARBAGE2[4] = { 0xDEADBEEF };

// The suite's SET_U32<i>(fd)
#define SET_U32(fd, i)                                                                             \
    asm volatile("lui $14, %1\n"                                                                   \
                 "ori $14, $14, %2\n"                                                              \
                 "mtc1 $14, %0\n"                                                                  \
                 : "+f"(fd)                                                                        \
                 : "K"(((i) >> 16) & 0xFFFF), "K"((i) & 0xFFFF)                                    \
                 : "$14")

// The suite's SET_M, a float's bits read from memory without a cast's aliasing
#define SET_M(fd, p) memcpy(&(fd), (p), sizeof(float))

[[maybe_unused]] static inline void printFloatString(const union FloatBits *bits) {
    // We want -0.0 and -NAN to show as negative.
    // So, let's just print the sign manually with an absolute value.
    union FloatBits positive = *bits;
    positive.u &= ~0x80000000u;

    char sign = '+';
    if (bits->u & 0x80000000u) {
        sign = '-';
    }

    AtPrintf("%c%0.2f", sign, (double)positive.f);
}

// The suite's PRINT_F(ft, newline). Its asm says it writes memory, which the suite's did not: the
// store is the same, and a newer GCC may otherwise read the word before it
#define PRINT_F(ft, newline)                                                                       \
    do {                                                                                           \
        static union FloatBits result_ = { 0 };                                                    \
        asm volatile("swc1 %0, 0(%1)\n" : : "f"(ft), "r"((u32)(uintptr_t)&result_.f) : "memory"); \
        AtPrintf("%08x/", (unsigned)result_.u);                                                    \
        printFloatString(&result_);                                                                \
        if (newline) {                                                                             \
            AtPrintf("\n");                                                                        \
        }                                                                                          \
    } while (0)

// arithmetic.cpp's and muldiv.cpp's SET_ACC_U32<i>(), SET_ACC_M and PRINT_ACC, the same in both
#define SET_ACC_U32(i)                                                                             \
    do {                                                                                           \
        static const float negz_ = -0.0f;                                                          \
        asm volatile("lui $14, %0\n"                                                               \
                     "ori $14, $14, %1\n"                                                          \
                     "mtc1 $14, $f4\n"                                                             \
                     /* This sets ACC to $f4 + -0.  We use negative to avoid changing $f4 = -0 to  \
                        ACC = +0. */                                                               \
                     "adda.s $f4, %2\n"                                                            \
                     :                                                                             \
                     : "K"(((i) >> 16) & 0xFFFF), "K"((i) & 0xFFFF), "f"(negz_)                    \
                     : "$14", "$f4");                                                               \
    } while (0)

[[maybe_unused]] static inline void SET_ACC_M(void *p) {
    static const float negz = -0.0f;

    asm volatile("lwc1 $f4, 0(%0)\n"
                 // This sets ACC to $f4 + -0.  We use negative to avoid changing $f4 = -0 to ACC = +0.
                 "adda.s $f4, %1\n"
                 :
                 : "r"(p), "f"(negz)
                 : "$f4");
}

// Its store says it writes memory, as PRINT_F's does
[[maybe_unused]] static inline void PRINT_ACC(bool newline) {
    static union FloatBits result = { 0 };
    static const float negz = -0.0f;
    static const float posz = 0.0f;

    asm volatile(
        // To grab ACC, we use madd.s 0, 0 -> fd = ACC + 0 * 0.
        // We use negative zero to avoid changing the sign of ACC (note that it's a multiply, -0 * -0 = +0.)
        "madd.s $f4, %0, %1\n"
        "swc1 $f4, 0(%2)\n"
        :
        : "f"(negz), "f"(posz), "r"((u32)(uintptr_t)&result.f)
        : "$f4", "memory");

    AtPrintf("%08x/", (unsigned)result.u);
    printFloatString(&result);
    if (newline) {
        AtPrintf("\n");
    }
}
