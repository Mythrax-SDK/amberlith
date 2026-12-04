// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../check.h"
#include "../clocksref.h"
#include "../report.h"
#include "tests.h"

// The clocks family's judges (clocksref.c) against answers worked out by hand: the reads of a
// counter that a machine keeping it right gives, at the speeds a processor reads it, and those of
// the timer defects this family is there for: a counter at the wrong rate or in coarse steps, a
// clock that goes back, a sleep that ends early, a date that stays or runs at another speed.

static const char *const SUITE = "reference";

static const ClocksRate SYSTEM_TICK = { 19200000u, 1u };
static const ClocksRate TIME_BASE = { 79800000u, 1u };
static const ClocksRate NANOSECONDS = { 1000000000u, 1u };
static const ClocksRate NTSC = { 60000u, 1001u };
static const ClocksRate SIXTY = { 60u, 1u };
static const ClocksRate NONE = { 0u, 1u };

/// The steps of reads @p reads apart, @p count of them, of a counter @p bits wide.
static ClocksSteps StepsOf(const uint64_t reads[], size_t count, uint32_t bits) {
    ClocksSteps steps = { 0 };
    for (size_t i = 1; i < count; ++i) {
        ClocksStepsAdd(&steps, reads[i - 1u], reads[i], bits);
    }
    return steps;
}

static void CheckWraps(void) {
    // A 16-bit counter read across its wrap moves forward; one step short of a whole range is a
    // step back, as is a 64-bit count that comes back lower.
    const bool forward = ClocksForward(0xFFF0u, 0x0010u, 16u) == 0x20u &&
                         !ClocksWentBack(0xFFF0u, 0x0010u, 16u);
    const bool back16 = ClocksWentBack(0x0010u, 0xFFF0u, 16u);
    const bool back64 = ClocksWentBack(100u, 99u, 64u) && ClocksForward(3u, 5u, 64u) == 2u &&
                        !ClocksWentBack(UINT64_MAX - 1u, UINT64_MAX, 64u);
    CHECK_TRUE(SUITE,
               "clocks: a counter narrower than 64 bits moves forward across its wrap, and a count "
               "that comes back lower is a step back",
               CHECK_NONE, forward && back16 && back64, "forward %d, back16 %d, back64 %d", forward,
               back16, back64);
}

