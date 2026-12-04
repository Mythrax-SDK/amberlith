// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include <stdio.h>

#include "clocks.h"
#include "platform.h"

// The host build's side of platform.h: a PC, whose C library has sockets and clocks, and no
// drawing surface, since its steps run no draw suite.

void PlatformLog(const char *line, size_t length) {
    (void)length;
    puts(line);
}

bool PlatformLogIsStandardOutput(void) {
    return true;
}

const char *PlatformError(void) {
    return "";
}

bool PlatformSocketsOpen(void) {
    return true;
}

void PlatformSocketsClose(void) {}

size_t PlatformNetworkOff(char *out, size_t out_size) {
    // A PC's loopback works with every network down, so there is nothing to ask.
    if (out != NULL && out_size > 0u) {
        out[0] = '\0';
    }
    return 0;
}

// The C library's clocks: a PC lists no display to count them against, so the family times them
// with the first and holds each to its step.
static const PlatformClock HOST_CLOCKS[] = {
    { "clock_gettime(CLOCK_MONOTONIC)", PLATFORM_CLOCK_COUNTER, 64u, 1000000000u, 1u,
      "POSIX: clock_gettime counts nanoseconds", 1u,
      "Linux: clock_getres gives 1 ns where the kernel has high-resolution timers, time(7)",
      ClocksReadMonotonic, NULL, NULL },
    { "clock_gettime(CLOCK_REALTIME)", PLATFORM_CLOCK_COUNTER, 64u, 1000000000u, 1u,
      "POSIX: clock_gettime counts nanoseconds", 1u,
      "Linux: clock_getres gives 1 ns where the kernel has high-resolution timers, time(7)",
      ClocksReadRealtime, NULL, NULL },
    { "time()", PLATFORM_CLOCK_DATE, 64u, 1u, 1u, "POSIX: time counts seconds since 1970", 1u,
      "POSIX: time counts whole seconds", ClocksReadTime, NULL, NULL },
};

static const PlatformClocks HOST = {
    .sources = HOST_CLOCKS,
    .count = sizeof(HOST_CLOCKS) / sizeof(HOST_CLOCKS[0]),
};

const PlatformClocks *PlatformClocksOf(void) {
    return &HOST;
}
