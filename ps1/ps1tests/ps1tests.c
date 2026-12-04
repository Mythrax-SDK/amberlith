// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ps1tests.h"

#include <stdarg.h>
#include <stdio.h>

#include "autotestsref.h"
#include "report.h"

// The largest output the console printed for one of the ported programs is 481 bytes
// (dma/otc-test); the suite's largest, dma/chopping's, is 13889
#define PT_CAPTURE (16u * 1024u)

static const char *const SUITE = "ps1tests";

static struct {
    char capture[PT_CAPTURE];
    size_t length;
    bool overflow;
    // common/test.c's __test
    bool quiet;
    int failed;
    char detail[512];
} g_tests;

void PtPrintf(const char *format, ...) {
    const size_t left = sizeof(g_tests.capture) - g_tests.length;
    va_list args;
    va_start(args, format);
    const int wrote = vsnprintf(g_tests.capture + g_tests.length, left, format, args);
    va_end(args);
    if (wrote < 0 || (size_t)wrote >= left) {
        g_tests.overflow = true;
        g_tests.length = sizeof(g_tests.capture) - 1u;
        return;
    }
    g_tests.length += (size_t)wrote;
}

bool PtAssertEquals(const char *function, int line, const char *given_text, const char *expected_text,
                    uint32_t given, uint32_t expected) {
    if (given == expected) {
        if (!g_tests.quiet) {
            PtPrintf("pass - %s\n", function);
        }
        return true;
    }
    ++g_tests.failed;
    PtPrintf("fail - %s:%d `%s == %s`, given: 0x%lx, expected: 0x%lx \n", function, line, given_text,
             expected_text, (unsigned long)given, (unsigned long)expected);
    return false;
}

void PtMultipleBegin(void) {
    g_tests.quiet = true;
}

bool PtMultipleEnd(const char *function) {
    const bool passed = g_tests.failed == 0;
    g_tests.quiet = false;
    g_tests.failed = 0;
    if (passed) {
        PtPrintf("pass - %s\n", function);
    }
    return passed;
}

void PtRun(const PtProgram *programs, size_t count) {
    for (size_t i = 0u; i < count; ++i) {
        const PtProgram *const program = &programs[i];
        if (!ReportStart(SUITE, program->name)) {
            continue;
        }
        g_tests.length = 0u;
        g_tests.capture[0] = '\0';
        g_tests.overflow = false;
        g_tests.quiet = false;
        g_tests.failed = 0;
        program->main();
        bool same = false;
        if (g_tests.overflow) {
            snprintf(g_tests.detail, sizeof(g_tests.detail),
                     "the program printed more than the %u bytes kept of its output", PT_CAPTURE - 1u);
        } else {
            same = AutotestsSame(g_tests.capture, program->console, false, g_tests.detail,
                                 sizeof(g_tests.detail));
        }
        ReportCaseFrom(SUITE, program->name, CHECK_EXACT, REPORT_FROM_CONSOLE, same,
                       same ? nullptr : g_tests.detail);
    }
}
