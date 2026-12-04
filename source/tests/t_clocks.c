// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

// Before any header: nanosleep is POSIX, which glibc and bionic hide from a strict C build
// without this. newlib on the consoles shows it anyway.
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "../check.h"
#include "../clocksref.h"
#include "../platform.h"
#include "../report.h"
#include "tests.h"

// The clocks family (docs/families/Clocks.md): every time source a frontend lists for its machine
// (PlatformClocksOf), held to its documented rate, its resolution, the display's vertical blank
// and the first source, the one every other is timed with. The same cases on every machine, over
// the machine's own list: a counter never goes back and moves by its step; every counter is read
// together over a stretch of two seconds, 120 vertical blanks where the machine has a display,
// and counts its rate against them, agrees with the first and has the rate the machine reports
// for it; a sleep never ends early and ends within a bound; a date moves a second at a time with
// the first source's seconds. Every wait has a limit, in the first source's time, and a read of
// the first that stops moving ends it too.

static const char *const SUITE = "clocks";

/// The most sources a machine lists; more are left out, and a note says so.
#define CLOCKS_SOURCES_MAX 16u
/// The vertical blanks the stretch counts, two seconds at 60 a second.
#define CLOCKS_VBLANKS 120u
/// The stretch without a vertical blank: two seconds of the first source, in milliseconds.
#define CLOCKS_STRETCH_MS 2000u
/// How long the first vertical blank is waited for, and how long the stretch may take past what
/// its blanks should: milliseconds of the first source.
#define CLOCKS_FIRST_BLANK_MS 1000u
#define CLOCKS_STRETCH_LIMIT_MS 4000u
/// A wait ends when the first source has not moved in this many reads: a machine whose first
/// clock stopped would otherwise wait for ever.
#define CLOCKS_STILL_READS 1000000u
/// How long a date's change is waited for, in milliseconds of the first source, and how many
/// changes after the one that starts the watch.
#define CLOCKS_DATE_WAIT_MS 1500u
#define CLOCKS_DATE_CHANGES 2u

/// The sleeps asked of nanosleep, in milliseconds.
static const uint32_t SLEEPS_MS[] = { 1u, 5u, 20u };

typedef struct {
    const PlatformClocks *machine;
    size_t count;
    /// Set when the family cannot run: every case is skipped with it as unavailable.
    char skip_why[256];
    /// Each source's reads: absent or refused, with what the machine said.
    PlatformClockRead state[CLOCKS_SOURCES_MAX];
    char why[CLOCKS_SOURCES_MAX][128];
    /// The step each counter's reads showed, nought for none: what one read can be off by
    uint64_t step_seen[CLOCKS_SOURCES_MAX];
    /// The stretch: whether it ran, over vertical blanks or the first source's time, and what
    /// every counter counted over it.
    bool stretched;
    char stretch_why[200];
    bool over_blanks;
    char blank_why[200];
    uint32_t vblanks;
    uint64_t counted[CLOCKS_SOURCES_MAX];
    /// The first source's count at each blank's edge, the blank it was, and the length of a
    /// blank fitted over them, in the first source's counts
    uint64_t at_edge[CLOCKS_EDGES_MAX];
    uint32_t edge[CLOCKS_EDGES_MAX];
    uint32_t edges;
    double per_blank;
} ClocksState;

static ClocksState g_clocks;

static const PlatformClock *SourceAt(size_t index) {
    return &g_clocks.machine->sources[index];
}

static ClocksRate RateOf(const PlatformClock *source) {
    return (ClocksRate){ source->rate_num, source->rate_den };
}

static ClocksRate BlankRate(void) {
    return (ClocksRate){ g_clocks.machine->vblank_num, g_clocks.machine->vblank_den };
}

/// Whether the family cannot run here, when the case @p name is skipped with why.
static bool FamilySkipped(const char *name) {
    if (g_clocks.skip_why[0] == '\0') {
        return false;
    }
    ReportSkip(SUITE, name, REPORT_REASON_UNAVAILABLE, g_clocks.skip_why);
    return true;
}

