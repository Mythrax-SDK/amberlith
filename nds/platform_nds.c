// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

// The DS's side of platform.h (docs/Frontends.md): its log is no$gba's debug port, which no$gba
// and melonDS print; its time sources are calico's tick and two chained timers, counted against
// DISPSTAT's V-Blank flag; no sockets, since its steps run no socket suite; no drawing surface,
// since its steps run no draw suite.

#include <nds.h>

#include "clocks.h"
#include "platform.h"

void PlatformLog(const char *line, size_t length) {
    // A console drops what goes there, which is why every line also goes to the report file when
    // the card has one.
    nocashWrite(line, length);
    nocashWrite("\n", 1u);
}

bool PlatformLogIsStandardOutput(void) {
    return false;
}

const char *PlatformError(void) {
    return "the DS's frontend does not bring up its network";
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

// Timers 2 and 3 are calico's, its tick's (calico/gba/timer.h): the family chains 0 and 1, and
// reads calico's tick beside them.
#define NDS_BUS_FROM                                                                               \
    "33513982 Hz, the bus clock timers count (calico's SYSTEM_CLOCK, GBATEK DS Timers)"
#define NDS_STEP_FROM "a timer counts up by one each tick of its prescaler (GBATEK, DS Timers)"

static struct {
    // The clocks family's vertical blanks: how many, and whether the last look was in one
    uint32_t blanks;
    bool in_blank;
} g_platform_nds;

static PlatformClockRead ReadTick(uint64_t *count, [[maybe_unused]] char *why,
                                  [[maybe_unused]] size_t why_size) {
    *count = tickGetCount();
    return PLATFORM_CLOCK_READ;
}

static PlatformClockRead ReadCascade(uint64_t *count, [[maybe_unused]] char *why,
                                     [[maybe_unused]] size_t why_size) {
    // Timer 1 counts timer 0's overflows: read again when it moved while timer 0 was read
    uint16_t high;
    uint16_t low;
    do {
        high = REG_TMxCNT_L(1);
        low = REG_TMxCNT_L(0);
    } while (high != REG_TMxCNT_L(1));
    *count = ((uint64_t)high << 16) | low;
    return PLATFORM_CLOCK_READ;
}

static const PlatformClock NDS_CLOCKS[] = {
    { "calico's tickGetCount", PLATFORM_CLOCK_COUNTER, 64u, SYSTEM_CLOCK, 64u,
      "a 64th of the bus clock, 33513982 Hz (calico's TICK_FREQ and SYSTEM_CLOCK, "
      "calico/system/tick.h)",
      1u,
      "calico's tick counts its timers' overflows and counts, one a tick (calico/system/tick.h)",
      ReadTick, nullptr, nullptr },
    { "timers 0 and 1 chained at the bus clock", PLATFORM_CLOCK_COUNTER, 32u, SYSTEM_CLOCK, 1u,
      NDS_BUS_FROM, 1u, NDS_STEP_FROM, ReadCascade, nullptr, nullptr },
    { "clock_gettime(CLOCK_MONOTONIC)", PLATFORM_CLOCK_COUNTER, 64u, 1000000000u, 1u,
      "POSIX: clock_gettime counts nanoseconds", 0u, nullptr, ClocksReadMonotonic, nullptr,
      nullptr },
    { "time()", PLATFORM_CLOCK_DATE, 64u, 1u, 1u, "POSIX: time counts seconds since 1970", 1u,
      "POSIX: time counts whole seconds", ClocksReadTime, nullptr, nullptr },
};

static bool ClocksOpen([[maybe_unused]] char *why, [[maybe_unused]] size_t why_size) {
    // calico starts its tick's timer the first time a tick task asks for it, so until a sleep its
    // count stands still: tickInit starts it now, once
    tickInit();
    timerEnd(0);
    timerEnd(1);
    REG_TMxCNT_L(0) = 0;
    REG_TMxCNT_L(1) = 0;
    REG_TMxCNT_H(1) = TIMER_ENABLE | TIMER_CASCADE;
    REG_TMxCNT_H(0) = TIMER_ENABLE | TIMER_PRESCALER_1;
    return true;
}

static void ClocksClose(void) {
    timerEnd(0);
    timerEnd(1);
}

static bool BlankOpen([[maybe_unused]] char *why, [[maybe_unused]] size_t why_size) {
    g_platform_nds.blanks = 0;
    g_platform_nds.in_blank = (REG_DISPSTAT & DISP_IN_VBLANK) != 0u;
    return true;
}

/// A vertical blank each time DISPSTAT's V-Blank flag goes from clear to set: the flag is set on
/// lines 192 to 261, a quarter of a frame, which a look between two reads of the sources never
/// misses.
static uint32_t Blanks(void) {
    const bool in_blank = (REG_DISPSTAT & DISP_IN_VBLANK) != 0u;
    if (in_blank && !g_platform_nds.in_blank) {
        ++g_platform_nds.blanks;
    }
    g_platform_nds.in_blank = in_blank;
    return g_platform_nds.blanks;
}

static const PlatformClocks NDS = {
    .sources = NDS_CLOCKS,
    .count = sizeof(NDS_CLOCKS) / sizeof(NDS_CLOCKS[0]),
    .open = ClocksOpen,
    .close = ClocksClose,
    .vblank_open = BlankOpen,
    .vblanks = Blanks,
    .vblank_name = "DISPSTAT's V-Blank flag",
    // A frame is 263 lines of 355 dots, a dot six cycles of the bus clock: 59.83 a second
    .vblank_num = SYSTEM_CLOCK,
    .vblank_den = 6u * 355u * 263u,
    .vblank_from = "a frame is 263 lines of 355 dots, a dot 6 cycles of the 33513982 Hz bus clock "
                   "(GBATEK, DS LCD Timings)",
};

const PlatformClocks *PlatformClocksOf(void) {
    return &NDS;
}
