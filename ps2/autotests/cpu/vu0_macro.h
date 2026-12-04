// SPDX-FileCopyrightText: Copyright 2014 ps2autotests project contributors
// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: ISC

// ps2autotests' tests/cpu/vu0_macro/shared.h and shared.cpp (97469ff) in this program's C
// (docs/Autotests.md, "The port"): its Vu0Flags class a struct and two functions. The suite's
// notice is in ps2/autotests/LICENSE.md.

#pragma once

#include <tamtypes.h>

#include "../autotests.h"
#include "reg.h"

// The VU0's status, MAC and clipping flags when a case starts
struct Vu0Flags {
    u32 status_;
    u32 mac_;
    u32 clipping_;
};

// The suite's Vu0Flags::Vu0Flags(): the flags cleared where they can be, then read
void Vu0FlagsInit(struct Vu0Flags *flags);

// The suite's Vu0Flags::PrintChanges(newline)
void Vu0FlagsPrintChanges(const struct Vu0Flags *flags, bool newline);

// 16 bytes from src to dst, a quadword as the suite's vu128 copies move it (into the VU0's memory too)
#define AT_COPYQ(dst, src)                                                                         \
    asm volatile("lq $12, 0(%1)\n"                                                                 \
                 "sq $12, 0(%0)\n"                                                                 \
                 :                                                                                 \
                 : "r"(dst), "r"(src)                                                              \
                 : "$12", "memory")