/// Says in a note when a case's name is longer than a line keeps: the line, the catalogue and the
/// ban list know a case by its first REPORT_KEPT_NAME - 1 characters, so a frontend whose source
/// names make one longer gives it a shorter name.
static void NameFits(const char *name) {
    const size_t length = strlen(name);
    if (length >= REPORT_KEPT_NAME) {
        ReportNote("clocks: a case's name is %lu characters, and a line keeps %lu of them: %s",
                   (unsigned long)length, (unsigned long)REPORT_KEPT_NAME - 1ul, name);
    }
}

/// Starts a case, unless the family cannot run, when the case is skipped with why.
static bool Begin(const char *name) {
    return !FamilySkipped(name) && ReportStart(SUITE, name);
}

/// A verdict of the judge onto the case's line: a pass or a failure with its sentence, and a
/// value nothing documented judges as unreferenced.
static void Verdict(const char *name, CheckTier tier, ClocksVerdict verdict, const char *said) {
    if (verdict == CLOCKS_UNREFERENCED) {
        ReportSkip(SUITE, name, REPORT_REASON_UNREFERENCED, said);
        return;
    }
    ReportCase(SUITE, name, tier, verdict == CLOCKS_PASS, said);
}

/// Adds where a value is documented to the sentence @p said, as much of it as fits.
static void Cite(char *said, size_t said_size, const char *from) {
    const size_t used = strlen(said);
    if (used + 4u >= said_size) {
        return;
    }
    const int wrote = snprintf(said + used, said_size - used, " (%s)",
                               from != NULL ? from : "no source given");
    (void)wrote;
}

/// Reads source @p index; false, with its state and why kept, when it gives no count.
static bool ReadSource(size_t index, uint64_t *count) {
    if (g_clocks.state[index] != PLATFORM_CLOCK_READ) {
        return false;
    }
    // The sentence goes straight where it is kept: a read asks nothing more of the machine than
    // the source's own call, which a slow processor reads a counter between
    char *const why = g_clocks.why[index];
    const PlatformClockRead read = SourceAt(index)->read(count, why, sizeof(g_clocks.why[index]));
    if (read != PLATFORM_CLOCK_READ) {
        g_clocks.state[index] = read;
        if (why[0] == '\0') {
            snprintf(why, sizeof(g_clocks.why[index]), "the read gave no count and said nothing");
        }
        return false;
    }
    return true;
}

/// A source that gave no count: absent skips as unavailable, refused ends the case as failed.
static void Unread(const char *name, size_t index) {
    if (g_clocks.state[index] == PLATFORM_CLOCK_ABSENT) {
        ReportSkip(SUITE, name, REPORT_REASON_UNAVAILABLE, g_clocks.why[index]);
    } else {
        ReportCase(SUITE, name, CHECK_EXACT, false, g_clocks.why[index]);
    }
}

/// The counts one read of source @p index can be off by: the step its reads showed, or its
/// documented one, whichever is larger, and one at least.
static uint64_t Quantum(size_t index) {
    const uint64_t seen = g_clocks.step_seen[index];
    const uint64_t documented = SourceAt(index)->step;
    const uint64_t larger = seen > documented ? seen : documented;
    return larger > 0u ? larger : 1u;
}

/// The first source's counts in @p ms milliseconds, at its documented rate.
static uint64_t FirstCountsIn(uint32_t ms) {
    const PlatformClock *first = SourceAt(0);
    return (uint64_t)ms * first->rate_num / (first->rate_den * 1000u);
}

/// The first source's time, kept across its wraps: each look adds what it moved.
typedef struct {
    uint64_t last;
    uint64_t moved;
    uint32_t still;
} FirstWatch;

/// Starts a watch of the first source; false when it gives no count.
static bool WatchBegin(FirstWatch *watch) {
    *watch = (FirstWatch){ 0 };
    return ReadSource(0, &watch->last);
}

/// One more look at the first source; false when it gave no count, or has not moved in
/// CLOCKS_STILL_READS looks.
static bool WatchLook(FirstWatch *watch) {
    uint64_t now = 0;
    if (!ReadSource(0, &now)) {
        return false;
    }
    const uint64_t step = ClocksForward(watch->last, now, SourceAt(0)->bits);
    watch->still = step == 0u ? watch->still + 1u : 0u;
    watch->moved += step;
    watch->last = now;
    return watch->still < CLOCKS_STILL_READS;
}

