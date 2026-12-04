// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "platform.h"

#ifdef __cplusplus
extern "C" {
#endif

// The C library's clocks, which a frontend lists among its machine's time sources
// (PlatformClocksOf, docs/families/Clocks.md) with what its own library documents of them: each
// reads one into a count, and says what the library answered when it cannot.

/// clock_gettime(CLOCK_MONOTONIC), in nanoseconds. Absent where the library answers ENOSYS or
/// EINVAL, which is how a library with no such clock says so.
PlatformClockRead ClocksReadMonotonic(uint64_t *count, char *why, size_t why_size);

/// clock_gettime(CLOCK_REALTIME), in nanoseconds since 1970.
PlatformClockRead ClocksReadRealtime(uint64_t *count, char *why, size_t why_size);

/// time(), the date in seconds since 1970.
PlatformClockRead ClocksReadTime(uint64_t *count, char *why, size_t why_size);

#ifdef __cplusplus
}
#endif
