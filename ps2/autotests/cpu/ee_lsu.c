// SPDX-FileCopyrightText: Copyright 2014 ps2autotests project contributors
// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: ISC

// ps2autotests' tests/cpu/ee/lsu.cpp (97469ff) in this program's C (docs/Autotests.md, "The
// port"), its registers slots (ee.h): the register a load writes or a store reads in $12, the
// instruction as the suite wrote it. The suite's notice is in ps2/autotests/LICENSE.md.

#include "ee.h"

[[maybe_unused]] static alignas(16) u32 C_PATTERN[3][4] = {
    {0x45678123, 0x9ABCDEF0, 0xDEADBEEF, 0xC0DE1337},
    {0x23456789, 0xABCDEF01, 0xBEEFDEAD, 0xC0DEC0DE},
    {0x8899AABB, 0xCCDDEEFF, 0x00112233, 0x44556677},
};

// The suite's rt, kept from case to case as its register was
static AtReg rt;

#define LOAD(OP, res, address, offset)                                                             \
    asm volatile("lq $12, 0(%0)\n" #OP " $12, %2(%1)\n"                                            \
                 "sync\n"                                                                          \
                 "sq $12, 0(%0)\n"                                                                 \
                 :                                                                                 \
                 : "r"((res).w), "r"(address), "i"(offset)                                         \
                 : "$12", "memory")
#define LOADZ(OP, res, address, offset)                                                            \
    asm volatile("lq $12, 0(%0)\n" #OP " $0, %2(%1)\n"                                             \
                 "sync\n"                                                                          \
                 "ori $12, $0, 0\n"                                                                \
                 "sq $12, 0(%0)\n"                                                                 \
                 :                                                                                 \
                 : "r"((res).w), "r"(address), "i"(offset)                                         \
                 : "$12", "memory")
#define STORE(OP, val, address, offset)                                                            \
    asm volatile("lq $12, 0(%0)\n" #OP " $12, %2(%1)\n"                                            \
                 "sync\n"                                                                          \
                 :                                                                                 \
                 : "r"((val).w), "r"(address), "i"(offset)                                         \
                 : "$12", "memory")

#define PRINT_M(m, newline)                                                                        \
    do {                                                                                           \
        const u32 *result_ = (const u32 *)(m);                                                     \
        AtPrintf("%08x %08x %08x %08x", (unsigned)result_[3], (unsigned)result_[2],                \
                 (unsigned)result_[1], (unsigned)result_[0]);                                      \
        if (newline) {                                                                             \
            AtPrintf("\n");                                                                        \
        }                                                                                          \
    } while (0)