/// Why a watch of the first source ended early, for a line.
static void WatchWhy(const FirstWatch *watch, char *out, size_t out_size) {
    if (g_clocks.state[0] != PLATFORM_CLOCK_READ) {
        snprintf(out, out_size, "%s, the first source, gave no count: %s", SourceAt(0)->name,
                 g_clocks.why[0]);
    } else {
        snprintf(out, out_size, "%s, the first source, did not move in %lu reads",
                 SourceAt(0)->name, (unsigned long)watch->still);
    }
}

// ---- a counter's reads, one after another ----

static void Steps(size_t index) {
    const PlatformClock *source = SourceAt(index);
    char back_name[160];
    char step_name[160];
    snprintf(back_name, sizeof(back_name), "%s never goes back over %lu reads", source->name,
             (unsigned long)CLOCKS_STEP_READS);
    if (source->step != 0u) {
        snprintf(step_name, sizeof(step_name), "%s moves %llu at a time", source->name,
                 (unsigned long long)source->step);
    } else {
        snprintf(step_name, sizeof(step_name), "%s moves by a step no document gives yet",
                 source->name);
    }
    NameFits(back_name);
    NameFits(step_name);
    ClocksSteps steps = { 0 };
    bool read = false;
    if (Begin(back_name)) {
        uint64_t last = 0;
        read = ReadSource(index, &last);
        for (uint32_t i = 1; read && i < CLOCKS_STEP_READS; ++i) {
            uint64_t now = 0;
            read = ReadSource(index, &now);
            if (read) {
                ClocksStepsAdd(&steps, last, now, source->bits);
                last = now;
            }
        }
        if (!read) {
            Unread(back_name, index);
        } else {
            char said[REPORT_KEPT_DETAIL];
            const bool passed = ClocksJudgeBack(&steps, said, sizeof(said));
            ReportCase(SUITE, back_name, CHECK_EXACT, passed, said);
        }
    } else {
        if (!FamilySkipped(step_name)) {
            ReportSkip(SUITE, step_name, REPORT_REASON_DEPENDS,
                       "its reads are the ones the case before it takes, which did not run");
        }
        return;
    }
    if (!read) {
        if (g_clocks.state[index] == PLATFORM_CLOCK_ABSENT) {
            ReportSkip(SUITE, step_name, REPORT_REASON_UNAVAILABLE, g_clocks.why[index]);
        } else {
            ReportSkip(SUITE, step_name, REPORT_REASON_DEPENDS, g_clocks.why[index]);
        }
        return;
    }
    // The same reads: the case starts and ends with nothing more asked of the machine.
    if (!Begin(step_name)) {
        return;
    }
    if (steps.moved > 0u) {
        g_clocks.step_seen[index] = steps.zeros > 0u ? steps.smallest : steps.divisor;
    }
    char said[REPORT_KEPT_DETAIL];
    const ClocksVerdict verdict = ClocksJudgeStep(&steps, source->step, said, sizeof(said));
    Cite(said, sizeof(said), source->step_from);
    Verdict(step_name, CHECK_EXACT, verdict, said);
}

// ---- the stretch: every counter read together over the vertical blanks ----

static const char *const STRETCH =
    "every time source is read together over a stretch of two seconds";

/// Reads every counter that still reads into @p now; the first's failure ends the stretch.
static bool ReadCounters(uint64_t now[CLOCKS_SOURCES_MAX]) {
    for (size_t i = 0; i < g_clocks.count; ++i) {
        if (SourceAt(i)->kind == PLATFORM_CLOCK_COUNTER &&
            g_clocks.state[i] == PLATFORM_CLOCK_READ) {
            ReadSource(i, &now[i]);
        }
    }
    return g_clocks.state[0] == PLATFORM_CLOCK_READ;
}

static void AddCounted(const uint64_t last[CLOCKS_SOURCES_MAX],
                       const uint64_t now[CLOCKS_SOURCES_MAX]) {
    for (size_t i = 0; i < g_clocks.count; ++i) {
        if (SourceAt(i)->kind == PLATFORM_CLOCK_COUNTER &&
            g_clocks.state[i] == PLATFORM_CLOCK_READ) {
            g_clocks.counted[i] += ClocksForward(last[i], now[i], SourceAt(i)->bits);
        }
    }
}

