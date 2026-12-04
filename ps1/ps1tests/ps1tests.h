// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <stddef.h>
#include <stdint.h>

// The PS1's port of ps1-tests (docs/Autotests.md, "The port"): each program of the suite as its
// author wrote it, in this program's C, with what it took from its SDK written here (hw.h), and
// judged against what a console printed for it, its psx.log (source/autotestsref.c). A test keeps
// the suite's name for it, since the console's output names it.

/// The suite's printf, caught for the judge
[[gnu::format(printf, 1, 2)]] void PtPrintf(const char *format, ...);

/// The suite's assertEquals (common/test.h): "pass - <function>" when @p given is @p expected and
/// the program is not between PtMultipleBegin and PtMultipleEnd, else a line that fails with both
/// values, which the console never printed.
bool PtAssertEquals(const char *function, int line, const char *given_text, const char *expected_text,
                    uint32_t given, uint32_t expected);
#define assertEquals(given, expected)                                                              \
    PtAssertEquals(__func__, __LINE__, #given, #expected, (uint32_t)(given), (uint32_t)(expected))

/// The suite's TEST_MULTIPLE_BEGIN and TEST_MULTIPLE_END: the assertions between them print one
/// "pass - <function>" when none of them failed.
void PtMultipleBegin(void);
bool PtMultipleEnd(const char *function);
#define TEST_MULTIPLE_BEGIN() PtMultipleBegin()
#define TEST_MULTIPLE_END() PtMultipleEnd(__func__)

/// One program of the suite: its name there ("dma/otc-test"), its body (the suite's main, without
/// the loop it ends in), and the console's output for it
typedef struct {
    const char *name;
    void (*main)(void);
    const char *console;
} PtProgram;

/// The ported programs, in the suite's order
extern const PtProgram PT_PROGRAMS[];
extern const size_t PT_PROGRAM_COUNT;

void PtDmaOtcTest(void);
void PtGpuGp0E1(void);
void PtGpuMaskBit(void);

/// Each of @p count programs as one case of the suite `ps1tests`, named as the suite names it and
/// judged exactly against the console's output.
void PtRun(const PtProgram *programs, size_t count);
