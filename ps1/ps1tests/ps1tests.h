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

/// The suite's assertEqualsWithComment (common/test.h): "pass - <function>" when @p given is
/// @p expected and the program is not between PtMultipleBegin and PtMultipleEnd, else a line that
/// fails with both values and @p comment, which the console never printed.
bool PtAssertEquals(const char *function, int line, const char *given_text, const char *expected_text,
                    uint32_t given, uint32_t expected, const char *comment);
#define assertEqualsWithComment(given, expected, comment)                                          \
    PtAssertEquals(__func__, __LINE__, #given, #expected, (uint32_t)(given), (uint32_t)(expected), \
                   (comment)[0] == '\0' ? "" : " - (" #comment ")")
// Each names its own arguments, so a failing line shows them as the test wrote them
#define assertEquals(given, expected)                                                              \
    PtAssertEquals(__func__, __LINE__, #given, #expected, (uint32_t)(given), (uint32_t)(expected), "")
#define assertTrue(given) PtAssertEquals(__func__, __LINE__, #given, "true", (uint32_t)(given), 1u, "")
#define assertFalse(given) PtAssertEquals(__func__, __LINE__, #given, "false", (uint32_t)(given), 0u, "")

/// The suite's TEST_MULTIPLE_BEGIN and TEST_MULTIPLE_END: the assertions between them print one
/// "pass - <function>" when none of them failed.
void PtMultipleBegin(void);
bool PtMultipleEnd(const char *function);
#define TEST_MULTIPLE_BEGIN() PtMultipleBegin()
#define TEST_MULTIPLE_END() PtMultipleEnd(__func__)

/// One program of the suite: its name there ("dma/otc-test"), its body (the suite's main, without
/// the loop it ends in), the console's output for it, and what the tool that saved that output put
/// before each of its lines, which the program does not print (cpu/cop's "% "), nullptr for none
typedef struct {
    const char *name;
    void (*main)(void);
    const char *console;
    const char *mark;
} PtProgram;

/// The ported programs, in the suite's order
extern const PtProgram PT_PROGRAMS[];
extern const size_t PT_PROGRAM_COUNT;

void PtCpuCodeInIo(void);
void PtCpuCop(void);
void PtDmaDpcr(void);
void PtDmaOtcTest(void);
void PtGpuGp0E1(void);
void PtGpuMaskBit(void);
void PtSpuMemoryTransfer(void);

/// Each of @p count programs as one case of the suite `ps1tests`, named as the suite names it and
/// judged exactly against the console's output.
void PtRun(const PtProgram *programs, size_t count);
