// SPDX-FileCopyrightText: Copyright 2014 ps2autotests project contributors
// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: ISC

// ps2autotests' tests/cpu/ee_cop0/performance.cpp (97469ff) in this program's C (docs/Autotests.md,
// "The port"): its templates of a specifier or counter index as macros, its getCounter<0> to
// <31> as 32 functions. The suite's notice is in ps2/autotests/LICENSE.md.

#include <tamtypes.h>

#include "../autotests.h"

enum RegPCCR : u32 {
    PCCR_EXL0 = 1u << 1,
    PCCR_K0 = 1u << 2,
    PCCR_S0 = 1u << 3,
    PCCR_U0 = 1u << 4,

    PCCR_EVENT0_MASK = 31u << 5,
    PCCR_EVENT0_PROCESSOR_CYCLE = 1u << 5,
    PCCR_EVENT0_NO_EVENT = 16u << 5,

    PCCR_EXL1 = 1u << 11,
    PCCR_K1 = 1u << 12,
    PCCR_S1 = 1u << 13,
    PCCR_U1 = 1u << 14,

    PCCR_EVENT1_MASK = 31u << 15,
    PCCR_EVENT1_PROCESSOR_CYCLE = 1u << 15,
    PCCR_EVENT1_NO_EVENT = 16u << 15,

    PCCR_CTE = 1u << 31
};

// The suite's getEventSpecifier<index>()
#define getEventSpecifier(index)                                                                   \
    ({                                                                                             \
        u32 value_ = 0;                                                                            \
        asm volatile("mfps    %0, %1\n" : "+r"(value_) : "i"(index));                              \
        value_;                                                                                    \
    })

// The suite's setEventSpecifier<index>(value)
#define setEventSpecifier(index, value)                                                            \
    do {                                                                                           \
        u32 value_ = (value);                                                                      \
        asm volatile("mtps    %0, %1\n"                                                            \
                     "sync.p\n"                                                                    \
                     : "+r"(value_)                                                                \
                     : "i"(index));                                                                \
    } while (0)

// The suite's getCounter<index>()
#define getCounter(index)                                                                          \
    ({                                                                                             \
        u32 value_ = 0;                                                                            \
        asm volatile("mfpc    %0, %1\n" : "+r"(value_) : "i"(index));                              \
        value_;                                                                                    \
    })

// The suite's setCounter<index>(value)
#define setCounter(index, value)                                                                   \
    do {                                                                                           \
        u32 value_ = (value);                                                                      \
        asm volatile("mtpc    %0, %1\n"                                                            \
                     "sync.p\n"                                                                    \
                     : "+r"(value_)                                                                \
                     : "i"(index));                                                                \
    } while (0)

typedef u32 (*getCounterFunction)(void);

#define GET_COUNTER_FN(n)                                                                          \
    static u32 getCounter##n(void) {                                                               \
        return getCounter(n);                                                                      \
    }
GET_COUNTER_FN(0)
GET_COUNTER_FN(1)
GET_COUNTER_FN(2)
GET_COUNTER_FN(3)
GET_COUNTER_FN(4)
GET_COUNTER_FN(5)
GET_COUNTER_FN(6)
GET_COUNTER_FN(7)
GET_COUNTER_FN(8)
GET_COUNTER_FN(9)
GET_COUNTER_FN(10)
GET_COUNTER_FN(11)
GET_COUNTER_FN(12)
GET_COUNTER_FN(13)
GET_COUNTER_FN(14)
GET_COUNTER_FN(15)
GET_COUNTER_FN(16)
GET_COUNTER_FN(17)
GET_COUNTER_FN(18)
GET_COUNTER_FN(19)
GET_COUNTER_FN(20)
GET_COUNTER_FN(21)
GET_COUNTER_FN(22)
GET_COUNTER_FN(23)
GET_COUNTER_FN(24)
GET_COUNTER_FN(25)
GET_COUNTER_FN(26)
GET_COUNTER_FN(27)
GET_COUNTER_FN(28)
GET_COUNTER_FN(29)
GET_COUNTER_FN(30)
GET_COUNTER_FN(31)

static const getCounterFunction getCounterTable[32] = {
    &getCounter0, &getCounter1, &getCounter2, &getCounter3,
    &getCounter4, &getCounter5, &getCounter6, &getCounter7,
    &getCounter8, &getCounter9, &getCounter10, &getCounter11,
    &getCounter12, &getCounter13, &getCounter14, &getCounter15,
    &getCounter16, &getCounter17, &getCounter18, &getCounter19,
    &getCounter20, &getCounter21, &getCounter22, &getCounter23,
    &getCounter24, &getCounter25, &getCounter26, &getCounter27,
    &getCounter28, &getCounter29, &getCounter30, &getCounter31
};

