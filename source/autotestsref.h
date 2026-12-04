// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/// The judge of a console's own test suite ported into this program (docs/Autotests.md): what a
/// ported program printed against what the console printed for the suite's own build of it, its
/// .expected. Touches no library function but snprintf, so the reference suite pins it on the
/// host with answers worked out by hand.

/// Whether @p got is what the console printed, @p console, line by line, as the suite's own runner
/// compares them: text, with CRLF read as LF. With @p floats, the decimal the C library wrote after
/// each float's bits ("3f800000/+1.00", "7f800000/+NaN") is left out of both sides first: the bits
/// are the machine's answer, the decimal the console's library's reading of them, which this
/// program's library writes in its own way (an infinity as "inf", where the console's printed
/// "NaN"). When they differ, @p detail (of @p size bytes) says the first line where they part.
bool AutotestsSame(const char *got, const char *console, bool floats, char *detail, size_t size);

/// The length of @p line (of @p length bytes, no line end) with each float's decimal left out, as
/// AutotestsSame reads it, written to @p out (of @p size bytes, at least @p length + 1): an 8-digit
/// lower-case hex word, then "/", a sign and "NaN", "nan" or "inf", or digits, a point and digits,
/// keeps the word alone.
size_t AutotestsWithoutDecimals(const char *line, size_t length, char *out, size_t size);

#ifdef __cplusplus
}
#endif