static void CheckStepJudge(void) {
    char said[320];
    // The system tick read faster than it counts: steps of nought and one.
    static const uint64_t TICK[] = { 1000, 1000, 1001, 1001, 1002, 1003, 1003, 1004 };
    ClocksSteps steps = StepsOf(TICK, sizeof(TICK) / sizeof(TICK[0]), 64u);
    const bool tick = ClocksJudgeStep(&steps, 1u, said, sizeof(said)) == CLOCKS_PASS &&
                      strstr(said, "3 of 7 steps were nought") == said &&
                      strstr(said, "is 1, expected 1") != NULL && ClocksJudgeBack(&steps, said,
                                                                                    sizeof(said));
    // libnx's clock_gettime, read fast: nanoseconds cut to 52, and 64 at the turn of a second.
    static const uint64_t LIBNX[] = { 999999884, 999999884, 999999936, 1000000000, 1000000052,
                                      1000000052, 1000000104 };
    steps = StepsOf(LIBNX, sizeof(LIBNX) / sizeof(LIBNX[0]), 64u);
    const bool libnx = ClocksJudgeStep(&steps, 52u, said, sizeof(said)) == CLOCKS_PASS;
    // A 19.2 MHz counter a machine moves 4 ms at a time, read fast.
    static const uint64_t COARSE[] = { 0, 0, 0, 76800, 76800, 76800, 153600 };
    steps = StepsOf(COARSE, sizeof(COARSE) / sizeof(COARSE[0]), 64u);
    const bool coarse = ClocksJudgeStep(&steps, 1u, said, sizeof(said)) == CLOCKS_FAIL &&
                        strstr(said, "step past nought is 76800, expected 1") != NULL;
    // A counter at the processor's own clock, read 7 to 10 counts apart: every step a multiple
    // of one. The same reads of a counter that moves 4 at a time share 4.
    static const uint64_t SLOW[] = { 0, 7, 16, 24, 34, 41 };
    steps = StepsOf(SLOW, sizeof(SLOW) / sizeof(SLOW[0]), 16u);
    const bool slow = ClocksJudgeStep(&steps, 1u, said, sizeof(said)) == CLOCKS_PASS &&
                      strstr(said, "no two of 6 reads came within one count") == said;
    static const uint64_t SLOW_BY_4[] = { 0, 8, 20, 28, 44 };
    steps = StepsOf(SLOW_BY_4, sizeof(SLOW_BY_4) / sizeof(SLOW_BY_4[0]), 16u);
    const bool by_4 = ClocksJudgeStep(&steps, 1u, said, sizeof(said)) == CLOCKS_FAIL &&
                      strstr(said, "have 4 as their greatest common divisor, expected 1") != NULL;
    // The PS3's monotonic clock from microseconds, read slower than one: steps share 1000.
    static const uint64_t MICRO[] = { 5000, 6000, 8000, 9000, 11000 };
    steps = StepsOf(MICRO, sizeof(MICRO) / sizeof(MICRO[0]), 64u);
    const bool micro = ClocksJudgeStep(&steps, 1000u, said, sizeof(said)) == CLOCKS_PASS &&
                       ClocksJudgeStep(&steps, 1u, said, sizeof(said)) == CLOCKS_FAIL;
    // A clock that never moved, and a step no document gives.
    static const uint64_t STILL[] = { 7, 7, 7, 7 };
    steps = StepsOf(STILL, sizeof(STILL) / sizeof(STILL[0]), 64u);
    const bool still = ClocksJudgeStep(&steps, 1u, said, sizeof(said)) == CLOCKS_FAIL &&
                       strcmp(said, "it did not move in 3 steps") == 0;
    steps = StepsOf(TICK, sizeof(TICK) / sizeof(TICK[0]), 64u);
    const bool unknown = ClocksJudgeStep(&steps, 0u, said, sizeof(said)) == CLOCKS_UNREFERENCED &&
                         strstr(said, "no document gives its step") != NULL;
    // A counter that once came back by a count: the first step back is named.
    static const uint64_t BACK[] = { 100, 101, 100, 102 };
    steps = StepsOf(BACK, sizeof(BACK) / sizeof(BACK[0]), 64u);
    const bool back = !ClocksJudgeBack(&steps, said, sizeof(said)) &&
                      strcmp(said, "1 steps back in 3, the first from 101 to 100") == 0;
    CHECK_TRUE(SUITE,
               "clocks: the step judge takes a counter's step from fast and slow reads, and "
               "refuses a coarse, still or backward one",
               CHECK_NONE, tick && libnx && coarse && slow && by_4 && micro && still && unknown &&
                   back,
               "tick %d, libnx %d, coarse %d, slow %d, by 4 %d, micro %d, still %d, unknown %d, "
               "back %d; last said \"%s\"",
               tick, libnx, coarse, slow, by_4, micro, still, unknown, back, said);
}

static void CheckPerBlank(void) {
    // Edges every 320000 counts, the 19.2 MHz tick at 60 a second, the last one 0.5 ms late, and
    // two blanks the loop saw as one: the fitted length stays within 20 parts in a million, where
    // the stretch end to end is 250 off.
    uint64_t at_edge[121];
    uint32_t edge[121];
    uint32_t count = 0;
    for (uint32_t blank = 0; blank <= 120u; ++blank) {
        if (blank == 61u) {
            continue;
        }
        at_edge[count] = 1000u + (uint64_t)blank * 320000u + (blank == 120u ? 9600u : 0u);
        edge[count] = blank;
        ++count;
    }
    const double fitted = ClocksPerBlank(at_edge, edge, count);
    const double end_to_end = (double)(at_edge[count - 1u] - at_edge[0]) / 120.0;
    const bool close = fitted > 320000.0 * 0.99998 && fitted < 320000.0 * 1.00002;
    const bool closer = (fitted - 320000.0) < (end_to_end - 320000.0);
    const bool few = ClocksPerBlank(at_edge, edge, 1u) == 0.0;
    CHECK_TRUE(SUITE,
               "clocks: a blank's length is fitted over every edge, so a late last edge moves it "
               "less than end to end",
               CHECK_NONE, close && closer && few,
               "fitted %.3f, end to end %.3f, 320000 expected; from one edge %d", fitted,
               end_to_end, few);
}

