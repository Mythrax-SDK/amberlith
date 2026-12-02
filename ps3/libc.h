// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

// What PSL1GHT's C library leaves out of the POSIX the engine calls, which ps3.mk puts before every
// source (-include) so the engine compiles unchanged: its newlib has no clock_gettime and no
// nanosleep (no _POSIX_TIMERS), which ps3/libc.c gives over lv2's own clock and sleep; and its
// sys/socket.h names struct timeval without declaring it first.

#pragma once

#include <sys/time.h>
#include <time.h>

#ifndef CLOCK_MONOTONIC
/// The value newlib gives it where it has the monotonic clock.
#define CLOCK_MONOTONIC ((clockid_t)4)
#endif

/// CLOCK_REALTIME from lv2's sys_time_get_current_time, CLOCK_MONOTONIC from the system's time
/// since it started (sys_time_get_system_time), in microseconds; any other clock is EINVAL.
int clock_gettime(clockid_t clock, struct timespec *now);

/// lv2's sys_timer_usleep for @p wanted, rounded up to the microsecond. @p left, when given, is
/// set to nought: lv2 has no signals to cut a sleep short.
int nanosleep(const struct timespec *wanted, struct timespec *left);
