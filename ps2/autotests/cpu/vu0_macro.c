// SPDX-FileCopyrightText: Copyright 2014 ps2autotests project contributors
// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: ISC

// ps2autotests' tests/cpu/vu0_macro/shared.cpp (97469ff) in this program's C (docs/Autotests.md,
// "The port"). The suite's notice is in ps2/autotests/LICENSE.md.

#include "vu0_macro.h"

void Vu0FlagsInit(struct Vu0Flags *flags) {
    // Grab the previous values.
    asm volatile(
        // Try to clear them first, if possible.
        "vnop\n"
        "ctc2 $0, $16\n"
        "ctc2 $0, $17\n"
        "ctc2 $0, $18\n"
        // Then read.
        "vnop\n"
        "cfc2 %0, $16\n"
        "cfc2 %1, $17\n"
        "cfc2 %2, $18\n"
        : "=&r"(flags->status_), "=&r"(flags->mac_), "=&r"(flags->clipping_));

    if (flags->clipping_ != 0) {
        AtPrintf("WARNING: Clipping flag was not cleared.\n");
    }
}

void Vu0FlagsPrintChanges(const struct Vu0Flags *flags, bool newline) {
    u32 status, mac, clipping;
    asm volatile("vnop\n"
                 "cfc2 %0, $16\n"
                 "cfc2 %1, $17\n"
                 "cfc2 %2, $18\n"
                 : "=&r"(status), "=&r"(mac), "=&r"(clipping));

    if (status == flags->status_ && mac == flags->mac_ && clipping == flags->clipping_) {
        AtPrintf(" (no flag changes)");
    } else {
        AtPrintf(" st=+%04x,-%04x, mac=+%04x,-%04x, clip=%08x", (unsigned)(status & ~flags->status_),
                 (unsigned)(~status & flags->status_), (unsigned)(mac & ~flags->mac_),
                 (unsigned)(~mac & flags->mac_), (unsigned)clipping);
    }
    if (newline) {
        AtPrintf("\n");
    }
}
