// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

// The GBA's side of platform.h (docs/Frontends.md, docs/GBA.md): its log is mGBA's debug registers,
// which mGBA prints, and the cartridge's SRAM, which an emulator saves as a file; its time sources
// are its four timers, counted against DISPSTAT's V-Blank flag; no sockets and no drawing surface,
// since its steps run neither suite.

#include <stdint.h>

#include "clocks.h"
#include "platform.h"

// mGBA's debug registers: 0xC0DE written to the first turns the others on, and it reads back 0x1DEA
// then; a message goes in the 256-byte buffer, and its level with the send bit writes it to the log.
#define GBA_DEBUG_ENABLE ((volatile uint16_t *)0x04FFF780)
#define GBA_DEBUG_STRING ((volatile uint8_t *)0x04FFF600)
#define GBA_DEBUG_FLAGS ((volatile uint16_t *)0x04FFF700)
#define GBA_DEBUG_PIECE 256u
#define GBA_DEBUG_INFO 3u
#define GBA_DEBUG_SEND 0x100u

// The cartridge's SRAM, read and written a byte at a time: the log's last 32 KiB as a ring, after
// a head of 16 bytes, the mark, where the next byte goes (little-endian) and whether it wrapped.
#define GBA_SRAM ((volatile uint8_t *)0x0E000000)
#define GBA_SRAM_SIZE 0x8000u
#define GBA_LOG_HEAD 16u
#define GBA_LOG_RING (GBA_SRAM_SIZE - GBA_LOG_HEAD)
static const char GBA_LOG_MARK[8] = { 'A', 'M', 'B', 'R', 'L', 'O', 'G', '1' };

// The save type an emulator looks for in the cartridge to give it 32 KiB of SRAM: nothing reads it,
// so gba.mk names it to the link, which would leave it out otherwise
extern const char GBA_SAVE_TYPE[];
const char GBA_SAVE_TYPE[] = "SRAM_V113";

static struct {
    bool started;
    bool debug;
    uint32_t at;
    bool wrapped;
    // The clocks family's vertical blanks: how many, and whether the last look was in one
    uint32_t blanks;
    bool in_blank;
} g_platform_gba;

static void SramWriteHead(void) {
    for (uint32_t i = 0; i < sizeof(GBA_LOG_MARK); ++i) {
        GBA_SRAM[i] = (uint8_t)GBA_LOG_MARK[i];
    }
    for (uint32_t i = 0; i < 4u; ++i) {
        GBA_SRAM[8u + i] = (uint8_t)(g_platform_gba.at >> (8u * i));
    }
    GBA_SRAM[12] = g_platform_gba.wrapped ? 1u : 0u;
}

static void SramAppend(const char *bytes, size_t length) {
    for (size_t i = 0; i < length; ++i) {
        GBA_SRAM[GBA_LOG_HEAD + g_platform_gba.at] = (uint8_t)bytes[i];
        if (++g_platform_gba.at == GBA_LOG_RING) {
            g_platform_gba.at = 0;
            g_platform_gba.wrapped = true;
        }
    }
}

static void DebugSend(const char *bytes, size_t length) {
    for (size_t i = 0; i < length; ++i) {
        GBA_DEBUG_STRING[i] = (uint8_t)bytes[i];
    }
    if (length < GBA_DEBUG_PIECE) {
        GBA_DEBUG_STRING[length] = 0u;
    }
    *GBA_DEBUG_FLAGS = (uint16_t)(GBA_DEBUG_INFO | GBA_DEBUG_SEND);
}

void PlatformLog(const char *line, size_t length) {
    if (!g_platform_gba.started) {
        g_platform_gba.started = true;
        *GBA_DEBUG_ENABLE = 0xC0DEu;
        g_platform_gba.debug = *GBA_DEBUG_ENABLE == 0x1DEAu;
        SramWriteHead();
    }
    // A line longer than the buffer goes in pieces of 256 bytes, the last one shorter, empty for a
    // line whose length is a multiple of 256: a reader joins a piece of 256 to the one after it.
    if (g_platform_gba.debug) {
        size_t at = 0;
        do {
            const size_t piece = length - at < GBA_DEBUG_PIECE ? length - at : GBA_DEBUG_PIECE;
            DebugSend(line + at, piece);
            at += piece;
            if (piece < GBA_DEBUG_PIECE) {
                break;
            }
        } while (true);
    }
    SramAppend(line, length);
    SramAppend("\n", 1u);
    SramWriteHead();
}

bool PlatformLogIsStandardOutput(void) {
    return false;
}

