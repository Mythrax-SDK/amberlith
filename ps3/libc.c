// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

// The clock and the sleep PSL1GHT's newlib leaves out (ps3/libc.h), over lv2's own calls, as its
// gettimeofday and usleep already are: so the system suite's clock case asks the PS3's kernel what
// it asks of every other machine's C library.

#include <errno.h>
#include <lv2/systime.h>
#include <stdint.h>
#include <sys/lv2errno.h>
#include <sys/systime.h>

#include "libc.h"

/// -1, with errno from lv2's error @p code, which is negative; EIO for a code lv2 does not give.
static int Lv2Failed(s32 code) {
    if (lv2errno(code) >= 0) {
        errno = EIO;
    }
    return -1;
}

int clock_gettime(clockid_t clock, struct timespec *now) {
    if (now == nullptr) {
        errno = EFAULT;
        return -1;
    }
    if (clock == CLOCK_REALTIME) {
        u64 seconds = 0;
        u64 nanoseconds = 0;
        const s32 read = sysGetCurrentTime(&seconds, &nanoseconds);
        if (read != 0) {
            return Lv2Failed(read);
        }
        now->tv_sec = (time_t)seconds;
        now->tv_nsec = (long)nanoseconds;
        return 0;
    }
    if (clock == CLOCK_MONOTONIC) {
        const s64 microseconds = sysGetSystemTime();
        now->tv_sec = (time_t)(microseconds / 1000000);
        now->tv_nsec = (long)(microseconds % 1000000) * 1000L;
        return 0;
    }
    errno = EINVAL;
    return -1;
}

int nanosleep(const struct timespec *wanted, struct timespec *left) {
    if (wanted == nullptr) {
        errno = EFAULT;
        return -1;
    }
    if (wanted->tv_sec < 0 || wanted->tv_nsec < 0 || wanted->tv_nsec >= 1000000000L) {
        errno = EINVAL;
        return -1;
    }
    // sys_timer_usleep takes 32 bits of microseconds, about 71 minutes: a longer sleep is several
    uint64_t microseconds =
        (uint64_t)wanted->tv_sec * 1000000u + ((uint64_t)wanted->tv_nsec + 999u) / 1000u;
    while (microseconds > 0u) {
        const u32 now = microseconds > UINT32_MAX ? UINT32_MAX : (u32)microseconds;
        const s32 slept = sysUsleep(now);
        if (slept != 0) {
            return Lv2Failed(slept);
        }
        microseconds -= now;
    }
    if (left != nullptr) {
        *left = (struct timespec){0};
    }
    return 0;
}