#define LOAD_OP_DO_I(OP, t, s)                                                                     \
    SET_U32(rt, t);                                                                                \
    LOAD(OP, rt, C_PATTERN[1], s);                                                                 \
    AtPrintf("  %s %+d: ", #OP, (int)(u32)(s));                                                    \
    PRINT_R(rt, true);

#define LOAD_OP_DO_M(OP, t, s)                                                                     \
    SET_M(rt, t);                                                                                  \
    LOAD(OP, rt, C_PATTERN[1], s);                                                                 \
    AtPrintf("  %s +%d: ", #OP, (int)(u32)(s));                                                    \
    PRINT_R(rt, true);

#define LOADLR_OP_DO_I(LOP, ROP, t, l, r)                                                          \
    SET_U32(rt, t);                                                                                \
    LOAD(LOP, rt, C_PATTERN[1], l);                                                                \
    LOAD(ROP, rt, C_PATTERN[1], r);                                                                \
    AtPrintf("  %s %+d/%s %+d: ", #LOP, (int)(u32)(l), #ROP, (int)(u32)(r));                       \
    PRINT_R(rt, true);

#define LOADLR_OP_DO_M(LOP, ROP, t, l, r)                                                          \
    SET_M(rt, t);                                                                                  \
    LOAD(LOP, rt, C_PATTERN[1], l);                                                                \
    LOAD(ROP, rt, C_PATTERN[1], r);                                                                \
    AtPrintf("  %s %+d/%s %+d: ", #LOP, (int)(u32)(l), #ROP, (int)(u32)(r));                       \
    PRINT_R(rt, true);

#define STORE_OP_DO_I(OP, t, s)                                                                    \
    memcpy(buffer, C_PATTERN, sizeof(buffer));                                                     \
    SET_U32(rt, t);                                                                                \
    STORE(OP, rt, &buffer[1], s);                                                                  \
    AtPrintf("  %s %+d: ", #OP, (int)(u32)(s));                                                    \
    PRINT_M(&buffer[1 + (s) / 16], true);

#define STORE_OP_DO_M(OP, t, s)                                                                    \
    memcpy(buffer, C_PATTERN, sizeof(buffer));                                                     \
    SET_M(rt, t);                                                                                  \
    STORE(OP, rt, &buffer[1], s);                                                                  \
    AtPrintf("  %s +%d: ", #OP, (int)(u32)(s));                                                    \
    PRINT_M(&buffer[1 + (s) / 16], true);

#define STORELR_OP_DO_I(LOP, ROP, t, l, r)                                                         \
    memcpy(buffer, C_PATTERN, sizeof(buffer));                                                     \
    SET_U32(rt, t);                                                                                \
    STORE(LOP, rt, &buffer[1], l);                                                                 \
    STORE(ROP, rt, &buffer[1], r);                                                                 \
    AtPrintf("  %s %+d/%s %+d: ", #LOP, (int)(u32)(l), #ROP, (int)(u32)(r));                       \
    PRINT_M(&buffer[1 + (l) / 16], true);

#define STORELR_OP_DO_M(LOP, ROP, t, l, r)                                                         \
    memcpy(buffer, C_PATTERN, sizeof(buffer));                                                     \
    SET_M(rt, t);                                                                                  \
    STORE(LOP, rt, &buffer[1], l);                                                                 \
    STORE(ROP, rt, &buffer[1], r);                                                                 \
    AtPrintf("  %s %+d/%s %+d: ", #LOP, (int)(u32)(l), #ROP, (int)(u32)(r));                       \
    PRINT_M(&buffer[1 + (l) / 16], true);

#define TEST_LOAD_FUNC(OP)                                                                         \
    static void test_##OP(void) {                                                                  \
        SET_M(rt, C_GARBAGE1);                                                                     \
        AtPrintf("%s:\n", #OP);                                                                    \
        LOAD_OP_DO_I(OP, 0xABCD4321, 0);                                                           \
        LOAD_OP_DO_I(OP, 0xABCD4321, 16);                                                          \
        LOAD_OP_DO_I(OP, 0xABCD4321, -16);                                                         \
        LOAD_OP_DO_M(OP, C_GARBAGE1, 0);                                                           \
        LOAD_OP_DO_M(OP, C_GARBAGE1, 16);                                                          \
        LOAD_OP_DO_M(OP, C_GARBAGE1, -16);                                                         \
        SET_M(rt, C_GARBAGE1);                                                                     \
        LOADZ(OP, rt, C_PATTERN[1], 0);                                                            \
        AtPrintf("  %s -> $0: ", #OP);                                                             \
        PRINT_R(rt, true);                                                                         \
        AtPrintf("\n");                                                                            \
    }

#define TEST_LOADQ_FUNC(OP)                                                                        \
    static void test_##OP(void) {                                                                  \
        SET_M(rt, C_GARBAGE1);                                                                     \
        AtPrintf("%s:\n", #OP);                                                                    \
        LOAD_OP_DO_I(OP, 0xABCD4321, 0);                                                           \
        LOAD_OP_DO_I(OP, 0xABCD4321, 16);                                                          \
        LOAD_OP_DO_I(OP, 0xABCD4321, -16);                                                         \
        LOAD_OP_DO_I(OP, 0xABCD4321, 11);                                                          \
        LOAD_OP_DO_M(OP, C_GARBAGE1, 0);                                                           \
        LOAD_OP_DO_M(OP, C_GARBAGE1, 16);                                                          \
        LOAD_OP_DO_M(OP, C_GARBAGE1, -16);                                                         \
        LOAD_OP_DO_M(OP, C_GARBAGE1, 11);                                                          \
        SET_M(rt, C_GARBAGE1);                                                                     \
        LOADZ(OP, rt, C_PATTERN[1], 0);                                                            \
        AtPrintf("  %s -> $0: ", #OP);                                                             \
        PRINT_R(rt, true);                                                                         \
        AtPrintf("\n");                                                                            \
    }

#define TEST_LOADLR_FUNC(LOP, ROP, SIZE)                                                           \
    static void test_##LOP##_##ROP(void) {                                                         \
        SET_M(rt, C_GARBAGE1);                                                                     \
        AtPrintf("%s / %s:\n", #LOP, #ROP);                                                        \
        LOAD_OP_DO_I(LOP, 0xABCD4321, 0);                                                          \
        LOAD_OP_DO_I(ROP, 0xABCD4321, 0);                                                          \
        LOAD_OP_DO_I(LOP, 0xABCD4321, 1);                                                          \
        LOAD_OP_DO_I(ROP, 0xABCD4321, 1);                                                          \
        LOADLR_OP_DO_I(LOP, ROP, 0xABCD4321, 0, SIZE - 1);                                         \
        LOAD_OP_DO_M(LOP, C_GARBAGE1, 0);                                                          \
        LOAD_OP_DO_M(ROP, C_GARBAGE1, 0);                                                          \
        LOAD_OP_DO_M(LOP, C_GARBAGE1, 1);                                                          \
        LOAD_OP_DO_M(ROP, C_GARBAGE1, 1);                                                          \
        LOADLR_OP_DO_M(LOP, ROP, C_GARBAGE1, 0, SIZE - 1);                                         \
        SET_M(rt, C_GARBAGE1);                                                                     \
        LOADZ(LOP, rt, C_PATTERN[1], 0);                                                           \
        AtPrintf("  %s -> $0: ", #LOP);                                                            \
        PRINT_R(rt, true);                                                                         \
        SET_M(rt, C_GARBAGE1);                                                                     \
        LOADZ(ROP, rt, C_PATTERN[1], 0);                                                           \
        AtPrintf("  %s -> $0: ", #ROP);                                                            \
        PRINT_R(rt, true);                                                                         \
        AtPrintf("\n");                                                                            \
    }

#define TEST_STORE_FUNC(OP)                                                                        \
    static void test_##OP(void) {                                                                  \
        AtReg buffer[3];                                                                           \
        SET_M(rt, C_GARBAGE1);                                                                     \
        AtPrintf("%s:\n", #OP);                                                                    \
        STORE_OP_DO_I(OP, 0xABCD4321, 0);                                                          \
        STORE_OP_DO_I(OP, 0xABCD4321, 16);                                                         \
        STORE_OP_DO_I(OP, 0xABCD4321, -16);                                                        \
        STORE_OP_DO_M(OP, C_GARBAGE1, 0);                                                          \
        STORE_OP_DO_M(OP, C_GARBAGE1, 16);                                                         \
        STORE_OP_DO_M(OP, C_GARBAGE1, -16);                                                        \
        AtPrintf("\n");                                                                            \
    }

#define TEST_STOREQ_FUNC(OP)                                                                       \
    static void test_##OP(void) {                                                                  \
        AtReg buffer[3];                                                                           \
        SET_M(rt, C_GARBAGE1);                                                                     \
        AtPrintf("%s:\n", #OP);                                                                    \
        STORE_OP_DO_I(OP, 0xABCD4321, 0);                                                          \
        STORE_OP_DO_I(OP, 0xABCD4321, 16);                                                         \
        STORE_OP_DO_I(OP, 0xABCD4321, -16);                                                        \
        STORE_OP_DO_I(OP, 0xABCD4321, 11);                                                         \
        STORE_OP_DO_M(OP, C_GARBAGE1, 0);                                                          \
        STORE_OP_DO_M(OP, C_GARBAGE1, 16);                                                         \
        STORE_OP_DO_M(OP, C_GARBAGE1, -16);                                                        \
        STORE_OP_DO_M(OP, C_GARBAGE1, 11);                                                         \
        AtPrintf("\n");                                                                            \
    }

#define TEST_STORELR_FUNC(LOP, ROP, SIZE)                                                          \
    static void test_##LOP##_##ROP(void) {                                                         \
        AtReg buffer[3];                                                                           \
        SET_M(rt, C_GARBAGE1);                                                                     \
        AtPrintf("%s / %s:\n", #LOP, #ROP);                                                        \
        STORE_OP_DO_I(LOP, 0xABCD4321, 0);                                                         \
        STORE_OP_DO_I(ROP, 0xABCD4321, 0);                                                         \
        STORE_OP_DO_I(LOP, 0xABCD4321, 1);                                                         \
        STORE_OP_DO_I(ROP, 0xABCD4321, 1);                                                         \
        STORELR_OP_DO_I(LOP, ROP, 0xABCD4321, 0, SIZE - 1);                                        \
        STORE_OP_DO_M(LOP, C_GARBAGE1, 0);                                                         \
        STORE_OP_DO_M(ROP, C_GARBAGE1, 0);                                                         \
        STORE_OP_DO_M(LOP, C_GARBAGE1, 1);                                                         \
        STORE_OP_DO_M(ROP, C_GARBAGE1, 1);                                                         \
        STORELR_OP_DO_M(LOP, ROP, C_GARBAGE1, 0, SIZE - 1);                                        \
        AtPrintf("\n");                                                                            \
    }

TEST_LOAD_FUNC(lb)
TEST_LOAD_FUNC(lbu)
TEST_LOAD_FUNC(ld)
TEST_LOADLR_FUNC(ldl, ldr, 8)
TEST_LOAD_FUNC(lh)
TEST_LOAD_FUNC(lhu)
TEST_LOAD_FUNC(lw)
TEST_LOADLR_FUNC(lwl, lwr, 4)
TEST_LOAD_FUNC(lwu)
TEST_LOADQ_FUNC(lq)
TEST_STORE_FUNC(sb)
TEST_STORE_FUNC(sd)
TEST_STORELR_FUNC(sdl, sdr, 8)
TEST_STORE_FUNC(sh)
TEST_STORE_FUNC(sw)
TEST_STORELR_FUNC(swl, swr, 4)
TEST_STOREQ_FUNC(sq)

static void test_pref(void) {
    // No guarantees that it will even prefetch, let's just make sure it doesn't wig out.
    register u32 res = 0;
    asm volatile("pref 0, 0(%1)\n"
                 "ori %0, $0, 0\n"
                 : "+&r"(res)
                 : "r"(C_PATTERN));
    AtPrintf("pref: %s\n", res == 0 ? "OK" : "FAIL");
}

void AtCpuEeLsu(void) {
    AtPrintf("-- TEST BEGIN\n");

    test_lb();
    test_lbu();
    test_ld();
    test_ldl_ldr();
    test_lh();
    test_lhu();
    test_lw();
    test_lwl_lwr();
    test_lwu();
    test_lq();
    test_sb();
    test_sd();
    test_sdl_sdr();
    test_sh();
    test_sw();
    test_swl_swr();
    test_sq();
    test_pref();

    AtPrintf("-- TEST END\n");
}