const char *PlatformError(void) {
    return "the GBA has no network";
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

// The four timers and DISPSTAT, as GBATEK maps them: a timer's count and reload share an address,
// its control is after it; the prescaler in bits 0-1 (the system clock, 64, 256 or 1024 of it),
// counting the timer before it's overflows in bit 2, running in bit 7.
#define GBA_TIMER_COUNT(n) ((volatile uint16_t *)(0x04000100u + 4u * (n)))
#define GBA_TIMER_CONTROL(n) ((volatile uint16_t *)(0x04000102u + 4u * (n)))
#define GBA_TIMER_BY_64 1u
#define GBA_TIMER_BY_1024 3u
#define GBA_TIMER_CASCADE 0x4u
#define GBA_TIMER_RUN 0x80u
#define GBA_DISPSTAT ((volatile uint16_t *)0x04000004u)
#define GBA_DISPSTAT_VBLANK 0x1u

/// The system clock: 2^24 Hz.
#define GBA_CLOCK 16777216u
#define GBA_CLOCK_FROM                                                                             \
    "the system clock, 16.78 MHz, 2^24 Hz (GBATEK, GBA Timers and Technical Data)"
#define GBA_STEP_FROM "a timer counts up by one each tick of its prescaler (GBATEK, GBA Timers)"

static PlatformClockRead ReadCascade(uint64_t *count, [[maybe_unused]] char *why,
                                     [[maybe_unused]] size_t why_size) {
    // Timer 1 counts timer 0's overflows: read again when it moved while timer 0 was read
    uint16_t high;
    uint16_t low;
    do {
        high = *GBA_TIMER_COUNT(1);
        low = *GBA_TIMER_COUNT(0);
    } while (high != *GBA_TIMER_COUNT(1));
    *count = ((uint64_t)high << 16) | low;
    return PLATFORM_CLOCK_READ;
}

static PlatformClockRead ReadTimer2(uint64_t *count, [[maybe_unused]] char *why,
                                    [[maybe_unused]] size_t why_size) {
    *count = *GBA_TIMER_COUNT(2);
    return PLATFORM_CLOCK_READ;
}

static PlatformClockRead ReadTimer3(uint64_t *count, [[maybe_unused]] char *why,
                                    [[maybe_unused]] size_t why_size) {
    *count = *GBA_TIMER_COUNT(3);
    return PLATFORM_CLOCK_READ;
}

static const PlatformClock GBA_CLOCKS[] = {
    { "timers 0 and 1 chained at the system clock", PLATFORM_CLOCK_COUNTER, 32u, GBA_CLOCK, 1u,
      GBA_CLOCK_FROM, 1u, GBA_STEP_FROM, ReadCascade, nullptr, nullptr },
    { "timer 2 at a 64th of the system clock", PLATFORM_CLOCK_COUNTER, 16u, GBA_CLOCK / 64u, 1u,
      GBA_CLOCK_FROM, 1u, GBA_STEP_FROM, ReadTimer2, nullptr, nullptr },
    { "timer 3 at a 1024th of the system clock", PLATFORM_CLOCK_COUNTER, 16u, GBA_CLOCK / 1024u, 1u,
      GBA_CLOCK_FROM, 1u, GBA_STEP_FROM, ReadTimer3, nullptr, nullptr },
    { "clock_gettime(CLOCK_MONOTONIC)", PLATFORM_CLOCK_COUNTER, 64u, 1000000000u, 1u,
      "POSIX: clock_gettime counts nanoseconds", 0u, nullptr, ClocksReadMonotonic, nullptr,
      nullptr },
    { "time()", PLATFORM_CLOCK_DATE, 64u, 1u, 1u, "POSIX: time counts seconds since 1970", 1u,
      "POSIX: time counts whole seconds", ClocksReadTime, nullptr, nullptr },
};

static bool ClocksOpen([[maybe_unused]] char *why, [[maybe_unused]] size_t why_size) {
    for (uint32_t n = 0; n < 4u; ++n) {
        *GBA_TIMER_CONTROL(n) = 0;
        *GBA_TIMER_COUNT(n) = 0;
    }
    *GBA_TIMER_CONTROL(1) = GBA_TIMER_RUN | GBA_TIMER_CASCADE;
    *GBA_TIMER_CONTROL(0) = GBA_TIMER_RUN;
    *GBA_TIMER_CONTROL(2) = GBA_TIMER_RUN | GBA_TIMER_BY_64;
    *GBA_TIMER_CONTROL(3) = GBA_TIMER_RUN | GBA_TIMER_BY_1024;
    g_platform_gba.blanks = 0;
    g_platform_gba.in_blank = false;
    return true;
}

static void ClocksClose(void) {
    for (uint32_t n = 0; n < 4u; ++n) {
        *GBA_TIMER_CONTROL(n) = 0;
    }
}

static bool BlankOpen([[maybe_unused]] char *why, [[maybe_unused]] size_t why_size) {
    g_platform_gba.blanks = 0;
    g_platform_gba.in_blank = (*GBA_DISPSTAT & GBA_DISPSTAT_VBLANK) != 0u;
    return true;
}

/// A vertical blank each time DISPSTAT's V-Blank flag goes from clear to set: the flag is set on
/// lines 160 to 226, a fifth of a frame, which a look between two reads of the sources never
/// misses.
static uint32_t Blanks(void) {
    const bool in_blank = (*GBA_DISPSTAT & GBA_DISPSTAT_VBLANK) != 0u;
    if (in_blank && !g_platform_gba.in_blank) {
        ++g_platform_gba.blanks;
    }
    g_platform_gba.in_blank = in_blank;
    return g_platform_gba.blanks;
}

static const PlatformClocks GBA = {
    .sources = GBA_CLOCKS,
    .count = sizeof(GBA_CLOCKS) / sizeof(GBA_CLOCKS[0]),
    .open = ClocksOpen,
    .close = ClocksClose,
    .vblank_open = BlankOpen,
    .vblanks = Blanks,
    .vblank_name = "DISPSTAT's V-Blank flag",
    // A frame is 280896 cycles of the system clock: 2^24 / 280896, 59.73 a second
    .vblank_num = GBA_CLOCK,
    .vblank_den = 280896u,
    .vblank_from = "a frame is 280896 cycles of the 2^24 Hz system clock (GBATEK, LCD Dimensions "
                   "and Timings)",
};

const PlatformClocks *PlatformClocksOf(void) {
    return &GBA;
}
