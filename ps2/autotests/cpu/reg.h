// SPDX-FileCopyrightText: Copyright 2014 ps2autotests project contributors
// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: ISC

// The suite's u128 registers as 16-byte slots (ee.h says why), and its PRINT_R, which every area's
// shared.h has. The suite's notice is in ps2/autotests/LICENSE.md.

#pragma once

#include <tamtypes.h>

#include "../autotests.h"

typedef struct {
    alignas(16) u32 w[4];
} AtReg;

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
