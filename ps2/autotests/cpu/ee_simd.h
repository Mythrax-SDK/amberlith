// SPDX-FileCopyrightText: Copyright 2014 ps2autotests project contributors
// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: ISC

// ps2autotests' tests/cpu/ee_simd/shared.h (97469ff) in this program's C (docs/Autotests.md, "The
// port"), and the register forms its programs share: their u128 registers slots (ee.h says why),
// rd, rs and rt in $12, $13 and $14 around the suite's instruction. The suite's notice is in
// ps2/autotests/LICENSE.md.

#pragma once

#include <stdint.h>
#include <string.h>
#include <tamtypes.h>

#include "../autotests.h"
#include "reg.h"

[[maybe_unused]] static alignas(16) u32 C_ZERO[4] = { 0, 0, 0, 0 };
[[maybe_unused]] static alignas(16) u32 C_S16_MAX[4] = { 0x7FFF, 0, 0, 0 };
[[maybe_unused]] static alignas(16) u32 C_S16_MIN[4] = { 0xFFFF8000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF };
[[maybe_unused]] static alignas(16) u32 C_S32_MAX[4] = { 0x7FFFFFFF, 0, 0, 0 };
[[maybe_unused]] static alignas(16) u32 C_S32_MIN[4] = { 0x80000000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF };
[[maybe_unused]] static alignas(16) u32 C_S64_MAX[4] = { 0xFFFFFFFF, 0x7FFFFFFF, 0, 0 };
[[maybe_unused]] static alignas(16) u32 C_S64_MIN[4] = { 0, 0x80000000, 0xFFFFFFFF, 0xFFFFFFFF };
[[maybe_unused]] static alignas(16) u32 C_NEGONE[4] = { 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF };
[[maybe_unused]] static alignas(16) u32 C_ONE[4] = { 1, 0, 0, 0 };
[[maybe_unused]] static alignas(16) u32 C_GARBAGE1[4] = { 0x1337, 0x1338, 0x1339, 0x133A };
[[maybe_unused]] static alignas(16) u32 C_GARBAGE2[4] = { 0xDEADBEEF, 0xDEADBEEE, 0xDEADBEED, 0xDEADBEEC };
[[maybe_unused]] static alignas(16) u32 C_P_S8_A[4] = { 0x80808080, 0xFFFFFFFF, 0x12345678, 0x7F7F7F7F };
[[maybe_unused]] static alignas(16) u32 C_P_S8_B[4] = { 0x80FF127F, 0xFF807F34, 0x567F80FF, 0x7F78FF80 };
[[maybe_unused]] static alignas(16) u32 C_P_S16_A[4] = { 0x80008000, 0xFFFFFFFF, 0x12345678, 0x7FFF7FFF };
[[maybe_unused]] static alignas(16) u32 C_P_S16_B[4] = { 0x8000FFFF, 0x12347FFF, 0xFFFF8000, 0x7FFF5678 };
[[maybe_unused]] static alignas(16) u32 C_P_S32_A[4] = { 0x80000000, 0xFFFFFFFF, 0x12345678, 0x7FFFFFFF };
[[maybe_unused]] static alignas(16) u32 C_P_S32_B[4] = { 0xFFFFFFFF, 0x80000000, 0x7FFFFFFF, 0x12345678 };
[[maybe_unused]] static alignas(16) u32 C_P_S32_C[4] = { 0x80000000, 0xFFFFFFFF, 0x12345678, 0x7FFFFFFF };
[[maybe_unused]] static alignas(16) u32 C_P_S32_D[4] = { 0x7FFFFFFF, 0x12345678, 0xFFFFFFFF, 0x80000000 };
[[maybe_unused]] static alignas(16) u32 C_P_S32_E[4] = { 0x00000000, 0x7FFFFFFF, 0xFFFFFFFF, 0x80000000 };
[[maybe_unused]] static alignas(16) u32 C_P_S32_F[4] = { 0xFFFFFFFF, 0x80000000, 0x00000000, 0x7FFFFFFF };

