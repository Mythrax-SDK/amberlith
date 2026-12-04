// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include <stdio.h>
#include <string.h>
#include <switch.h>

#include "clocks.h"
#include "platform.h"
#include "sdk.h"

// The console's side of platform.h. The drawing surface is not here: the console's drawing cases
// are its own graphics family, on deko3d, and its steps run no draw suite.

static char error[160];

void PlatformLog(const char *line, size_t length) {
    // The debug string service: an emulator logs it, and a console ignores it unless a debugger
    // listens, which is why every line also goes to the report file.
    svcOutputDebugString(line, length);
}

bool PlatformLogIsStandardOutput(void) {
    return false;
}

const char *PlatformError(void) {
    return error;
}

bool PlatformSocketsOpen(void) {
    const Result opened = socketInitializeDefault();
    if (R_FAILED(opened)) {
        snprintf(error, sizeof(error),
                 "socketInitializeDefault() returned 0x%x: bsd cannot be opened from this program",
                 (unsigned)opened);
        return false;
    }
    return true;
}

void PlatformSocketsClose(void) {
    socketExit();
}

size_t PlatformNetworkOff(char *out, size_t out_size) {
    if (out == NULL || out_size == 0u) {
        return 0;
    }
    out[0] = '\0';
    if (R_FAILED(nifmInitialize(NifmServiceType_User))) {
        return 0;
    }
    bool wireless = true;
    NifmInternetConnectionType type = 0;
    u32 strength = 0;
    NifmInternetConnectionStatus status = NifmInternetConnectionStatus_Connected;
    const Result asked_wireless = nifmIsWirelessCommunicationEnabled(&wireless);
    const Result asked_status = nifmGetInternetConnectionStatus(&type, &strength, &status);
    nifmExit();
    // Eden answers wireless off in its flight mode, its default, and refuses every stream socket
    // then (bsd.cpp); a console's own answer in flight mode is not known here.
    if (R_SUCCEEDED(asked_wireless) && !wireless) {
        snprintf(out, out_size, "nifm says wireless communication is off, the flight mode");
    } else if (R_SUCCEEDED(asked_status) && status != NifmInternetConnectionStatus_Connected) {
        snprintf(out, out_size, "nifm says no connection is up (status %d)", (int)status);
    } else if (R_FAILED(asked_status)) {
        snprintf(out, out_size, "nifm has no connection status (0x%x)", (unsigned)asked_status);
    }
    return strlen(out);
}

// ---- the clocks family's sources (docs/families/Clocks.md) ----

/// The system counter's rate and step: libnx converts its ticks to nanoseconds at 625/12 a tick,
/// one count every tick of 19.2 MHz.
#define SWITCH_TICK_FROM                                                                           \
    "19.2 MHz: libnx's armTicksToNs takes 625/12 ns a tick (switch/arm/counter.h)"
#define SWITCH_TICK_STEP_FROM                                                                      \
    "one count a tick, which libnx's armTicksToNs converts (switch/arm/counter.h)"

static PlatformClockRead ReadSystemCounter(uint64_t *count, char *why, size_t why_size) {
    (void)why;
    (void)why_size;
    *count = armGetSystemTick();
    return PLATFORM_CLOCK_READ;
}

static bool ReportedSystemCounter(uint64_t *hz) {
    *hz = armGetSystemTickFreq();
    return true;
}

static PlatformClockRead ReadKernelTick(uint64_t *count, char *why, size_t why_size) {
    (void)why;
    (void)why_size;
    *count = svcGetSystemTick();
    return PLATFORM_CLOCK_READ;
}

/// A date of nn::time's, which @p result answered with @p seconds.
static PlatformClockRead DateOf(uint32_t result, int64_t seconds, const char *call,
                                uint64_t *count, char *why, size_t why_size) {
    if (R_FAILED(result)) {
        snprintf(why, why_size, "%s returned 0x%x", call, (unsigned)result);
        return PLATFORM_CLOCK_FAILED;
    }
    if (seconds < 0) {
        snprintf(why, why_size, "%s gave %lld, before its epoch", call, (long long)seconds);
        return PLATFORM_CLOCK_FAILED;
    }
    *count = (uint64_t)seconds;
    return PLATFORM_CLOCK_READ;
}

// Through the SDK's functions (sdk.h): a machine that answers nn::time in a game's code answers
// these, and the IPC mode's own code asks time:u.
static PlatformClockRead ReadUserClock(uint64_t *count, char *why, size_t why_size) {
    int64_t now = 0;
    const uint32_t result = NnTimeUserGetCurrentTime(&now);
    return DateOf(result, now, "nn::time::StandardUserSystemClock::GetCurrentTime", count, why,
                  why_size);
}

static PlatformClockRead ReadSteadyClock(uint64_t *count, char *why, size_t why_size) {
    TimeSteadyClockTimePoint point = { 0 };
    const uint32_t result = NnTimeSteadyGetCurrentTimePoint(&point);
    return DateOf(result, point.time_point, "nn::time::StandardSteadyClock::GetCurrentTimePoint",
                  count, why, why_size);
}

