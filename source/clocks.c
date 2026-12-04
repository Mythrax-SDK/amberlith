// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

// Before any header: clock_gettime is POSIX, which glibc and bionic hide from a strict C build
// without this. newlib on the consoles shows it anyway.
#define _POSIX_C_SOURCE 200809L

#include "clocks.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static PlatformClockRead ReadClock(clockid_t clock, const char *name, uint64_t *count, char *why,
                                   size_t why_size) {
    struct timespec now = {0};
    errno = 0;
    if (clock_gettime(clock, &now) != 0) {
        const int error = errno;
        snprintf(why, why_size, "clock_gettime(%s) returned -1 with errno %d (%s)", name, error,
                 strerror(error));
        return error == ENOSYS || error == EINVAL ? PLATFORM_CLOCK_ABSENT : PLATFORM_CLOCK_FAILED;
    }
    if (now.tv_sec < 0 || now.tv_nsec < 0 || now.tv_nsec >= 1000000000L) {
        snprintf(why, why_size, "clock_gettime(%s) gave %lld s and %ld ns, outside a count",
                 name, (long long)now.tv_sec, (long)now.tv_nsec);
        return PLATFORM_CLOCK_FAILED;
    }
    *count = (uint64_t)now.tv_sec * 1000000000u + (uint64_t)now.tv_nsec;
    return PLATFORM_CLOCK_READ;
}

PlatformClockRead ClocksReadMonotonic(uint64_t *count, char *why, size_t why_size) {
    return ReadClock(CLOCK_MONOTONIC, "CLOCK_MONOTONIC", count, why, why_size);
}

PlatformClockRead ClocksReadRealtime(uint64_t *count, char *why, size_t why_size) {
    return ReadClock(CLOCK_REALTIME, "CLOCK_REALTIME", count, why, why_size);
}

PlatformClockRead ClocksReadTime(uint64_t *count, char *why, size_t why_size) {
    errno = 0;
    const time_t now = time(NULL);
    if (now == (time_t)-1) {
        const int error = errno;
        snprintf(why, why_size, "time returned -1 with errno %d (%s)", error, strerror(error));
        return error == ENOSYS ? PLATFORM_CLOCK_ABSENT : PLATFORM_CLOCK_FAILED;
    }
    if (now < 0) {
        snprintf(why, why_size, "time gave %lld, before 1970", (long long)now);
        return PLATFORM_CLOCK_FAILED;
    }
    *count = (uint64_t)now;
    return PLATFORM_CLOCK_READ;
}