/// Waits for the next vertical blank after @p seen, looking at the first source between; false
/// when none came within @p limit counts of it or the first stopped.
static bool NextBlank(uint32_t seen, uint64_t limit, FirstWatch *watch) {
    const PlatformClocks *machine = g_clocks.machine;
    while (machine->vblanks() == seen) {
        if (!WatchLook(watch) || watch->moved > limit) {
            return false;
        }
    }
    return true;
}

static void Stretch(void) {
    if (!Begin(STRETCH)) {
        snprintf(g_clocks.stretch_why, sizeof(g_clocks.stretch_why),
                 "the stretch it is judged over did not run");
        return;
    }
    const PlatformClocks *machine = g_clocks.machine;
    const PlatformClock *first = SourceAt(0);
    FirstWatch watch;
    if (!WatchBegin(&watch)) {
        WatchWhy(&watch, g_clocks.stretch_why, sizeof(g_clocks.stretch_why));
        ReportCase(SUITE, STRETCH, CHECK_NONE, false, g_clocks.stretch_why);
        return;
    }
    // Over the vertical blanks when they come, from the end of one: else two seconds of the
    // first source, and the cases that count against the blanks say why they did not.
    bool blanks_up = false;
    if (machine->vblank_open == NULL || machine->vblanks == NULL) {
        snprintf(g_clocks.blank_why, sizeof(g_clocks.blank_why),
                 "the machine lists no vertical blank");
    } else {
        char why[160] = "";
        blanks_up = machine->vblank_open(why, sizeof(why));
        if (!blanks_up) {
            snprintf(g_clocks.blank_why, sizeof(g_clocks.blank_why), "%s did not open: %s",
                     machine->vblank_name, why);
        }
    }
    uint32_t waited = 0;
    if (blanks_up) {
        const uint32_t at = machine->vblanks();
        if (NextBlank(at, FirstCountsIn(CLOCKS_FIRST_BLANK_MS), &watch)) {
            g_clocks.over_blanks = true;
            waited = machine->vblanks() - at;
        } else if (g_clocks.state[0] == PLATFORM_CLOCK_READ && watch.still < CLOCKS_STILL_READS) {
            snprintf(g_clocks.blank_why, sizeof(g_clocks.blank_why),
                     "no vertical blank of %s came in %lu ms of %s", machine->vblank_name,
                     (unsigned long)CLOCKS_FIRST_BLANK_MS, first->name);
        } else {
            WatchWhy(&watch, g_clocks.stretch_why, sizeof(g_clocks.stretch_why));
        }
    }
    uint64_t last[CLOCKS_SOURCES_MAX] = { 0 };
    uint64_t now[CLOCKS_SOURCES_MAX] = { 0 };
    bool ran = g_clocks.stretch_why[0] == '\0' && ReadCounters(last);
    const uint32_t from = g_clocks.over_blanks ? machine->vblanks() : 0u;
    const uint64_t limit = FirstCountsIn(g_clocks.over_blanks ? CLOCKS_STRETCH_LIMIT_MS
                                                              : CLOCKS_STRETCH_MS);
    uint64_t moved = 0;
    uint32_t still = 0;
    bool limited = false;
    // What every counter had counted at the last blank seen, so a stretch cut at its limit is
    // still judged over whole blanks
    uint64_t at_blank[CLOCKS_SOURCES_MAX] = { 0 };
    uint32_t blanks_seen = 0;
    if (g_clocks.over_blanks) {
        g_clocks.edges = 1;
    }
    while (ran) {
        // The blanks looked at before the counters are read, as at the start, so both ends read
        // the counters just after the blank that marks them
        const uint32_t blanks = g_clocks.over_blanks ? machine->vblanks() - from : 0u;
        if (!ReadCounters(now)) {
            ran = false;
            break;
        }
        AddCounted(last, now);
        const uint64_t step = g_clocks.counted[0] - moved;
        moved = g_clocks.counted[0];
        still = step == 0u ? still + 1u : 0u;
        memcpy(last, now, sizeof(last));
        if (g_clocks.over_blanks && blanks > blanks_seen) {
            memcpy(at_blank, g_clocks.counted, sizeof(at_blank));
            blanks_seen = blanks;
            if (g_clocks.edges < CLOCKS_EDGES_MAX) {
                g_clocks.at_edge[g_clocks.edges] = g_clocks.counted[0];
                g_clocks.edge[g_clocks.edges] = blanks;
                ++g_clocks.edges;
            }
            if (blanks >= CLOCKS_VBLANKS) {
                break;
            }
        }
        if (moved >= limit) {
            limited = g_clocks.over_blanks;
            break;
        }
        if (still >= CLOCKS_STILL_READS) {
            ran = false;
            break;
        }
    }
    if (g_clocks.over_blanks && blanks_seen == 0u) {
        // The blanks stopped after the first: the counts stand over the stretch's whole limit
        g_clocks.over_blanks = false;
        snprintf(g_clocks.blank_why, sizeof(g_clocks.blank_why),
                 "after the first, no vertical blank of %s came in %lu ms of %s",
                 machine->vblank_name, (unsigned long)CLOCKS_STRETCH_LIMIT_MS, first->name);
    } else if (g_clocks.over_blanks) {
        memcpy(g_clocks.counted, at_blank, sizeof(at_blank));
        g_clocks.vblanks = blanks_seen;
        g_clocks.per_blank = ClocksPerBlank(g_clocks.at_edge, g_clocks.edge, g_clocks.edges);
    }
    if (blanks_up && machine->vblank_close != NULL) {
        machine->vblank_close();
    }
    if (!ran && g_clocks.stretch_why[0] == '\0') {
        if (g_clocks.state[0] != PLATFORM_CLOCK_READ) {
            snprintf(g_clocks.stretch_why, sizeof(g_clocks.stretch_why),
                     "%s, the first source, gave no count: %s", first->name, g_clocks.why[0]);
        } else {
            snprintf(g_clocks.stretch_why, sizeof(g_clocks.stretch_why),
                     "%s, the first source, did not move in %lu reads", first->name,
                     (unsigned long)still);
        }
    }
    if (g_clocks.stretch_why[0] != '\0') {
        ReportCase(SUITE, STRETCH, CHECK_NONE, false, g_clocks.stretch_why);
        return;
    }
    g_clocks.stretched = true;
    char said[REPORT_KEPT_DETAIL];
    size_t used = 0;
    if (g_clocks.over_blanks) {
        used = (size_t)snprintf(said, sizeof(said),
                                "%lu vertical blanks of %s%s, after %lu waited for the first:",
                                (unsigned long)g_clocks.vblanks, machine->vblank_name,
                                limited ? ", cut at the stretch's limit" : "",
                                (unsigned long)waited);
    } else {
        used = (size_t)snprintf(said, sizeof(said), "%.3f s of %s, since %s:",
                                (double)g_clocks.counted[0] * (double)first->rate_den /
                                    (double)first->rate_num,
                                first->name, g_clocks.blank_why);
    }
    for (size_t i = 0; i < g_clocks.count && used < sizeof(said); ++i) {
        if (SourceAt(i)->kind != PLATFORM_CLOCK_COUNTER) {
            continue;
        }
        int wrote = 0;
        if (g_clocks.state[i] == PLATFORM_CLOCK_READ) {
            wrote = snprintf(said + used, sizeof(said) - used, " %s %llu;", SourceAt(i)->name,
                             (unsigned long long)g_clocks.counted[i]);
        } else {
            wrote = snprintf(said + used, sizeof(said) - used, " %s no count;", SourceAt(i)->name);
        }
        if (wrote < 0) {
            break;
        }
        used += (size_t)wrote;
    }
    ReportCase(SUITE, STRETCH, CHECK_NONE, true, said);
}