static void CheckRateJudge(void) {
    char said[320];
    // The system tick over 120 blanks at 60 a second.
    const bool tick = ClocksJudgeRate(38400000u, 1u, 38400000u, 320000.0, SIXTY, SYSTEM_TICK, said,
                                      sizeof(said)) == CLOCKS_PASS &&
                      strstr(said, "19200000.0 a second, +0.0 parts in a million") != NULL;
    // The time base at 80 MHz, the round number an emulator might take for 79.8, against NTSC
    // blanks: 2506 parts fast. 79.8 MHz itself passes.
    const double ntsc_blank = 79800000.0 * 1001.0 / 60000.0;
    const uint64_t first = (uint64_t)(ntsc_blank * 120.0);
    const uint64_t at_eighty = (uint64_t)(80000000.0 * 120.0 * 1001.0 / 60000.0);
    const bool eighty = ClocksJudgeRate(at_eighty, 1u, first, ntsc_blank, NTSC, TIME_BASE, said,
                                        sizeof(said)) == CLOCKS_FAIL &&
                        strstr(said, "+2506.3 parts in a million from the documented 79800000") !=
                            NULL;
    const bool right = ClocksJudgeRate(first, 1u, first, ntsc_blank, NTSC, TIME_BASE, said,
                                       sizeof(said)) == CLOCKS_PASS;
    // 400 parts slow passes, 600 fails.
    const bool near = ClocksJudgeRate(38384640u, 1u, 38400000u, 320000.0, SIXTY, SYSTEM_TICK, said,
                                      sizeof(said)) == CLOCKS_PASS &&
                      ClocksJudgeRate(38376960u, 1u, 38400000u, 320000.0, SIXTY, SYSTEM_TICK, said,
                                      sizeof(said)) == CLOCKS_FAIL;
    // No rate for the source, or for the blanks: the value, unreferenced.
    const bool unknown = ClocksJudgeRate(38400000u, 1u, 38400000u, 320000.0, SIXTY, NONE, said,
                                         sizeof(said)) == CLOCKS_UNREFERENCED &&
                         strstr(said, "19200000.0 a second; no document gives its rate") != NULL &&
                         ClocksJudgeRate(38400000u, 1u, 38400000u, 320000.0, NONE, SYSTEM_TICK,
                                         said, sizeof(said)) == CLOCKS_UNREFERENCED;
    const bool none = ClocksJudgeRate(5u, 1u, 38400000u, 0.0, SIXTY, SYSTEM_TICK, said,
                                      sizeof(said)) == CLOCKS_FAIL;
    // The beat itself: 60 a second where 59.94 is documented is 1000 parts off.
    const bool beat = ClocksJudgeVblank(320000.0, 121u, SYSTEM_TICK, SIXTY, said,
                                        sizeof(said)) == CLOCKS_PASS &&
                      ClocksJudgeVblank(320000.0, 121u, SYSTEM_TICK, NTSC, said,
                                        sizeof(said)) == CLOCKS_FAIL &&
                      strstr(said, "60.0000 a second, +1000.0 parts in a million") != NULL &&
                      ClocksJudgeVblank(320000.0, 121u, SYSTEM_TICK, NONE, said,
                                        sizeof(said)) == CLOCKS_UNREFERENCED;
    CHECK_TRUE(SUITE,
               "clocks: the rate judge holds sources and blanks to 500 parts in a million, and a "
               "rate no document gives is unreferenced",
               CHECK_NONE, tick && eighty && right && near && unknown && none && beat,
               "tick %d, eighty %d, right %d, near %d, unknown %d, none %d, beat %d; last said "
               "\"%s\"",
               tick, eighty, right, near, unknown, none, beat, said);
}

