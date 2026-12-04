// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

// The PS2's side of platform.h (docs/Frontends.md, docs/PS2.md): its log is the EE's serial port,
// which an emulator prints as its debug console and a console with a serial cable sends out; its
// time sources are two of the EE's timers, ps2sdk's system time, the core's Count and the C
// library's, counted against the GS's vertical blank; no sockets and no drawing surface, since its
// steps run neither suite.

#include <sio.h>
#include <stdint.h>
#include <timer.h>

#include "clocks.h"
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
    // The clocks family's: timer 1 kept to 64 bits, the timers' modes to put back, the blanks seen
    uint16_t timer1_last;
    uint64_t timer1_high;
    uint32_t timer0_mode;
    uint32_t timer1_mode;
    uint32_t blanks;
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

// ---- the clocks family's sources (docs/families/Clocks.md) ----

// Timers 0 and 1 are the family's while it runs, their modes put back after: ps2sdk's timer keeps
// timer 2 (timer.h's K_T2_*), the kernel's alarms timer 3. Tn_MODE's CLKS: 0 the bus clock, 2 a
// 256th of it; CUE runs the count.
#define PS2_TIMER_BUS Tn_MODE(0, 0, 0, 0, 0, 1, 0, 0, 0, 0)
#define PS2_TIMER_BY_256 Tn_MODE(2, 0, 0, 0, 0, 1, 0, 0, 0, 0)
#define PS2_BUS_FROM "the bus clock, ps2sdk's kBUSCLK, 147456000, Tn_MODE's CLKS 0 (timer.h)"
#define PS2_STEP_FROM "a timer counts up by one each tick of its clock (ps2sdk's Tn_MODE, timer.h)"
// The GS's CSR, whose VSINT bit (3) the GS sets at each vertical blank, cleared by writing it, as
// libgraph's graph_wait_vsync looks at it (libgs.h's gs_p_csr)
#define PS2_GS_CSR ((volatile uint64_t *)0x12001000u)
#define PS2_GS_VSINT 0x8u

static PlatformClockRead ReadTimer1(uint64_t *count, [[maybe_unused]] char *why,
                                    [[maybe_unused]] size_t why_size) {
    // Kept to 64 bits here: every wait of the family reads it within 20 ms, and it wraps in 114
    const uint16_t now = (uint16_t)*T1_COUNT;
    if (now < g_platform_ps2.timer1_last) {
        g_platform_ps2.timer1_high += 0x10000u;
    }
    g_platform_ps2.timer1_last = now;
    *count = g_platform_ps2.timer1_high + now;
    return PLATFORM_CLOCK_READ;
}

static PlatformClockRead ReadTimer0(uint64_t *count, [[maybe_unused]] char *why,
                                    [[maybe_unused]] size_t why_size) {
    *count = (uint16_t)*T0_COUNT;
    return PLATFORM_CLOCK_READ;
}

static PlatformClockRead ReadSystemTime(uint64_t *count, [[maybe_unused]] char *why,
                                        [[maybe_unused]] size_t why_size) {
    *count = GetTimerSystemTime();
    return PLATFORM_CLOCK_READ;
}

static PlatformClockRead ReadCoreCount(uint64_t *count, [[maybe_unused]] char *why,
                                       [[maybe_unused]] size_t why_size) {
    *count = cpu_ticks();
    return PLATFORM_CLOCK_READ;
}

static const PlatformClock PS2_CLOCKS[] = {
    { "timer 1 at a 256th of the bus clock", PLATFORM_CLOCK_COUNTER, 64u, 147456000u / 256u, 1u,
      "a 256th of the bus clock, ps2sdk's kBUSCLKBY256, 576000, Tn_MODE's CLKS 2 (timer.h)", 1u,
      PS2_STEP_FROM, ReadTimer1, nullptr, nullptr },
    { "timer 0 at the bus clock", PLATFORM_CLOCK_COUNTER, 16u, 147456000u, 1u, PS2_BUS_FROM, 1u,
      PS2_STEP_FROM, ReadTimer0, nullptr, nullptr },
    { "GetTimerSystemTime", PLATFORM_CLOCK_COUNTER, 64u, 147456000u, 1u,
      "the bus clock: ps2sdk's ps2_clock is it over 256, at kBUSCLKBY256 (ps2sdkapi.h, timer.h)",
      0u, nullptr, ReadSystemTime, nullptr, nullptr },
    // Its rate, the EE core's clock, no document read here gives
    { "the EE core's Count", PLATFORM_CLOCK_COUNTER, 32u, 0u, 1u, nullptr, 0u, nullptr,
      ReadCoreCount, nullptr, nullptr },
    { "clock_gettime(CLOCK_MONOTONIC)", PLATFORM_CLOCK_COUNTER, 64u, 1000000000u, 1u,
      "POSIX: clock_gettime counts nanoseconds", 0u, nullptr, ClocksReadMonotonic, nullptr,
      nullptr },
    { "clock_gettime(CLOCK_REALTIME)", PLATFORM_CLOCK_COUNTER, 64u, 1000000000u, 1u,
      "POSIX: clock_gettime counts nanoseconds", 0u, nullptr, ClocksReadRealtime, nullptr,
      nullptr },
    { "time()", PLATFORM_CLOCK_DATE, 64u, 1u, 1u, "POSIX: time counts seconds since 1970", 1u,
      "POSIX: time counts whole seconds", ClocksReadTime, nullptr, nullptr },
};

static bool ClocksOpen([[maybe_unused]] char *why, [[maybe_unused]] size_t why_size) {
    g_platform_ps2.timer0_mode = *T0_MODE;
    g_platform_ps2.timer1_mode = *T1_MODE;
    *T0_MODE = 0;
    *T1_MODE = 0;
    *T0_COUNT = 0;
    *T1_COUNT = 0;
    g_platform_ps2.timer1_last = 0;
    g_platform_ps2.timer1_high = 0;
    *T0_MODE = PS2_TIMER_BUS;
    *T1_MODE = PS2_TIMER_BY_256;
    return true;
}

static void ClocksClose(void) {
    *T0_MODE = g_platform_ps2.timer0_mode;
    *T1_MODE = g_platform_ps2.timer1_mode;
}

static bool BlankOpen([[maybe_unused]] char *why, [[maybe_unused]] size_t why_size) {
    *PS2_GS_CSR = PS2_GS_VSINT;
    g_platform_ps2.blanks = 0;
    return true;
}

static uint32_t Blanks(void) {
    if ((*PS2_GS_CSR & PS2_GS_VSINT) != 0u) {
        *PS2_GS_CSR = PS2_GS_VSINT;
        ++g_platform_ps2.blanks;
    }
    return g_platform_ps2.blanks;
}

static const PlatformClocks PS2 = {
    .sources = PS2_CLOCKS,
    .count = sizeof(PS2_CLOCKS) / sizeof(PS2_CLOCKS[0]),
    .open = ClocksOpen,
    .close = ClocksClose,
    .vblank_open = BlankOpen,
    .vblanks = Blanks,
    .vblank_name = "the GS's VSINT",
    // The debug screen (init_scr) puts the GS in NTSC, interlaced: a field a blank
    .vblank_num = 60000u,
    .vblank_den = 1001u,
    .vblank_from = "NTSC's 60000/1001 fields a second: ps2sdk's init_scr calls SetGsCrt(1, 2, 0), "
                   "NTSC interlaced (libdebug)",
};

const PlatformClocks *PlatformClocksOf(void) {
    return &PS2;
}