/// Whether a case judged over the stretch can be: false, with its skip line written, when the
/// stretch did not run or the source gave no count over it.
static bool StretchHad(const char *name, size_t index) {
    if (FamilySkipped(name)) {
        return false;
    }
    if (!g_clocks.stretched) {
        ReportSkip(SUITE, name, REPORT_REASON_DEPENDS, g_clocks.stretch_why);
        return false;
    }
    if (g_clocks.state[index] != PLATFORM_CLOCK_READ) {
        ReportSkip(SUITE, name,
                   g_clocks.state[index] == PLATFORM_CLOCK_ABSENT ? REPORT_REASON_UNAVAILABLE
                                                                   : REPORT_REASON_DEPENDS,
                   g_clocks.why[index]);
        return false;
    }
    return true;
}

static void Blank(void) {
    const PlatformClocks *machine = g_clocks.machine;
    if (machine->vblank_open == NULL) {
        return;
    }
    char rate[32];
    ClocksRateText(BlankRate(), rate, sizeof(rate));
    char name[160];
    if (machine->vblank_num != 0u) {
        snprintf(name, sizeof(name), "%s comes %s times a second, timed by %s",
                 machine->vblank_name, rate, SourceAt(0)->name);
    } else {
        snprintf(name, sizeof(name), "%s comes at a rate no document gives yet, timed by %s",
                 machine->vblank_name, SourceAt(0)->name);
    }
    NameFits(name);
    if (FamilySkipped(name)) {
        return;
    }
    if (!g_clocks.stretched) {
        ReportSkip(SUITE, name, REPORT_REASON_DEPENDS, g_clocks.stretch_why);
        return;
    }
    if (!ReportStart(SUITE, name)) {
        return;
    }
    if (!g_clocks.over_blanks) {
        // The machine lists a vertical blank, and it did not open or did not come
        ReportCase(SUITE, name, CHECK_NONE, false, g_clocks.blank_why);
        return;
    }
    char said[REPORT_KEPT_DETAIL];
    const ClocksVerdict verdict = ClocksJudgeVblank(g_clocks.per_blank, g_clocks.edges,
                                                    RateOf(SourceAt(0)), BlankRate(), said,
                                                    sizeof(said));
    Cite(said, sizeof(said), machine->vblank_from);
    Verdict(name, CHECK_LEVEL, verdict, said);
}