// The suite's SET_U32<i>(rd): lui and ori, then pcpyld puts the 64 bits in both halves
#define SET_U32(rd, i)                                                                             \
    asm volatile("lq $12, 0(%0)\n"                                                                 \
                 "lui $12, %1\n"                                                                   \
                 "ori $12, $12, %2\n"                                                              \
                 "pcpyld $12, $12, $12\n"                                                          \
                 "sq $12, 0(%0)\n"                                                                 \
                 :                                                                                 \
                 : "r"((rd).w), "K"(((i) >> 16) & 0xFFFF), "K"((i) & 0xFFFF)                       \
                 : "$12", "memory")

// The suite's SET_M(rd, p): the 128 bits at p
#define SET_M(rd, p) memcpy((rd).w, (p), sizeof((rd).w))

#define LOW32(r) ((r).w[0])

#define AT_REGS(rd, rs, rt) "r"((rd).w), "r"((rs).w), "r"((rt).w)
#define AT_LOAD3 "lq $12, 0(%0)\n" "lq $13, 0(%1)\n" "lq $14, 0(%2)\n"

// The suite's RRR_##OP, ZRR_##OP, RR_##OP, ZR_##OP, RRI_##OP<i> and ZRI_##OP<i>: its $0 forms clear
// the register with por
#define RRR(OP, rd, rs, rt)                                                                        \
    asm volatile(AT_LOAD3 #OP " $12, $13, $14\n"                                                   \
                              "sq $12, 0(%0)\n"                                                    \
                 :                                                                                 \
                 : AT_REGS(rd, rs, rt)                                                             \
                 : "$12", "$13", "$14", "memory")
#define ZRR(OP, rd, rs, rt)                                                                        \
    asm volatile(AT_LOAD3 #OP " $0, $13, $14\n"                                                    \
                              "por $12, $0, $0\n"                                                  \
                              "sq $12, 0(%0)\n"                                                    \
                 :                                                                                 \
                 : AT_REGS(rd, rs, rt)                                                             \
                 : "$12", "$13", "$14", "memory")
#define RR(OP, rd, rs)                                                                             \
    asm volatile("lq $12, 0(%0)\n"                                                                 \
                 "lq $13, 0(%1)\n" #OP " $12, $13\n"                                               \
                 "sq $12, 0(%0)\n"                                                                 \
                 :                                                                                 \
                 : "r"((rd).w), "r"((rs).w)                                                        \
                 : "$12", "$13", "memory")
#define ZR(OP, rd, rs)                                                                             \
    asm volatile("lq $12, 0(%0)\n"                                                                 \
                 "lq $13, 0(%1)\n" #OP " $0, $13\n"                                                \
                 "por $12, $0, $0\n"                                                               \
                 "sq $12, 0(%0)\n"                                                                 \
                 :                                                                                 \
                 : "r"((rd).w), "r"((rs).w)                                                        \
                 : "$12", "$13", "memory")
#define RRI(OP, rd, rs, i)                                                                         \
    asm volatile("lq $12, 0(%0)\n"                                                                 \
                 "lq $13, 0(%1)\n" #OP " $12, $13, %2\n"                                           \
                 "sq $12, 0(%0)\n"                                                                 \
                 :                                                                                 \
                 : "r"((rd).w), "r"((rs).w), "i"(i)                                                \
                 : "$12", "$13", "memory")
#define ZRI(OP, rd, rs, i)                                                                         \
    asm volatile("lq $12, 0(%0)\n"                                                                 \
                 "lq $13, 0(%1)\n" #OP " $0, $13, %2\n"                                            \
                 "por $12, $0, $0\n"                                                               \
                 "sq $12, 0(%0)\n"                                                                 \
                 :                                                                                 \
                 : "r"((rd).w), "r"((rs).w), "i"(i)                                                \
                 : "$12", "$13", "memory")