static void printCounterValues(void) {
    for (u32 i = 0; i < 32; i++) {
        u32 counterValue = getCounterTable[i]();
        AtPrintf("%d", (int)counterValue);
    }
    AtPrintf("\n");
}

static void testCounterChange(u32 eventSpecifier) {
    // Reset counter registers
    setEventSpecifier(0, 0);
    setCounter(0, 0);
    setCounter(1, 0);

    // Start counter
    setEventSpecifier(0, PCCR_CTE | eventSpecifier);
    for (u32 i = 0; i < 0x100; i++) {
        asm volatile("nop\nnop\nnop\n");
    }

    // Stop counter
    setEventSpecifier(0, 0);

    // Compare counter values
    u32 pcr0 = getCounter(0);
    u32 pcr1 = getCounter(1);
    AtPrintf("pcr0 -> %s, pcr1 -> %s\n", (pcr0 != 0) ? "changed" : "unchanged",
             (pcr1 != 0) ? "changed" : "unchanged");
}

void AtCpuEeCop0Performance(void) {
    AtPrintf("-- TEST BEGIN\n");

    // Disable counters
    setEventSpecifier(0, 0);

    {
        AtPrintf("setting pcr0: ");
        setCounter(0, 0x89ABCDEF);
        u32 value = getCounter(0);
        AtPrintf("%08x\n", (unsigned)value);
    }

    {
        AtPrintf("setting pcr1: ");
        setCounter(1, 0x01234567);
        u32 value = getCounter(1);
        AtPrintf("%08x\n", (unsigned)value);
    }

    {
        AtPrintf("setting pccr: ");
        setEventSpecifier(0, 0x7FFFFFFF);
        u32 value = getEventSpecifier(0);
        AtPrintf("%08x\n", (unsigned)value);
    }

    {
        AtPrintf("reading from even/odd numbered pcr specifier maps to pcr0/pcr1: ");
        setCounter(0, 1);
        setCounter(1, 2);
        printCounterValues();
    }

    {
        AtPrintf("writing to even/odd numbered pcr specifier maps to pcr0/pcr1: ");
        setCounter(30, 4);
        setCounter(31, 5);
        printCounterValues();
    }

    {
        AtPrintf("reading from any pccr specifier maps to pccr: ");
        setEventSpecifier(0, PCCR_EVENT0_PROCESSOR_CYCLE | PCCR_EVENT1_PROCESSOR_CYCLE);
        u32 value = getEventSpecifier(31);
        AtPrintf("%08x\n", (unsigned)value);
    }

    {
        AtPrintf("writing to any pccr specifier other than 0 is no-op: ");
        setEventSpecifier(0, 0);
        setEventSpecifier(15, PCCR_EVENT0_NO_EVENT | PCCR_EVENT1_NO_EVENT);
        u32 value = getEventSpecifier(0);
        AtPrintf("%08x\n", (unsigned)value);
    }

    {
        AtPrintf("counter 0 (all modes, processor cycles), counter 1 (no modes, 0): ");
        testCounterChange(PCCR_EXL0 | PCCR_K0 | PCCR_S0 | PCCR_U0 | PCCR_EVENT0_PROCESSOR_CYCLE);
    }

    {
        AtPrintf("counter 0 (no modes, 0), counter 1 (all modes, processor cycles): ");
        testCounterChange(PCCR_EXL1 | PCCR_K1 | PCCR_S1 | PCCR_U1 | PCCR_EVENT1_PROCESSOR_CYCLE);
    }

    {
        AtPrintf("counter 0 (all modes, processor cycles), "
                 "counter 1 (all modes, processor cycles): ");
        testCounterChange(PCCR_EXL0 | PCCR_K0 | PCCR_S0 | PCCR_U0 | PCCR_EVENT0_PROCESSOR_CYCLE |
                          PCCR_EXL1 | PCCR_K1 | PCCR_S1 | PCCR_U1 | PCCR_EVENT1_PROCESSOR_CYCLE);
    }

    {
        AtPrintf("counter 0 (no modes, processor cycles), "
                 "counter 1 (no modes, processor cycles): ");
        testCounterChange(PCCR_EVENT0_PROCESSOR_CYCLE | PCCR_EVENT1_PROCESSOR_CYCLE);
    }

    AtPrintf("-- TEST END\n");
}