static void Rate(size_t index) {
    const PlatformClocks *machine = g_clocks.machine;
    const PlatformClock *source = SourceAt(index);
    if (machine->vblank_open == NULL) {
        return;
    }
    char rate[32];
    ClocksRateText(RateOf(source), rate, sizeof(rate));
    char name[160];
    if (source->rate_num != 0u) {
        snprintf(name, sizeof(name), "%s counts %s a second against %s", source->name, rate,
                 machine->vblank_name);
    } else {
        snprintf(name, sizeof(name), "%s counts at a rate no document gives yet against %s",
                 source->name, machine->vblank_name);
    }
    NameFits(name);
    if (!StretchHad(name, index)) {
        return;
    }
    if (!g_clocks.over_blanks) {
        ReportSkip(SUITE, name, REPORT_REASON_DEPENDS, g_clocks.blank_why);
        return;
    }
    if (!ReportStart(SUITE, name)) {
        return;
    }
    char said[REPORT_KEPT_DETAIL];
    const ClocksVerdict verdict =
        ClocksJudgeRate(g_clocks.counted[index], Quantum(index), g_clocks.counted[0],
                        g_clocks.per_blank, BlankRate(), RateOf(source), said, sizeof(said));
    Cite(said, sizeof(said), source->rate_from);
    Verdict(name, CHECK_LEVEL, verdict, said);
}

static void Reported(size_t index) {
    const PlatformClock *source = SourceAt(index);
    if (source->reported == NULL) {
        return;
    }
    char rate[32];
    ClocksRateText(RateOf(source), rate, sizeof(rate));
    char name[160];
    if (source->rate_num != 0u) {
        snprintf(name, sizeof(name), "%s reports %s's rate, %s a second", source->reported_by,
                 source->name, rate);
    } else {
        snprintf(name, sizeof(name), "%s reports %s's rate, which no document gives yet",
                 source->reported_by, source->name);
    }
    NameFits(name);
    if (!Begin(name)) {
        return;
    }
    uint64_t hz = 0;
    if (!source->reported(&hz)) {
        char said[160];
        snprintf(said, sizeof(said), "%s gave no rate", source->reported_by);
        ReportCase(SUITE, name, CHECK_EXACT, false, said);
        return;
    }
    // The rate counted over the vertical blanks, when the stretch had them, for the sentence
    double counted = 0.0;
    if (g_clocks.stretched && g_clocks.over_blanks && g_clocks.per_blank > 0.0 &&
        g_clocks.counted[0] > 0u && g_clocks.machine->vblank_num != 0u &&
        g_clocks.state[index] == PLATFORM_CLOCK_READ) {
        const double blanks = (double)g_clocks.counted[0] / g_clocks.per_blank;
        counted = (double)g_clocks.counted[index] * (double)g_clocks.machine->vblank_num /
                  ((double)g_clocks.machine->vblank_den * blanks);
    }
    char said[REPORT_KEPT_DETAIL];
    const ClocksVerdict verdict =
        ClocksJudgeReported(hz, RateOf(source), counted, said, sizeof(said));
    Cite(said, sizeof(said), source->rate_from);
    Verdict(name, CHECK_EXACT, verdict, said);
}

