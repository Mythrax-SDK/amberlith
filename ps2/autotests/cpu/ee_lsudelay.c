// SPDX-FileCopyrightText: Copyright 2014 ps2autotests project contributors
// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: ISC

// ps2autotests' tests/cpu/ee/lsudelay.cpp (97469ff) in this program's C (docs/Autotests.md,
// "The port"). The suite's notice is in ps2/autotests/LICENSE.md.

#include <stdint.h>
#include <tamtypes.h>

#include "../autotests.h"
#include <string.h>

static void test_lw_delay(void) {
    static const u32 data = 0x13371337;
    register u32 res = 0;
    asm volatile (
        ".set push\n"
        ".set noreorder\n"
        "lui $8, 0x1122\n"
        "ori $8, $8, 0x3344\n"
        "lw $8, 0(%1)\n"
        "or %0, $0, $8\n"
        "sync\n"
        ".set pop\n"
        : "+&r"(res) : "r"((u32)(uintptr_t)&data) : "$8"
    );
    AtPrintf("lw: %08x\n", res);
}

void AtCpuEeLsudelay(void) {
    AtPrintf("-- TEST BEGIN\n");

    // Just to show that the ee (r5900) has no load delay slots.
    test_lw_delay();

    AtPrintf("-- TEST END\n");
}
