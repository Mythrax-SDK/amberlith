// SPDX-FileCopyrightText: Copyright 2014 ps2autotests project contributors
// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: ISC

// ps2autotests' tests/cpu/ee/shared.h (97469ff) in this program's C (docs/Autotests.md, "The
// port"). The suite's notice is in ps2/autotests/LICENSE.md.
//
// The suite holds its operands in `register u128` variables, which GCC 3.2 kept in one 128-bit GPR
// each and GCC 15 does not: here each is a 16-byte slot (AtReg), loaded into a GPR with lq before
// the suite's instruction and stored back with sq after it, the instruction itself as the suite
// wrote it. A slot keeps its upper 64 bits from one asm to the next, as the register kept them in
// the suite's build, where an instruction of 64 bits wrote the lower half alone; the console's
// outputs show them carried from one case to the next (cpu/ee/alu.expected's "addu -> $0").
// The GPRs the asm uses are $12 to $14, temporaries in the n32 ABI.

#pragma once

#include <stdint.h>
#include <string.h>
#include <tamtypes.h>

#include "../autotests.h"

typedef struct {
    alignas(16) u32 w[4];
} AtReg;

alignas(16) [[maybe_unused]] static u32 C_ZERO[4] = { 0, 0, 0, 0 };
alignas(16) [[maybe_unused]] static u32 C_S16_MAX[4] = { 0x7FFF, 0, 0, 0 };
alignas(16) [[maybe_unused]] static u32 C_S16_MIN[4] = { 0xFFFF8000, 0xFFFFFFFF, 0xFFFFFFFF,
                                                         0xFFFFFFFF };
alignas(16) [[maybe_unused]] static u32 C_S32_MAX[4] = { 0x7FFFFFFF, 0, 0, 0 };
alignas(16) [[maybe_unused]] static u32 C_S32_MIN[4] = { 0x80000000, 0xFFFFFFFF, 0xFFFFFFFF,
                                                         0xFFFFFFFF };
alignas(16) [[maybe_unused]] static u32 C_S64_MAX[4] = { 0xFFFFFFFF, 0x7FFFFFFF, 0, 0 };
alignas(16) [[maybe_unused]] static u32 C_S64_MIN[4] = { 0, 0x80000000, 0xFFFFFFFF, 0xFFFFFFFF };
alignas(16) [[maybe_unused]] static u32 C_NEGONE[4] = { 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
                                                        0xFFFFFFFF };
alignas(16) [[maybe_unused]] static u32 C_ONE[4] = { 1, 0, 0, 0 };
alignas(16) [[maybe_unused]] static u32 C_GARBAGE1[4] = { 0x1337, 0x1338, 0x1339, 0x133A };
alignas(16) [[maybe_unused]] static u32 C_GARBAGE2[4] = { 0xDEADBEEF, 0xDEADBEEE, 0xDEADBEED,
                                                          0xDEADBEEC };

// The suite's SET_U32<i>(rd): lui and ori on the register, its upper 64 bits kept
#define SET_U32(rd, i)                                                                             \
    asm volatile("lq $12, 0(%0)\n"                                                                 \
                 "lui $12, %1\n"                                                                   \
                 "ori $12, $12, %2\n"                                                              \
                 "sq $12, 0(%0)\n"                                                                 \
                 :                                                                                 \
                 : "r"((rd).w), "K"(((i) >> 16) & 0xFFFF), "K"((i) & 0xFFFF)                       \
                 : "$12", "memory")

// The suite's SET_M(rd, p): the 128 bits at p
#define SET_M(rd, p) memcpy((rd).w, (p), sizeof((rd).w))

// The suite's PRINT_R(rt, newline)
#define PRINT_R(rt, newline)                                                                       \
    do {                                                                                           \
        AtPrintf("%08x %08x %08x %08x", (unsigned)(rt).w[3], (unsigned)(rt).w[2],                  \
                 (unsigned)(rt).w[1], (unsigned)(rt).w[0]);                                        \
        if (newline) {                                                                             \
            AtPrintf("\n");                                                                        \
        }                                                                                          \
    } while (0)

// A u128 read as the suite's (u32) casts read one: its lowest word
#define LOW32(r) ((r).w[0])

// The suite's register-to-register forms (alu.cpp's RRR, RRI and RI and their $0 twins ZRR, ZRI
// and ZI): rd, rs and rt in $12, $13 and $14, the instruction as the suite wrote it
#define AT_REGS(rd, rs, rt) "r"((rd).w), "r"((rs).w), "r"((rt).w)
#define AT_LOAD3 "lq $12, 0(%0)\n" "lq $13, 0(%1)\n" "lq $14, 0(%2)\n"

#define RRR(OP, rd, rs, rt)                                                                        \
    asm volatile(AT_LOAD3 #OP " $12, $13, $14\n"                                                   \
                              "sq $12, 0(%0)\n"                                                    \
                 :                                                                                 \
                 : AT_REGS(rd, rs, rt)                                                             \
                 : "$12", "$13", "$14", "memory")
#define ZRR(OP, rd, rs, rt)                                                                        \
    asm volatile(AT_LOAD3 #OP " $0, $13, $14\n"                                                    \
                              "ori $12, $0, 0\n"                                                   \
                              "sq $12, 0(%0)\n"                                                    \
                 :                                                                                 \
                 : AT_REGS(rd, rs, rt)                                                             \
                 : "$12", "$13", "$14", "memory")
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
                 "ori $12, $0, 0\n"                                                                \
                 "sq $12, 0(%0)\n"                                                                 \
                 :                                                                                 \
                 : "r"((rd).w), "r"((rs).w), "i"(i)                                                \
                 : "$12", "$13", "memory")
#define RI(OP, rd, i)                                                                              \
    asm volatile("lq $12, 0(%0)\n" #OP " $12, %1\n"                                                \
                 "sq $12, 0(%0)\n"                                                                 \
                 :                                                                                 \
                 : "r"((rd).w), "i"(i)                                                             \
                 : "$12", "memory")
#define ZI(OP, rd, i)                                                                              \
    asm volatile("lq $12, 0(%0)\n" #OP " $0, %1\n"                                                 \
                 "ori $12, $0, 0\n"                                                                \
                 "sq $12, 0(%0)\n"                                                                 \
                 :                                                                                 \
                 : "r"((rd).w), "i"(i)                                                             \
                 : "$12", "memory")
