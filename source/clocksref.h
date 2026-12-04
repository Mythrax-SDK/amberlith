// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// The clocks family's judge (docs/families/Clocks.md): pure functions of what a machine's time
// sources handed back, each writing the sentence its line carries, pass or fail, with every value
// it measured. The reference suite holds them to answers worked out by hand (t_clocksref.c).

/// How close a rate counted over the vertical blanks, or two sources over one stretch, must come:
/// 500 parts in a million. A console's crystals are each within a hundred of their rates, and the
/// blanks' length is fitted over every edge of the stretch, so a late edge moves it by less than
/// two hundred; a source at the wrong rate is off by more (a time base at 80 MHz for 79.8 is 2506
/// parts fast, a beat of 60 a second for 59.94 is 1000).
#define CLOCKS_RATE_PPM 500u

/// The bound a count of @p counted is held to, in parts in a million, when each of its reads can be
/// off by @p quantum counts, its step: CLOCKS_RATE_PPM and the share one step is of the count. A
/// clock in milliseconds over two seconds is a step 500 parts off by where its reads fall.
double ClocksBound(uint64_t counted, uint64_t quantum);

/// The most vertical blanks whose edges the beat's length is fitted over.
#define CLOCKS_EDGES_MAX 128u

/// How close the date's seconds come to the first source's: 1%, since a date is read in whole
/// seconds through a call that can take a millisecond, and keeps its own crystal.
#define CLOCKS_DATE_PPM 10000u

/// How late a sleep may end, past what it asked, in the middle of its tries: 2 ms. A kernel
/// wakes a thread on its timer's interrupt, microseconds after the time; this is the case's own
/// bound, which a machine that oversleeps by a frame's worth fails.
#define CLOCKS_SLEEP_LATE_NS 2000000u

/// How many reads the steps of one counter are taken from.
#define CLOCKS_STEP_READS 20000u

/// How many tries of each sleep the judge sees.
#define CLOCKS_SLEEP_TRIES 5u

/// A rate in counts a second, num / den; num nought is a rate no document gives.
typedef struct {
    uint64_t num;
    uint64_t den;
} ClocksRate;

/// What a judge decided: a pass, a failure, or a value measured that nothing documented judges.
typedef enum {
    CLOCKS_PASS,
    CLOCKS_FAIL,
    CLOCKS_UNREFERENCED,
} ClocksVerdict;

/// @p rate as a number, at most four places after the point: "19200000", "59.9401".
void ClocksRateText(ClocksRate rate, char *out, size_t out_size);

/// How far a counter @p bits wide moved from @p last to @p now: their difference modulo its
/// range, so a wrap is a step forward.
uint64_t ClocksForward(uint64_t last, uint64_t now, uint32_t bits);

/// Whether @p now is behind @p last: for a counter narrower than 64 bits, a step of more than
/// half its range, which a loop that reads it between any two wraps never sees.
bool ClocksWentBack(uint64_t last, uint64_t now, uint32_t bits);

/// What a run of reads of one counter saw, step by step.
typedef struct {
    uint32_t steps;    ///< steps seen, one fewer than the reads
    uint32_t backs;    ///< steps back
    uint64_t back_from; ///< the first step back: from
    uint64_t back_to;   ///< and to
    uint32_t zeros;    ///< steps of nought, two reads within one count
    uint64_t smallest; ///< the smallest step past nought; nought for none yet
    uint64_t largest;  ///< the largest step forward
    uint64_t divisor;  ///< the greatest common divisor of the steps past nought
    uint64_t moved;    ///< every step forward, added up
} ClocksSteps;

/// Adds the step from @p last to @p now of a counter @p bits wide.
void ClocksStepsAdd(ClocksSteps *steps, uint64_t last, uint64_t now, uint32_t bits);

/// No step back in the reads.
bool ClocksJudgeBack(const ClocksSteps *steps, char *out, size_t out_size);

/// The counter moves by @p documented counts, its resolution: when two reads came within one
/// count (a step of nought), the smallest step past nought is it; when every read was slower
/// than the counter, every step is a multiple of it and no larger one divides them all.
/// Unreferenced when @p documented is nought; a counter that never moved fails.
ClocksVerdict ClocksJudgeStep(const ClocksSteps *steps, uint64_t documented, char *out,
                              size_t out_size);

/// The first source's counts a vertical blank, fitted by least squares over @p count edges, each
/// one's count in @p at_edge and the blank it ends in @p edge (rising, from 0): a late edge
/// moves the line far less than it moves the last edge alone. Nought for fewer than two edges.
double ClocksPerBlank(const uint64_t at_edge[], const uint32_t edge[], uint32_t count);

/// A source that counted @p counted in steps of @p quantum while the first counted
/// @p first_counted, over a stretch of vertical blanks @p per_blank counts of the first long that
/// come at @p beat a second, counts the @p documented rate within ClocksBound. Unreferenced when
/// the beat or the source has no rate a document gives.
ClocksVerdict ClocksJudgeRate(uint64_t counted, uint64_t quantum, uint64_t first_counted,
                              double per_blank, ClocksRate beat, ClocksRate documented, char *out,
                              size_t out_size);

/// Vertical blanks @p per_blank counts of the first source long, at @p first_rate, come at
/// @p beat a second within CLOCKS_RATE_PPM.
ClocksVerdict ClocksJudgeVblank(double per_blank, uint32_t edges, ClocksRate first_rate,
                                ClocksRate beat, char *out, size_t out_size);

/// A source that counted @p counted in steps of @p quantum at its @p rate and the first source
/// that counted @p first_counted in steps of @p first_quantum at @p first_rate over the same
/// interval give the same seconds within CLOCKS_RATE_PPM and both their steps' shares.
ClocksVerdict ClocksJudgeAgree(uint64_t counted, uint64_t quantum, ClocksRate rate,
                               uint64_t first_counted, uint64_t first_quantum,
                               ClocksRate first_rate, char *out, size_t out_size);

/// The rate the machine reports, @p reported counts a second, is the @p documented one exactly;
/// @p counted, the rate counted over the vertical blanks, nought for none, goes in the sentence.
ClocksVerdict ClocksJudgeReported(uint64_t reported, ClocksRate documented, double counted,
                                  char *out, size_t out_size);

/// Sleeps of @p asked_ns, each measured as @p slept_ns by the first source, whose step is
/// @p slack_ns: none ended early (shorter by more than one step of the clock that timed it), and
/// the middle one ended within CLOCKS_SLEEP_LATE_NS of what it asked.
bool ClocksJudgeSleep(uint64_t asked_ns, const uint64_t slept_ns[CLOCKS_SLEEP_TRIES],
                      uint64_t slack_ns, char *out, size_t out_size);

/// What the date did while it was watched: each change it made, and the first source between
/// its first change and its last.
typedef struct {
    uint32_t changes;      ///< changes seen after the first, which started the watch
    uint64_t from;         ///< the date at the first change
    uint64_t to;           ///< and at the last
    uint64_t smallest;     ///< the smallest change forward
    uint64_t largest;      ///< the largest change forward
    bool back;             ///< a change backwards
    uint64_t back_from;
    uint64_t back_to;
    uint64_t first_counted; ///< the first source's counts from the first change to the last
} ClocksDate;

/// The date moved one second at a time, never back, and its seconds took as many of the first
/// source's, at @p first_rate, within CLOCKS_DATE_PPM. @p wanted is how many changes the watch
/// waited for; fewer fail.
ClocksVerdict ClocksJudgeDate(const ClocksDate *date, uint32_t wanted, ClocksRate first_rate,
                              char *out, size_t out_size);

#ifdef __cplusplus
}
#endif
