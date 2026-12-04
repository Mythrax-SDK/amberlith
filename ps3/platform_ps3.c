// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

// The PS3's side of platform.h (docs/Frontends.md): its log is lv2's TTY, which a debugging
// console's tools and an emulator print; sockets are the network module's, brought up by PSL1GHT's
// netInitialize; the time sources are the time base, lv2's clocks and the C library's, counted
// against the RSX's vertical blanks; no drawing surface, since its steps run no draw suite.

#include <lv2/systime.h>
#include <net/net.h>
#include <net/netctl.h>
#include <ppu-asm.h>
#include <rsx/gcm_sys.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/systime.h>
#include <sys/tty.h>
#include <sysmodule/sysmodule.h>
#include <sysutil/video.h>

#include "clocks.h"
#include "platform.h"
#include "screen.h"

static struct {
    char error[160];
} g_platform_ps3;

void PlatformLog(const char *line, size_t length) {
    // Channel 0, the one lv2's TTY tools show first. A retail console without a debugger drops
    // it, which is why every line also goes to the report file.
    u32 written = 0;
    sysTtyWrite(0, line, (u32)length, &written);
    sysTtyWrite(0, "\n", 1u, &written);
}

bool PlatformLogIsStandardOutput(void) {
    return false;
}

const char *PlatformError(void) {
    return g_platform_ps3.error;
}

bool PlatformSocketsOpen(void) {
    // The network module, loaded, and its stack brought up on 128 KiB of the program's heap
    const s32 opened = netInitialize();
    if (opened != 0) {
        snprintf(g_platform_ps3.error, sizeof(g_platform_ps3.error),
                 "netInitialize returned 0x%08lx: the network module cannot be brought up from "
                 "this program",
                 (unsigned long)(u32)opened);
        return false;
    }
    return true;
}

void PlatformSocketsClose(void) {
    netDeinitialize();
}

size_t PlatformNetworkOff(char *out, size_t out_size) {
    if (out == nullptr || out_size == 0u) {
        return 0;
    }
    out[0] = '\0';
    if (sysModuleLoad(SYSMODULE_NETCTL) != 0) {
        return 0;
    }
    // A state netctl never gives, so a call that answers without writing one says nothing
    s32 state = -1;
    const s32 started = netCtlInit();
    const s32 asked = started == 0 ? netCtlGetState(&state) : started;
    if (started == 0) {
        netCtlTerm();
    }
    sysModuleUnload(SYSMODULE_NETCTL);
    if (asked == 0 && state == NET_CTL_STATE_Disconnected) {
        snprintf(out, out_size, "netctl says no network is connected (state 0)");
    } else if (asked != 0) {
        snprintf(out, out_size, "netctl has no network state (0x%08lx)", (unsigned long)(u32)asked);
    }
    return strlen(out);
}

// ---- the clocks family's sources (docs/families/Clocks.md) ----

/// The time base's rate: what sys_time_get_timebase_frequency answered on a console, in
/// ps3autotests' expected output.
#define PS3_TIME_BASE_FROM                                                                         \
    "79.8 MHz: sys_time_get_timebase_frequency on a console, 0x4c1a6c0 (ps3autotests, "          \
    "tests/lv2/sys_time/sys_time.expected)"

static PlatformClockRead ReadTimeBase(uint64_t *count, [[maybe_unused]] char *why,
                                      [[maybe_unused]] size_t why_size) {
    // PSL1GHT's own read of the time base, which reads again a low word of nought
    *count = __gettime();
    return PLATFORM_CLOCK_READ;
}

static bool ReportedTimeBase(uint64_t *hz) {
    *hz = sysGetTimebaseFrequency();
    return true;
}

static PlatformClockRead ReadSystemTime(uint64_t *count, char *why, size_t why_size) {
    const s64 now = sysGetSystemTime();
    if (now < 0) {
        snprintf(why, why_size, "sys_time_get_system_time gave %lld", (long long)now);
        return PLATFORM_CLOCK_FAILED;
    }
    *count = (uint64_t)now;
    return PLATFORM_CLOCK_READ;
}

static PlatformClockRead ReadCurrentTime(uint64_t *count, char *why, size_t why_size) {
    u64 seconds = 0;
    u64 nanoseconds = 0;
    const s32 answer = sysGetCurrentTime(&seconds, &nanoseconds);
    if (answer != 0) {
        snprintf(why, why_size, "sys_time_get_current_time answered 0x%08lx",
                 (unsigned long)(u32)answer);
        return PLATFORM_CLOCK_FAILED;
    }
    if (nanoseconds >= 1000000000u || seconds > UINT64_MAX / 1000000000u - 1u) {
        snprintf(why, why_size, "sys_time_get_current_time gave %llu s and %llu ns",
                 (unsigned long long)seconds, (unsigned long long)nanoseconds);
        return PLATFORM_CLOCK_FAILED;
    }
    *count = seconds * 1000000000u + nanoseconds;
    return PLATFORM_CLOCK_READ;
}

