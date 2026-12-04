// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

// The 3DS's side of platform.h (docs/Frontends.md): its log is the kernel's debug string, which an
// emulator logs; sockets are soc:U, brought up with a buffer of their own; its time sources are
// the system tick, osGetTime and the C library's, counted against GSP's VBlank0 event; no drawing
// surface, since its steps run no draw suite.

#include <3ds.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "clocks.h"
#include "platform.h"

// soc:U takes the memory its sockets work in from the program, page aligned, for as long as it is
// up: 1 MiB, the size libctru's own examples give it.
#define PLATFORM_3DS_SOC_SIZE 0x100000u

static struct {
    alignas(0x1000) uint8_t soc[PLATFORM_3DS_SOC_SIZE];
    char error[160];
    // The clocks family's: the top screen's vertical blanks, counted by GSP's callback on its own
    // thread
    alignas(64) _Atomic uint32_t blanks;
} g_platform_3ds;

void PlatformLog(const char *line, size_t length) {
    // A console without a debugger attached drops it, which is why every line also goes to the
    // report file.
    svcOutputDebugString(line, (s32)length);
}

bool PlatformLogIsStandardOutput(void) {
    return false;
}

const char *PlatformError(void) {
    return g_platform_3ds.error;
}

bool PlatformSocketsOpen(void) {
    const Result opened = socInit((u32 *)(void *)g_platform_3ds.soc, PLATFORM_3DS_SOC_SIZE);
    if (R_FAILED(opened)) {
        snprintf(g_platform_3ds.error, sizeof(g_platform_3ds.error),
                 "socInit(%u bytes) returned 0x%08lx: soc:U cannot be opened from this program",
                 PLATFORM_3DS_SOC_SIZE, (unsigned long)opened);
        return false;
    }
    return true;
}

void PlatformSocketsClose(void) {
    socExit();
}

size_t PlatformNetworkOff(char *out, size_t out_size) {
    if (out == nullptr || out_size == 0u) {
        return 0;
    }
    out[0] = '\0';
    if (R_FAILED(acInit())) {
        return 0;
    }
    u32 status = 0;
    const Result asked = ACU_GetWifiStatus(&status);
    acExit();
    if (R_SUCCEEDED(asked) && status == 0u) {
        snprintf(out, out_size, "ac:u says no wireless network is connected (status 0)");
    } else if (R_FAILED(asked)) {
        snprintf(out, out_size, "ac:u has no wireless status (0x%08lx)", (unsigned long)asked);
    }
    return strlen(out);
}

// ---- the clocks family's sources (docs/families/Clocks.md) ----

static PlatformClockRead ReadSystemTick(uint64_t *count, [[maybe_unused]] char *why,
                                        [[maybe_unused]] size_t why_size) {
    *count = svcGetSystemTick();
    return PLATFORM_CLOCK_READ;
}

static PlatformClockRead ReadOsTime(uint64_t *count, [[maybe_unused]] char *why,
                                    [[maybe_unused]] size_t why_size) {
    *count = osGetTime();
    return PLATFORM_CLOCK_READ;
}

static const PlatformClock CTR_CLOCKS[] = {
    { "svcGetSystemTick", PLATFORM_CLOCK_COUNTER, 64u, SYSCLOCK_ARM11, 1u,
      "the ARM11's 268111856 Hz, which libctru's CPU_TICKS_PER_MSEC divides the tick by "
      "(SYSCLOCK_ARM11, 3ds/os.h)",
      0u, nullptr, ReadSystemTick, nullptr, nullptr },
    { "osGetTime", PLATFORM_CLOCK_COUNTER, 64u, 1000u, 1u,
      "milliseconds since 1900 (libctru's osGetTime, 3ds/os.h)", 1u, "one millisecond, its unit",
      ReadOsTime, nullptr, nullptr },
    { "clock_gettime(CLOCK_MONOTONIC)", PLATFORM_CLOCK_COUNTER, 64u, 1000000000u, 1u,
      "POSIX: clock_gettime counts nanoseconds", 0u, nullptr, ClocksReadMonotonic, nullptr,
      nullptr },
    { "clock_gettime(CLOCK_REALTIME)", PLATFORM_CLOCK_COUNTER, 64u, 1000000000u, 1u,
      "POSIX: clock_gettime counts nanoseconds", 0u, nullptr, ClocksReadRealtime, nullptr,
      nullptr },
    { "time()", PLATFORM_CLOCK_DATE, 64u, 1u, 1u, "POSIX: time counts seconds since 1970", 1u,
      "POSIX: time counts whole seconds", ClocksReadTime, nullptr, nullptr },
};

static void BlankCalled([[maybe_unused]] void *data) {
    atomic_fetch_add_explicit(&g_platform_3ds.blanks, 1u, memory_order_relaxed);
}

static bool BlankOpen([[maybe_unused]] char *why, [[maybe_unused]] size_t why_size) {
    atomic_store_explicit(&g_platform_3ds.blanks, 0u, memory_order_relaxed);
    gspSetEventCallback(GSPGPU_EVENT_VBlank0, BlankCalled, nullptr, false);
    return true;
}

static void BlankClose(void) {
    gspSetEventCallback(GSPGPU_EVENT_VBlank0, nullptr, nullptr, false);
}

static uint32_t Blanks(void) {
    return atomic_load_explicit(&g_platform_3ds.blanks, memory_order_relaxed);
}

static const PlatformClocks CTR = {
    .sources = CTR_CLOCKS,
    .count = sizeof(CTR_CLOCKS) / sizeof(CTR_CLOCKS[0]),
    .vblank_open = BlankOpen,
    .vblank_close = BlankClose,
    .vblanks = Blanks,
    .vblank_name = "GSP's VBlank0 event",
    // No document read here gives the top screen's refresh to its digits
    .vblank_num = 0u,
    .vblank_den = 1u,
    .vblank_from = nullptr,
};

const PlatformClocks *PlatformClocksOf(void) {
    return &CTR;
}