static void Agree(size_t index) {
    const PlatformClock *source = SourceAt(index);
    char name[160];
    snprintf(name, sizeof(name), "%s agrees with %s over the stretch", source->name,
             SourceAt(0)->name);
    NameFits(name);
    if (!StretchHad(name, index)) {
        return;
    }
    if (!Begin(name)) {
        return;
    }
    char said[REPORT_KEPT_DETAIL];
    const ClocksVerdict verdict =
        ClocksJudgeAgree(g_clocks.counted[index], Quantum(index), RateOf(source),
                         g_clocks.counted[0], Quantum(0), RateOf(SourceAt(0)), said, sizeof(said));
    Cite(said, sizeof(said), source->rate_from);
    Verdict(name, CHECK_LEVEL, verdict, said);
}

// ---- sleeps, timed by the first source ----

/// Nanoseconds of @p counts of the first source.
static uint64_t FirstNanoseconds(uint64_t counts) {
    const PlatformClock *first = SourceAt(0);
    return (uint64_t)((double)counts * (double)first->rate_den * 1000000000.0 /
                      (double)first->rate_num);
}

static void Nap(uint32_t ms) {
    char name[160];
    snprintf(name, sizeof(name),
             "nanosleep of %lu ms never ends early and ends within %lu ms of it, timed by %s",
             (unsigned long)ms, (unsigned long)(CLOCKS_SLEEP_LATE_NS / 1000000u),
             SourceAt(0)->name);
    NameFits(name);
    if (!Begin(name)) {
        return;
    }
    const struct timespec asked = { (time_t)(ms / 1000u), (long)(ms % 1000u) * 1000000L };
    uint64_t slept[CLOCKS_SLEEP_TRIES] = { 0 };
    for (size_t i = 0; i < CLOCKS_SLEEP_TRIES; ++i) {
        uint64_t before = 0;
        uint64_t after = 0;
        if (!ReadSource(0, &before)) {
            Unread(name, 0);
            return;
        }
        errno = 0;
        const int result = nanosleep(&asked, NULL);
        const int error = errno;
        if (result != 0) {
            char said[160];
            snprintf(said, sizeof(said), "nanosleep returned %d with errno %d (%s)", result, error,
                     strerror(error));
            if (error == ENOSYS) {
                ReportSkip(SUITE, name, REPORT_REASON_UNAVAILABLE, said);
            } else {
                ReportCase(SUITE, name, CHECK_LEVEL, false, said);
            }
            return;
        }
        if (!ReadSource(0, &after)) {
            Unread(name, 0);
            return;
        }
        slept[i] = FirstNanoseconds(ClocksForward(before, after, SourceAt(0)->bits));
    }
    const uint64_t step = SourceAt(0)->step != 0u ? SourceAt(0)->step : 1u;
    char said[REPORT_KEPT_DETAIL];
    const bool passed = ClocksJudgeSleep((uint64_t)ms * 1000000u, slept,
                                         FirstNanoseconds(step) + 1u, said, sizeof(said));
    ReportCase(SUITE, name, CHECK_LEVEL, passed, said);
}

// ---- a date, watched against the first source ----