static void CheckAgreeJudge(void) {
    char said[320];
    // clock_gettime from the system tick: two seconds each.
    const bool same = ClocksJudgeAgree(2000000000u, 1u, NANOSECONDS, 38400000u, 1u, SYSTEM_TICK,
                                       said, sizeof(said)) == CLOCKS_PASS;
    // The current time counted on a host's clock while the time base runs at 80 MHz for 79.8.
    const bool apart = ClocksJudgeAgree(2000000000u, 1u, NANOSECONDS, 160000000u, 1u, TIME_BASE,
                                        said, sizeof(said)) == CLOCKS_FAIL;
    // A host's clock while the guest's tick runs at half speed: twice the seconds.
    const bool half = ClocksJudgeAgree(2000000000u, 1u, NANOSECONDS, 19200000u, 1u, SYSTEM_TICK,
                                       said, sizeof(said)) == CLOCKS_FAIL &&
                      strstr(said, "+1000000.0 parts in a million") != NULL;
    const bool unknown = ClocksJudgeAgree(1234u, 1u, NONE, 38400000u, 1u, SYSTEM_TICK, said,
                                          sizeof(said)) == CLOCKS_UNREFERENCED;
    const bool still = ClocksJudgeAgree(1234u, 1u, NANOSECONDS, 0u, 1u, SYSTEM_TICK, said,
                                        sizeof(said)) == CLOCKS_FAIL;
    // The reported rate: CNTFRQ_EL0 at 19.2 MHz, and at the 1 GHz ARMv8.6 scales its counter to.
    const bool reported = ClocksJudgeReported(19200000u, SYSTEM_TICK, 19199990.0, said,
                                              sizeof(said)) == CLOCKS_PASS &&
                          strcmp(said, "reports 19200000 a second, documented 19200000; counted "
                                       "19199990.0 a second") == 0 &&
                          ClocksJudgeReported(1000000000u, SYSTEM_TICK, 0.0, said,
                                              sizeof(said)) == CLOCKS_FAIL &&
                          ClocksJudgeReported(5u, NONE, 0.0, said, sizeof(said)) ==
                              CLOCKS_UNREFERENCED;
    CHECK_TRUE(SUITE,
               "clocks: sources agree over a stretch, one on another clock or speed does not; a "
               "reported rate is the documented one",
               CHECK_NONE, same && apart && half && unknown && still && reported,
               "same %d, apart %d, half %d, unknown %d, still %d, reported %d; last said \"%s\"",
               same, apart, half, unknown, still, reported, said);
}

static void CheckStepBound(void) {
    char said[320];
    // A clock in milliseconds against the system tick over 2.005652 s: 2007 is 672.2 parts fast
    // and one step is 498.3 of them, so it agrees; 2009, 1669.4 parts fast, does not.
    const ClocksRate milliseconds = { 1000u, 1u };
    const bool agree = ClocksJudgeAgree(2007u, 1u, milliseconds, 537739004u, 1u,
                                        (ClocksRate){ 268111856u, 1u }, said,
                                        sizeof(said)) == CLOCKS_PASS &&
                       strstr(said, "+672.2 parts in a million, within 998.3") != NULL &&
                       ClocksJudgeAgree(2009u, 1u, milliseconds, 537739004u, 1u,
                                        (ClocksRate){ 268111856u, 1u }, said,
                                        sizeof(said)) == CLOCKS_FAIL;
    // The same clock against blanks that spanned 0.999 s of the tick: 1000 is 1001 parts fast
    // and a step is 1000 of them; 1002 is 3003 fast.
    const bool rate = ClocksJudgeRate(1000u, 1u, 19180800u, 320000.0, SIXTY, milliseconds, said,
                                      sizeof(said)) == CLOCKS_PASS &&
                      ClocksJudgeRate(1002u, 1u, 19180800u, 320000.0, SIXTY, milliseconds, said,
                                      sizeof(said)) == CLOCKS_FAIL;
    const bool bound = ClocksBound(2000u, 1u) == 1000.0 && ClocksBound(38400000u, 0u) > 500.0 &&
                       ClocksBound(38400000u, 1u) < 500.1;
    CHECK_TRUE(SUITE,
               "clocks: a clock in coarse steps is held to 500 parts in a million and a step's "
               "share of its count",
               CHECK_NONE, agree && rate && bound, "agree %d, rate %d, bound %d; last said \"%s\"",
               agree, rate, bound, said);
}

