// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

// The PS2's side of platform.h (docs/Frontends.md, docs/PS2.md): its log is the EE's serial port,
// which an emulator prints as its debug console and a console with a serial cable sends out; no
// sockets and no drawing surface, since its steps run neither suite.

#include <sio.h>
#include <stdint.h>

#include "platform.h"

// A line goes out in pieces of 254 bytes at most, each ending in a newline: xspe's debug console
// says a line once it holds 255 characters and loses the one after it (scarletnx/xspe#105). A
// reader joins a piece of 254 to the one after it; the last is shorter, and empty for a line whose
// length is a multiple of 254.
#define PS2_LOG_PIECE 254u
// The rate a serial cable reads the port at; an emulator takes the bytes at any
#define PS2_SIO_BAUD 38400u

static struct {
    bool started;
} g_platform_ps2;

void PlatformLog(const char *line, size_t length) {
    if (!g_platform_ps2.started) {
        g_platform_ps2.started = true;
        sio_init(PS2_SIO_BAUD, 0, 0, 0, 0);
    }
    size_t at = 0;
    do {
        const size_t piece = length - at < PS2_LOG_PIECE ? length - at : PS2_LOG_PIECE;
        sio_write((void *)(uintptr_t)(line + at), piece);
        sio_putc('\n');
        at += piece;
        if (piece < PS2_LOG_PIECE) {
            break;
        }
    } while (true);
}

bool PlatformLogIsStandardOutput(void) {
    return false;
}

const char *PlatformError(void) {
    return "the PS2's frontend does not bring up its network";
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
    // No time sources listed yet: no step of the PS2's runs the clocks family
    return nullptr;
}