static const PlatformClock SWITCH_CLOCKS[] = {
    { "CNTPCT_EL0", PLATFORM_CLOCK_COUNTER, 64u, 19200000u, 1u, SWITCH_TICK_FROM, 1u,
      SWITCH_TICK_STEP_FROM, ReadSystemCounter, ReportedSystemCounter, "CNTFRQ_EL0" },
    { "svcGetSystemTick", PLATFORM_CLOCK_COUNTER, 64u, 19200000u, 1u,
      "the system tick libnx's armTicksToNs converts at 625/12 ns, 19.2 MHz (switch/kernel/svc.h, "
      "switch/arm/counter.h)",
      1u, SWITCH_TICK_STEP_FROM, ReadKernelTick, NULL, NULL },
    // libnx's clock_gettime: the system counter since the start, in nanoseconds cut to a multiple
    // of 52, its resolution (newlib.c, __syscall_clock_gettime and nsec_clockres)
    { "clock_gettime(CLOCK_MONOTONIC)", PLATFORM_CLOCK_COUNTER, 64u, 1000000000u, 1u,
      "POSIX: clock_gettime counts nanoseconds", 52u,
      "libnx's clock_gettime cuts its nanoseconds to 1000000000 / 19200000, 52 (nx/source/runtime/"
      "newlib.c, nsec_clockres)",
      ClocksReadMonotonic, NULL, NULL },
    { "clock_gettime(CLOCK_REALTIME)", PLATFORM_CLOCK_COUNTER, 64u, 1000000000u, 1u,
      "POSIX: clock_gettime counts nanoseconds", 52u,
      "libnx's clock_gettime cuts its nanoseconds to 1000000000 / 19200000, 52 (nx/source/runtime/"
      "newlib.c, nsec_clockres)",
      ClocksReadRealtime, NULL, NULL },
    { "nn::time::StandardUserSystemClock::GetCurrentTime", PLATFORM_CLOCK_DATE, 64u, 1u, 1u,
      "nn::time's PosixTime counts seconds since 1970 (libnx's timeGetCurrentTime)", 1u,
      "whole seconds", ReadUserClock, NULL, NULL },
    { "nn::time::StandardSteadyClock::GetCurrentTimePoint", PLATFORM_CLOCK_DATE, 64u, 1u, 1u,
      "the steady clock's time point counts seconds (libnx's TimeSteadyClockTimePoint, "
      "switch/services/time.h)",
      1u, "whole seconds", ReadSteadyClock, NULL, NULL },
    { "time()", PLATFORM_CLOCK_DATE, 64u, 1u, 1u, "POSIX: time counts seconds since 1970", 1u,
      "POSIX: time counts whole seconds", ClocksReadTime, NULL, NULL },
};

/// The display's vertical blank: vi's vsync event of the default display, looked at with no wait.
static struct {
    bool vi_up;
    bool display_up;
    bool event_up;
    ViDisplay display;
    Event vsync;
    uint32_t blanks;
} g_switch_blank;

static void BlankClose(void) {
    if (g_switch_blank.event_up) {
        eventClose(&g_switch_blank.vsync);
    }
    if (g_switch_blank.display_up) {
        viCloseDisplay(&g_switch_blank.display);
    }
    if (g_switch_blank.vi_up) {
        viExit();
    }
    memset(&g_switch_blank, 0, sizeof(g_switch_blank));
}

static bool BlankOpen(char *why, size_t why_size) {
    memset(&g_switch_blank, 0, sizeof(g_switch_blank));
    Result rc = viInitialize(ViServiceType_Default);
    const char *step = "viInitialize(Default)";
    g_switch_blank.vi_up = R_SUCCEEDED(rc);
    if (g_switch_blank.vi_up) {
        step = "viOpenDefaultDisplay";
        rc = viOpenDefaultDisplay(&g_switch_blank.display);
        g_switch_blank.display_up = R_SUCCEEDED(rc);
    }
    if (g_switch_blank.display_up) {
        step = "viGetDisplayVsyncEvent";
        rc = viGetDisplayVsyncEvent(&g_switch_blank.display, &g_switch_blank.vsync);
        g_switch_blank.event_up = R_SUCCEEDED(rc);
    }
    if (!g_switch_blank.event_up) {
        snprintf(why, why_size, "%s returned 0x%x", step, (unsigned)rc);
        BlankClose();
        return false;
    }
    return true;
}

static uint32_t Blanks(void) {
    if (R_SUCCEEDED(eventWait(&g_switch_blank.vsync, 0))) {
        if (!g_switch_blank.vsync.autoclear) {
            eventClear(&g_switch_blank.vsync);
        }
        ++g_switch_blank.blanks;
    }
    return g_switch_blank.blanks;
}

static const PlatformClocks SWITCH = {
    .sources = SWITCH_CLOCKS,
    .count = sizeof(SWITCH_CLOCKS) / sizeof(SWITCH_CLOCKS[0]),
    .vblank_open = BlankOpen,
    .vblank_close = BlankClose,
    .vblanks = Blanks,
    .vblank_name = "vi's vsync event",
    // No public document gives the panel's or the dock's refresh to its digits
    .vblank_num = 0u,
    .vblank_den = 1u,
    .vblank_from = NULL,
};

const PlatformClocks *PlatformClocksOf(void) {
    return &SWITCH;
}