static void Date(size_t index) {
    const PlatformClock *source = SourceAt(index);
    char name[160];
    snprintf(name, sizeof(name), "%s moves one second at a time, as %s's seconds go", source->name,
             SourceAt(0)->name);
    NameFits(name);
    if (!Begin(name)) {
        return;
    }
    FirstWatch watch;
    uint64_t date = 0;
    if (!WatchBegin(&watch)) {
        char why[200];
        WatchWhy(&watch, why, sizeof(why));
        ReportCase(SUITE, name, CHECK_LEVEL, false, why);
        return;
    }
    if (!ReadSource(index, &date)) {
        Unread(name, index);
        return;
    }
    ClocksDate seen = { 0 };
    uint64_t start = 0;
    uint32_t change = 0;
    // The change that starts the watch, then CLOCKS_DATE_CHANGES more, each within its wait
    while (change <= CLOCKS_DATE_CHANGES) {
        const uint64_t waited_from = watch.moved;
        uint64_t now = date;
        while (now == date) {
            if (!WatchLook(&watch) ||
                watch.moved - waited_from > FirstCountsIn(CLOCKS_DATE_WAIT_MS)) {
                break;
            }
            if (!ReadSource(index, &now)) {
                Unread(name, index);
                return;
            }
        }
        if (now == date) {
            break;
        }
        if (now < date) {
            seen.back = true;
            seen.back_from = date;
            seen.back_to = now;
            break;
        }
        if (change == 0u) {
            seen.from = now;
            start = watch.moved;
        } else {
            const uint64_t moved = now - date;
            seen.smallest = seen.smallest == 0u || moved < seen.smallest ? moved : seen.smallest;
            seen.largest = moved > seen.largest ? moved : seen.largest;
            seen.changes = change;
            seen.to = now;
            seen.first_counted = watch.moved - start;
        }
        date = now;
        ++change;
    }
    char said[REPORT_KEPT_DETAIL];
    if (g_clocks.state[0] != PLATFORM_CLOCK_READ || watch.still >= CLOCKS_STILL_READS) {
        WatchWhy(&watch, said, sizeof(said));
        ReportCase(SUITE, name, CHECK_LEVEL, false, said);
        return;
    }
    ClocksVerdict verdict = CLOCKS_FAIL;
    if (change == 0u && !seen.back) {
        snprintf(said, sizeof(said), "the date stayed %llu for %lu ms of %s",
                 (unsigned long long)date, (unsigned long)CLOCKS_DATE_WAIT_MS, SourceAt(0)->name);
    } else {
        verdict = ClocksJudgeDate(&seen, CLOCKS_DATE_CHANGES, RateOf(SourceAt(0)), said,
                                  sizeof(said));
    }
    Verdict(name, CHECK_LEVEL, verdict, said);
}

void RunClocks(void) {
    g_clocks = (ClocksState){ 0 };
    const PlatformClocks *machine = PlatformClocksOf();
    if (machine == NULL || machine->count == 0u || machine->sources == NULL ||
        machine->sources[0].kind != PLATFORM_CLOCK_COUNTER || machine->sources[0].rate_num == 0u) {
        const char *why = machine == NULL ? PlatformError()
                                          : "its first source is not a counter with a documented "
                                            "rate, which the others are timed with";
        ReportSkip(SUITE, "the machine lists its time sources", REPORT_REASON_UNAVAILABLE,
                   why[0] != '\0' ? why : "the frontend lists none");
        return;
    }
    g_clocks.machine = machine;
    g_clocks.count = machine->count < CLOCKS_SOURCES_MAX ? machine->count : CLOCKS_SOURCES_MAX;
    if (machine->count > CLOCKS_SOURCES_MAX) {
        ReportNote("clocks: the machine lists %lu time sources and the family takes the first %lu",
                   (unsigned long)machine->count, (unsigned long)CLOCKS_SOURCES_MAX);
    }
    bool opened = false;
    if (machine->open != NULL) {
        char why[160] = "";
        opened = machine->open(why, sizeof(why));
        if (!opened) {
            snprintf(g_clocks.skip_why, sizeof(g_clocks.skip_why),
                     "the machine's time sources did not come up: %s", why);
        }
    }
    for (size_t i = 0; i < g_clocks.count; ++i) {
        if (SourceAt(i)->kind == PLATFORM_CLOCK_COUNTER) {
            Steps(i);
        }
    }
    Stretch();
    Blank();
    for (size_t i = 0; i < g_clocks.count; ++i) {
        if (SourceAt(i)->kind != PLATFORM_CLOCK_COUNTER) {
            continue;
        }
        Rate(i);
        Reported(i);
        if (i > 0u) {
            Agree(i);
        }
    }
    for (size_t i = 0; i < sizeof(SLEEPS_MS) / sizeof(SLEEPS_MS[0]); ++i) {
        Nap(SLEEPS_MS[i]);
    }
    for (size_t i = 0; i < g_clocks.count; ++i) {
        if (SourceAt(i)->kind == PLATFORM_CLOCK_DATE) {
            Date(i);
        }
    }
    if (opened && machine->close != NULL) {
        machine->close();
    }
}
