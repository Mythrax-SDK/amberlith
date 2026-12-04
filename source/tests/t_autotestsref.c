// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "../autotestsref.h"
#include "../check.h"
#include "../report.h"
#include "tests.h"

// The judge of the consoles' own suites ported into this program (source/autotestsref.c) against
// answers worked out by hand: what it takes as the console's output and what it names when it is
// not.

static const char *const SUITE = "reference";

static void CheckDecimals(void) {
    static const char LINE[] = "  x 3f800000/-12.50) y 7fffffff/+NaN, 0123456789/+1.00 ab/+2.00";
    char out[sizeof(LINE)];
    const size_t length = AutotestsWithoutDecimals(LINE, strlen(LINE), out, sizeof(out));
    static const char WANT[] = "  x 3f800000) y 7fffffff, 0123456789/+1.00 ab/+2.00";
    CHECK_TRUE(SUITE,
               "autotests: a float's decimal after its 8 hex digits is left out, any other kept",
               CHECK_NONE, length == strlen(WANT) && strcmp(out, WANT) == 0,
               "\"%s\" (%u characters), not \"%s\"", out, (unsigned)length, WANT);
}

static void CheckSame(void) {
    char said[160] = "";
    // The console's ps2autotests printed an infinity's decimal as NaN, and CRLF line ends
    const bool same = AutotestsSame("-- TEST BEGIN\n  eq 7f800000/+inf, 3f800000/+1.00: true\n",
                                    "-- TEST BEGIN\r\n  eq 7f800000/+NaN, 3f800000/+1.00: true\r\n",
                                    true, said, sizeof(said));
    char unfloated[160] = "";
    const bool decimals = !AutotestsSame("a 7f800000/+inf\n", "a 7f800000/+NaN\n", false, unfloated,
                                         sizeof(unfloated)) &&
                          strcmp(unfloated, "line 1 is \"a 7f800000/+inf\", the console printed "
                                            "\"a 7f800000/+NaN\"") == 0;
    CHECK_TRUE(SUITE,
               "autotests: lines alike but for CRLF and floats' decimals are the same; other "
               "decimals count",
               CHECK_NONE, same && decimals,
               "same %d (said \"%.100s\"), decimals %d (said \"%.100s\")", same, said, decimals,
               unfloated);
}

static void CheckDifferences(void) {
    char bit[160] = "";
    const bool bits = !AutotestsSame("a\nb 3f800001/+1.00\nc\n", "a\nb 3f800000/+1.00\nc\n", true,
                                     bit, sizeof(bit)) &&
                      strcmp(bit, "line 2 is \"b 3f800001/+1.00\", the console printed "
                                  "\"b 3f800000/+1.00\"") == 0;
    char shorter[160] = "";
    const bool ended = !AutotestsSame("a\n", "a\n-- TEST END\n", false, shorter, sizeof(shorter)) &&
                       strcmp(shorter, "the output ends at line 2, where the console printed "
                                       "\"-- TEST END\"") == 0;
    char longer[160] = "";
    const bool past = !AutotestsSame("a\nextra\n", "a\n", false, longer, sizeof(longer)) &&
                      strcmp(longer, "line 2 is \"extra\", past the end of what the console "
                                     "printed") == 0;
    CHECK_TRUE(SUITE,
               "autotests: a different bit, an early end and a longer output are named at their "
               "line",
               CHECK_NONE, bits && ended && past,
               "bits %d (\"%.100s\"), ended %d (\"%.100s\"), past %d (\"%.100s\")", bits, bit,
               ended, shorter, past, longer);
}

void RunReferenceAutotests(void) {
    CheckDecimals();
    CheckSame();
    CheckDifferences();
}