static void CheckSleepJudge(void) {
    char said[320];
    static const uint64_t RIGHT[CLOCKS_SLEEP_TRIES] = { 1000100, 1000050, 1000200, 1000080,
                                                        1000300 };
    const bool right = ClocksJudgeSleep(1000000u, RIGHT, 53u, said, sizeof(said)) &&
                       strstr(said, "the middle try ended 100 ns late") != NULL;
    // One try a microsecond short, more than a step of the clock that timed it.
    static const uint64_t EARLY[CLOCKS_SLEEP_TRIES] = { 1000100, 999000, 1000200, 1000080,
                                                        1000300 };
    const bool early = !ClocksJudgeSleep(1000000u, EARLY, 53u, said, sizeof(said)) &&
                       strstr(said, "1 early, the first, try 2, by 1000 ns") != NULL;
    // A count short by less than a step of the clock is the clock's, not the sleep's.
    static const uint64_t STEP[CLOCKS_SLEEP_TRIES] = { 999960, 1000050, 1000200, 1000080,
                                                       1000300 };
    const bool step = ClocksJudgeSleep(1000000u, STEP, 53u, said, sizeof(said));
    // Every try a frame late.
    static const uint64_t LATE[CLOCKS_SLEEP_TRIES] = { 17000000, 17100000, 16900000, 17000000,
                                                       17200000 };
    const bool late = !ClocksJudgeSleep(1000000u, LATE, 53u, said, sizeof(said));
    // One try late while the machine was busy: the middle one holds.
    static const uint64_t ONE[CLOCKS_SLEEP_TRIES] = { 1000100, 31000000, 1000200, 1000080,
                                                      1000300 };
    const bool one = ClocksJudgeSleep(1000000u, ONE, 53u, said, sizeof(said));
    CHECK_TRUE(SUITE,
               "clocks: the sleep judge refuses a try that ends early and a middle try 2 ms late, "
               "and takes one late try",
               CHECK_NONE, right && early && step && late && one,
               "right %d, early %d, step %d, late %d, one %d; last said \"%s\"", right, early,
               step, late, one, said);
}

static void CheckDateJudge(void) {
    char said[320];
    // Two seconds of date over two seconds of the tick.
    ClocksDate date = { .changes = 2, .from = 1700000000u, .to = 1700000002u, .smallest = 1,
                        .largest = 1, .first_counted = 38400000u };
    const bool right = ClocksJudgeDate(&date, 2u, SYSTEM_TICK, said, sizeof(said)) == CLOCKS_PASS;
    // The host's date while the guest's tick runs at half speed: two seconds over one.
    date.first_counted = 19200000u;
    const bool half = ClocksJudgeDate(&date, 2u, SYSTEM_TICK, said, sizeof(said)) == CLOCKS_FAIL &&
                      strstr(said, "-500000.0 parts in a million") != NULL;
    // A date that moves two seconds at once, one that went back, one that changed once.
    date = (ClocksDate){ .changes = 2, .from = 10u, .to = 13u, .smallest = 1, .largest = 2,
                         .first_counted = 57600000u };
    const bool jump = ClocksJudgeDate(&date, 2u, SYSTEM_TICK, said, sizeof(said)) == CLOCKS_FAIL;
    date = (ClocksDate){ .back = true, .back_from = 10u, .back_to = 9u };
    const bool back = ClocksJudgeDate(&date, 2u, SYSTEM_TICK, said, sizeof(said)) == CLOCKS_FAIL &&
                      strcmp(said, "the date went back from 10 to 9") == 0;
    date = (ClocksDate){ .changes = 1, .from = 10u, .to = 11u, .smallest = 1, .largest = 1,
                         .first_counted = 19200000u };
    const bool short_watch = ClocksJudgeDate(&date, 2u, SYSTEM_TICK, said, sizeof(said)) ==
                             CLOCKS_FAIL;
    CHECK_TRUE(SUITE,
               "clocks: the date judge takes a second at a time with the first source, and "
               "refuses another speed, a jump or a step back",
               CHECK_NONE, right && half && jump && back && short_watch,
               "right %d, half %d, jump %d, back %d, short %d; last said \"%s\"", right, half,
               jump, back, short_watch, said);
}

static void CheckRateText(void) {
    char a[32];
    char b[32];
    char c[32];
    ClocksRateText(SYSTEM_TICK, a, sizeof(a));
    ClocksRateText(NTSC, b, sizeof(b));
    ClocksRateText(NONE, c, sizeof(c));
    CHECK_TRUE(SUITE, "clocks: a rate is written whole, or to four places, or as no reference",
               CHECK_NONE,
               strcmp(a, "19200000") == 0 && strcmp(b, "59.9401") == 0 &&
                   strcmp(c, "no reference") == 0,
               "\"%s\", \"%s\", \"%s\"", a, b, c);
}

void RunReferenceClocks(void) {
    CheckRateText();
    CheckWraps();
    CheckStepJudge();
    CheckPerBlank();
    CheckRateJudge();
    CheckAgreeJudge();
    CheckStepBound();
    CheckSleepJudge();
    CheckDateJudge();
}