static const PlatformClock PS3_CLOCKS[] = {
    { "mftb", PLATFORM_CLOCK_COUNTER, 64u, 79800000u, 1u, PS3_TIME_BASE_FROM, 1u,
      "Power ISA, Book II, the Time Base: an unsigned integer incremented periodically",
      ReadTimeBase, ReportedTimeBase, "sys_time_get_timebase_frequency" },
    // Its unit no public document read here gives: its rate is counted, and unreferenced
    { "sys_time_get_system_time", PLATFORM_CLOCK_COUNTER, 64u, 0u, 1u, nullptr, 0u, nullptr,
      ReadSystemTime, nullptr, nullptr },
    { "sys_time_get_current_time", PLATFORM_CLOCK_COUNTER, 64u, 1000000000u, 1u,
      "its seconds and nanoseconds (PSL1GHT's sysGetCurrentTime, sys/systime.h)", 0u, nullptr,
      ReadCurrentTime, nullptr, nullptr },
    // ps3/libc.c: the monotonic clock over sys_time_get_system_time, taken as microseconds, and
    // the real-time clock over sys_time_get_current_time
    { "clock_gettime(CLOCK_MONOTONIC)", PLATFORM_CLOCK_COUNTER, 64u, 1000000000u, 1u,
      "POSIX: clock_gettime counts nanoseconds", 1000u,
      "ps3/libc.c gives sys_time_get_system_time's microseconds", ClocksReadMonotonic, nullptr,
      nullptr },
    { "clock_gettime(CLOCK_REALTIME)", PLATFORM_CLOCK_COUNTER, 64u, 1000000000u, 1u,
      "POSIX: clock_gettime counts nanoseconds", 0u, nullptr, ClocksReadRealtime, nullptr,
      nullptr },
    { "time()", PLATFORM_CLOCK_DATE, 64u, 1u, 1u, "POSIX: time counts seconds since 1970", 1u,
      "POSIX: time counts whole seconds", ClocksReadTime, nullptr, nullptr },
};

static bool BlankOpen(char *why, size_t why_size) {
    // The display the screens bring up, which the RSX counts its vertical blanks on
    if (!Ps3ScreenUp()) {
        snprintf(why, why_size, "the display did not come up: %s", Ps3ScreenWhy());
        return false;
    }
    return true;
}

static uint32_t Blanks(void) {
    return (uint32_t)gcmGetVBlankCount();
}

/// The machine as each mode of the video output has it: the blanks' rate is the mode's, which the
/// console is already in.
#define PS3_CLOCKS_WITH(num, den, from)                                                            \
    {                                                                                              \
        .sources = PS3_CLOCKS, .count = sizeof(PS3_CLOCKS) / sizeof(PS3_CLOCKS[0]),                \
        .vblank_open = BlankOpen, .vblanks = Blanks, .vblank_name = "gcmGetVBlankCount",           \
        .vblank_num = (num), .vblank_den = (den), .vblank_from = (from),                           \
    }
static const PlatformClocks PS3_59_94 = PS3_CLOCKS_WITH(
    60000u, 1001u,
    "the video output's mode at 59.94 Hz, 60000/1001 (videoGetState, sysutil/video.h)");
static const PlatformClocks PS3_50 =
    PS3_CLOCKS_WITH(50u, 1u, "the video output's mode at 50 Hz (videoGetState, sysutil/video.h)");
static const PlatformClocks PS3_60 =
    PS3_CLOCKS_WITH(60u, 1u, "the video output's mode at 60 Hz (videoGetState, sysutil/video.h)");
static const PlatformClocks PS3_30 =
    PS3_CLOCKS_WITH(30u, 1u, "the video output's mode at 30 Hz (videoGetState, sysutil/video.h)");
static const PlatformClocks PS3_UNKNOWN = PS3_CLOCKS_WITH(0u, 1u, nullptr);

const PlatformClocks *PlatformClocksOf(void) {
    switch (Ps3ScreenRefresh()) {
    case VIDEO_REFRESH_59_94HZ:
        return &PS3_59_94;
    case VIDEO_REFRESH_50HZ:
        return &PS3_50;
    case VIDEO_REFRESH_60HZ:
        return &PS3_60;
    case VIDEO_REFRESH_30HZ:
        return &PS3_30;
    default:
        return &PS3_UNKNOWN;
    }
}
