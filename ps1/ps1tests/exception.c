// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "exception.h"

#include <stddef.h>

#include "hw.h"

// The general exception vector (psx-spx, "COP0 - Exception Handling": 80000080h with BEV clear)
#define VECTOR 0x80000080u

// What cop0.S's handler writes and jumps to, by these offsets: the code of the exception it
// took in thrown and in type, and at 8 the BIOS's vector, four words that jump to its handler from
// wherever they are (lui, ori or addiu, jr, nop), which the handler runs for what is the BIOS's
typedef struct {
    volatile uint32_t thrown;
    volatile uint32_t type;
    uint32_t vector[4];
} PtException;
static_assert(offsetof(PtException, thrown) == 0u && offsetof(PtException, type) == 4u &&
                  offsetof(PtException, vector) == 8u,
              "cop0.S reads g_exception by these offsets");

PtException g_exception;

// @p words to the vector with interrupts off, since one between two of them would run half of each
static void SetVector(const uint32_t words[4]) {
    const uint32_t status = PtCop0Status();
    PtSetCop0Status(status & ~1u);
    for (uint32_t i = 0u; i < 4u; ++i) {
        write32(VECTOR + 4u * i, words[i]);
    }
    FlushCache();
    PtSetCop0Status(status);
}

void PtExceptionHook(void) {
    for (uint32_t i = 0u; i < 4u; ++i) {
        g_exception.vector[i] = read32(VECTOR + 4u * i);
    }
    g_exception.thrown = 0u;
    g_exception.type = 0u;
    const uint32_t entry = (uint32_t)(uintptr_t)&PtExceptionEntry;
    // lui $k0, entry's upper half; ori $k0, $k0, its lower; jr $k0; nop
    const uint32_t words[4] = { 0x3C1A0000u | (entry >> 16), 0x375A0000u | (entry & 0xFFFFu), 0x03400008u, 0u };
    SetVector(words);
}

void PtExceptionUnhook(void) {
    SetVector(g_exception.vector);
}

bool wasExceptionThrown(void) {
    const bool thrown = g_exception.thrown != 0u;
    g_exception.thrown = 0u;
    return thrown;
}

uint32_t getExceptionType(void) {
    return g_exception.type;
}
