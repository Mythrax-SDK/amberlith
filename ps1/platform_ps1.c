// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

// The PS1's side of platform.h (docs/Frontends.md, docs/PS1.md): its log is the BIOS's TTY, which
// an emulator prints and a console sends out its serial port; no sockets and no drawing surface,
// since its steps run neither suite.

#include "bios.h"
#include "platform.h"

// A line goes out in pieces of 254 bytes at most, each ending in a newline, as the PS2's does
// (ps2/platform_ps2.c), so tools/ps2-report.py reads both: a piece of 254 joins the one after it.
#define PS1_LOG_PIECE 254u

void PlatformLog(const char *line, size_t length) {
    size_t at = 0;
    do {
        const size_t piece = length - at < PS1_LOG_PIECE ? length - at : PS1_LOG_PIECE;
        for (size_t i = 0; i < piece; ++i) {
            Ps1BiosPutchar((unsigned char)line[at + i]);
        }
        Ps1BiosPutchar('\n');
        at += piece;
        if (piece < PS1_LOG_PIECE) {
            break;
        }
    } while (true);
}

bool PlatformLogIsStandardOutput(void) {
    return false;
}

const char *PlatformError(void) {
    return "the PS1 has no network";
}

bool PlatformSocketsOpen(void) {
    return false;
}

void PlatformSocketsClose(void) {}

size_t PlatformNetworkOff(char *out, size_t out_size) {
    if (out != nullptr && out_size > 0u) {
        out[0] = '\0';
    }
    return 0;
}

const PlatformClocks *PlatformClocksOf(void) {
    // No time sources listed yet: no step of the PS1's runs the clocks family
    return nullptr;
}
