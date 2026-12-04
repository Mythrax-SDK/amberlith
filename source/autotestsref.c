// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "autotestsref.h"

#include <stdio.h>
#include <string.h>

// The longest line any of the suites prints is 534 characters (ps2autotests' 97469ff); a line past
// this is compared as it is, its decimals kept.
#define AUTOTESTS_LINE 1024u

static bool IsHexDigit(char c) {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
}

static bool IsDigit(char c) {
    return c >= '0' && c <= '9';
}

// How many characters of a float's decimal start at @p at, "/", a sign, then "NaN", "nan" or
// "inf", or digits, a point and digits; 0 when what is there is not one.
static size_t DecimalAt(const char *at, size_t left) {
    if (left < 3u || at[0] != '/' || (at[1] != '+' && at[1] != '-')) {
        return 0u;
    }
    // The console's library wrote NaN for an infinity and a NaN alike; newlib writes inf and nan
    if (left >= 5u && (memcmp(at + 2, "NaN", 3) == 0 || memcmp(at + 2, "nan", 3) == 0 ||
                       memcmp(at + 2, "inf", 3) == 0)) {
        return 5u;
    }
    size_t i = 2u;
    while (i < left && IsDigit(at[i])) {
        ++i;
    }
    if (i == 2u || i >= left || at[i] != '.') {
        return 0u;
    }
    const size_t point = i++;
    while (i < left && IsDigit(at[i])) {
        ++i;
    }
    return i > point + 1u ? i : 0u;
}

size_t AutotestsWithoutDecimals(const char *line, size_t length, char *out, size_t size) {
    size_t written = 0u;
    size_t run = 0u; // the hex digits just before line[i]: a float's bits are a word of 8
    size_t i = 0u;
    while (i < length && written + 1u < size) {
        const size_t skip = run == 8u ? DecimalAt(line + i, length - i) : 0u;
        if (skip > 0u) {
            i += skip;
            run = 0u;
            continue;
        }
        run = IsHexDigit(line[i]) ? run + 1u : 0u;
        out[written++] = line[i++];
    }
    out[written] = '\0';
    return written;
}

// The next line of @p text from @p *at, without its end (LF, or CRLF read as LF): its start and
// length, false past the end.
static bool NextLine(const char *text, size_t *at, const char **line, size_t *length) {
    if (text[*at] == '\0') {
        return false;
    }
    const char *start = text + *at;
    const char *end = strchr(start, '\n');
    size_t n = end ? (size_t)(end - start) : strlen(start);
    *at += n + (end ? 1u : 0u);
    if (n > 0u && start[n - 1u] == '\r') {
        --n;
    }
    *line = start;
    *length = n;
    return true;
}

static const char *Read(const char *line, size_t length, bool floats, char *buffer, size_t *out) {
    if (!floats || length >= AUTOTESTS_LINE) {
        *out = length;
        return line;
    }
    *out = AutotestsWithoutDecimals(line, length, buffer, AUTOTESTS_LINE);
    return buffer;
}

// How much of a line a detail shows: its first 120 characters, as tools/autotests.py does
static int Shown(size_t length) {
    return (int)(length < 120u ? length : 120u);
}

bool AutotestsSame(const char *got, const char *console, bool floats, char *detail, size_t size) {
    static char got_line[AUTOTESTS_LINE];
    static char console_line[AUTOTESTS_LINE];
    size_t got_at = 0u;
    size_t console_at = 0u;
    for (unsigned number = 1u;; ++number) {
        const char *a = NULL;
        const char *b = NULL;
        size_t a_length = 0u;
        size_t b_length = 0u;
        const bool has_a = NextLine(got, &got_at, &a, &a_length);
        const bool has_b = NextLine(console, &console_at, &b, &b_length);
        if (!has_a && !has_b) {
            return true;
        }
        if (!has_a) {
            snprintf(detail, size, "the output ends at line %u, where the console printed \"%.*s\"",
                     number, Shown(b_length), b);
            return false;
        }
        if (!has_b) {
            snprintf(detail, size, "line %u is \"%.*s\", past the end of what the console printed",
                     number, Shown(a_length), a);
            return false;
        }
        size_t a_read = 0u;
        size_t b_read = 0u;
        const char *x = Read(a, a_length, floats, got_line, &a_read);
        const char *y = Read(b, b_length, floats, console_line, &b_read);
        if (a_read != b_read || memcmp(x, y, a_read) != 0) {
            snprintf(detail, size, "line %u is \"%.*s\", the console printed \"%.*s\"", number,
                     Shown(a_length), a, Shown(b_length), b);
            return false;
        }
    }
}
