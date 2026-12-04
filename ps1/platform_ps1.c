// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

// The PS1's side of platform.h (docs/Frontends.md, docs/PS1.md): its log is the BIOS's TTY, which
// an emulator prints and a console sends out its serial port; its time sources are root counters 2
// and 0, counted against counter 1's lines, which the vertical blank sets to nought; no sockets
// and no drawing surface, since its steps run neither suite.

#include <stdint.h>

#include "bios.h"
#include "clocks.h"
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

// ---- the clocks family's sources (docs/families/Clocks.md) ----

// The root counters, as psx-spx maps them: a counter's count, mode and target 16 bytes apart from
// 0x1f801100. A write to the mode sets the count to nought. Counter 2's bits 8-9 at 2 divide the
// CPU clock by 8; counter 1's bit 0 synchronizes it, bits 1-2 at 1 set it to nought at each
// vertical blank, and bit 8 makes the horizontal blank its clock.
#define PS1_COUNT(n) ((volatile uint32_t *)(0x1f801100u + 0x10u * (n)))
#define PS1_MODE(n) ((volatile uint32_t *)(0x1f801104u + 0x10u * (n)))
#define PS1_COUNTER2_BY_8 0x200u
#define PS1_COUNTER0_CLOCK 0x0u
#define PS1_COUNTER1_LINES 0x103u
/// The CPU clock: 33868800 Hz, 44100 x 768
#define PS1_CLOCK 33868800u
#define PS1_CLOCK_FROM "the CPU clock, 33868800 Hz, 44100 x 300h (psx-spx, GPU Timings)"
#define PS1_STEP_FROM "a root counter counts up by one each tick of its clock (psx-spx, Timers)"

static struct {
    // Counter 2 kept to 64 bits, the modes to put back, and the blanks: counter 1 at the last look
    uint16_t counter2_last;
    uint64_t counter2_high;
    uint32_t modes[3];
    uint16_t lines_last;
    uint32_t blanks;
} g_platform_ps1;

static PlatformClockRead ReadCounter2(uint64_t *count, [[maybe_unused]] char *why,
                                      [[maybe_unused]] size_t why_size) {
    // Kept to 64 bits here: every wait of the family reads it within a few milliseconds, and it
    // wraps in 15
    const uint16_t now = (uint16_t)*PS1_COUNT(2);
    if (now < g_platform_ps1.counter2_last) {
        g_platform_ps1.counter2_high += 0x10000u;
    }
    g_platform_ps1.counter2_last = now;
    *count = g_platform_ps1.counter2_high + now;
    return PLATFORM_CLOCK_READ;
}

static PlatformClockRead ReadCounter0(uint64_t *count, [[maybe_unused]] char *why,
                                      [[maybe_unused]] size_t why_size) {
    *count = (uint16_t)*PS1_COUNT(0);
    return PLATFORM_CLOCK_READ;
}

static const PlatformClock PS1_CLOCKS[] = {
    { "root counter 2 at an eighth of the CPU clock", PLATFORM_CLOCK_COUNTER, 64u, PS1_CLOCK, 8u,
      "the CPU clock, 33868800 Hz, 44100 x 300h, by counter 2's prescaler of 8 (psx-spx, GPU "
      "Timings and Timers)",
      1u, PS1_STEP_FROM, ReadCounter2, nullptr, nullptr },
    { "root counter 0 at the CPU clock", PLATFORM_CLOCK_COUNTER, 16u, PS1_CLOCK, 1u,
      PS1_CLOCK_FROM, 1u, PS1_STEP_FROM, ReadCounter0, nullptr, nullptr },
    { "clock_gettime(CLOCK_MONOTONIC)", PLATFORM_CLOCK_COUNTER, 64u, 1000000000u, 1u,
      "POSIX: clock_gettime counts nanoseconds", 0u, nullptr, ClocksReadMonotonic, nullptr,
      nullptr },
    { "time()", PLATFORM_CLOCK_DATE, 64u, 1u, 1u, "POSIX: time counts seconds since 1970", 1u,
      "POSIX: time counts whole seconds", ClocksReadTime, nullptr, nullptr },
};

static bool ClocksOpen([[maybe_unused]] char *why, [[maybe_unused]] size_t why_size) {
    for (uint32_t n = 0; n < 3u; ++n) {
        g_platform_ps1.modes[n] = *PS1_MODE(n);
    }
    g_platform_ps1.counter2_last = 0;
    g_platform_ps1.counter2_high = 0;
    *PS1_MODE(2) = PS1_COUNTER2_BY_8;
    *PS1_MODE(0) = PS1_COUNTER0_CLOCK;
    return true;
}

static void ClocksClose(void) {
    for (uint32_t n = 0; n < 3u; ++n) {
        *PS1_MODE(n) = g_platform_ps1.modes[n];
    }
}

static bool BlankOpen([[maybe_unused]] char *why, [[maybe_unused]] size_t why_size) {
    *PS1_MODE(1) = PS1_COUNTER1_LINES;
    g_platform_ps1.lines_last = 0;
    g_platform_ps1.blanks = 0;
    return true;
}

/// A vertical blank each time counter 1, which counts the lines and is set to nought at each
/// vertical blank, comes back lower than at the look before.
static uint32_t Blanks(void) {
    const uint16_t lines = (uint16_t)*PS1_COUNT(1);
    if (lines < g_platform_ps1.lines_last) {
        ++g_platform_ps1.blanks;
    }
    g_platform_ps1.lines_last = lines;
    return g_platform_ps1.blanks;
}

static const PlatformClocks PS1 = {
    .sources = PS1_CLOCKS,
    .count = sizeof(PS1_CLOCKS) / sizeof(PS1_CLOCKS[0]),
    .open = ClocksOpen,
    .close = ClocksClose,
    .vblank_open = BlankOpen,
    .vblanks = Blanks,
    .vblank_name = "root counter 1 set to nought at each vertical blank",
    // psx-spx gives the frame rate as "ca." two ways (59.29 and 59.826 Hz for NTSC), and which mode
    // the BIOS leaves the GPU in is not read here: no reference
    .vblank_num = 0u,
    .vblank_den = 1u,
    .vblank_from = nullptr,
};

const PlatformClocks *PlatformClocksOf(void) {
    return &PS1;
}
