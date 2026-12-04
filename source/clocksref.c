// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clocksref.h"

#include <stdio.h>
#include <string.h>

// The clocks family's judge (clocksref.h). Rates are compared as doubles: the counts of two
// seconds fit a double's 53 bits exactly, and a bound of parts in a million needs no more.

void ClocksRateText(ClocksRate rate, char *out, size_t out_size) {
    if (out == NULL || out_size == 0u) {
        return;
    }
    if (rate.num == 0u || rate.den == 0u) {
        snprintf(out, out_size, "no reference");
    } else if (rate.num % rate.den == 0u) {
        snprintf(out, out_size, "%llu", (unsigned long long)(rate.num / rate.den));
    } else {
        snprintf(out, out_size, "%.4f", (double)rate.num / (double)rate.den);
    }
}

/// Seconds that @p counted counts at @p rate take; @p rate has a reference.
static double SecondsOf(uint64_t counted, ClocksRate rate) {
    return (double)counted * (double)rate.den / (double)rate.num;
}

static double PerSecond(ClocksRate rate) {
    return (double)rate.num / (double)rate.den;
}

/// How far @p got is from @p want, in parts in a million, signed; @p want is not nought.
static double PartsOff(double got, double want) {
    return (got / want - 1.0) * 1000000.0;
}

static bool WithinParts(double parts, double bound) {
    return parts <= bound && parts >= -bound;
}

/// One step's share of a count, in parts in a million.
static double StepShare(uint64_t counted, uint64_t quantum) {
    return counted > 0u ? (double)(quantum > 0u ? quantum : 1u) * 1000000.0 / (double)counted : 0.0;
}

double ClocksBound(uint64_t counted, uint64_t quantum) {
    return (double)CLOCKS_RATE_PPM + StepShare(counted, quantum);
}

static bool Documented(ClocksRate rate) {
    return rate.num != 0u && rate.den != 0u;
}

uint64_t ClocksForward(uint64_t last, uint64_t now, uint32_t bits) {
    const uint64_t moved = now - last;
    if (bits >= 64u || bits == 0u) {
        return moved;
    }
    return moved & ((UINT64_C(1) << bits) - 1u);
}

bool ClocksWentBack(uint64_t last, uint64_t now, uint32_t bits) {
    if (bits >= 64u || bits == 0u) {
        return now < last;
    }
    return ClocksForward(last, now, bits) > (UINT64_C(1) << (bits - 1u));
}

static uint64_t CommonDivisor(uint64_t a, uint64_t b) {
    while (b != 0u) {
        const uint64_t rest = a % b;
        a = b;
        b = rest;
    }
    return a;
}

void ClocksStepsAdd(ClocksSteps *steps, uint64_t last, uint64_t now, uint32_t bits) {
    if (steps == NULL) {
        return;
    }
    ++steps->steps;
    if (ClocksWentBack(last, now, bits)) {
        if (steps->backs++ == 0u) {
            steps->back_from = last;
            steps->back_to = now;
        }
        return;
    }
    const uint64_t step = ClocksForward(last, now, bits);
    if (step == 0u) {
        ++steps->zeros;
        return;
    }
    steps->moved += step;
    if (steps->smallest == 0u || step < steps->smallest) {
        steps->smallest = step;
    }
    if (step > steps->largest) {
        steps->largest = step;
    }
    steps->divisor = CommonDivisor(steps->divisor, step);
}

bool ClocksJudgeBack(const ClocksSteps *steps, char *out, size_t out_size) {
    if (steps->backs == 0u) {
        snprintf(out, out_size, "no step back in %lu steps; it moved %llu counts",
                 (unsigned long)steps->steps, (unsigned long long)steps->moved);
        return true;
    }
    snprintf(out, out_size, "%lu steps back in %lu, the first from %llu to %llu",
             (unsigned long)steps->backs, (unsigned long)steps->steps,
             (unsigned long long)steps->back_from, (unsigned long long)steps->back_to);
    return false;
}

ClocksVerdict ClocksJudgeStep(const ClocksSteps *steps, uint64_t documented, char *out,
                              size_t out_size) {
    if (steps->moved == 0u) {
        snprintf(out, out_size, "it did not move in %lu steps", (unsigned long)steps->steps);
        return CLOCKS_FAIL;
    }
    // Two reads within one count show each step alone; reads slower than the counter show sums
    // of steps, which its step divides.
    const bool fast = steps->zeros > 0u;
    const uint64_t seen = fast ? steps->smallest : steps->divisor;
    char how[160];
    if (fast) {
        snprintf(how, sizeof(how),
                 "%lu of %lu steps were nought, so reads came within one count, and the smallest "
                 "step past nought is %llu",
                 (unsigned long)steps->zeros, (unsigned long)steps->steps,
                 (unsigned long long)seen);
    } else {
        snprintf(how, sizeof(how),
                 "no two of %lu reads came within one count; the steps, %llu to %llu, have %llu "
                 "as their greatest common divisor",
                 (unsigned long)steps->steps + 1ul, (unsigned long long)steps->smallest,
                 (unsigned long long)steps->largest, (unsigned long long)seen);
    }
    if (documented == 0u) {
        snprintf(out, out_size, "%s; no document gives its step", how);
        return CLOCKS_UNREFERENCED;
    }
    snprintf(out, out_size, "%s, expected %llu", how, (unsigned long long)documented);
    return seen == documented ? CLOCKS_PASS : CLOCKS_FAIL;
}

double ClocksPerBlank(const uint64_t at_edge[], const uint32_t edge[], uint32_t count) {
    if (count < 2u) {
        return 0.0;
    }
    // Counts are taken from the first edge's, so the sums stay small enough to be exact
    double mean_x = 0.0;
    double mean_y = 0.0;
    for (uint32_t i = 0; i < count; ++i) {
        mean_x += (double)edge[i];
        mean_y += (double)(at_edge[i] - at_edge[0]);
    }
    mean_x /= (double)count;
    mean_y /= (double)count;
    double across = 0.0;
    double spread = 0.0;
    for (uint32_t i = 0; i < count; ++i) {
        const double x = (double)edge[i] - mean_x;
        across += x * ((double)(at_edge[i] - at_edge[0]) - mean_y);
        spread += x * x;
    }
    return spread > 0.0 ? across / spread : 0.0;
}

ClocksVerdict ClocksJudgeRate(uint64_t counted, uint64_t quantum, uint64_t first_counted,
                              double per_blank, ClocksRate beat, ClocksRate documented, char *out,
                              size_t out_size) {
    if (per_blank <= 0.0 || first_counted == 0u) {
        snprintf(out, out_size, "counted %llu with no vertical blank to count over",
                 (unsigned long long)counted);
        return CLOCKS_FAIL;
    }
    char want[32];
    ClocksRateText(documented, want, sizeof(want));
    const double blanks = (double)first_counted / per_blank;
    if (!Documented(beat)) {
        snprintf(out, out_size,
                 "counted %llu over %.3f vertical blanks, %.1f a blank; the blanks' rate has no "
                 "reference, the documented rate is %s",
                 (unsigned long long)counted, blanks, (double)counted / blanks, want);
        return CLOCKS_UNREFERENCED;
    }
    char beat_text[32];
    ClocksRateText(beat, beat_text, sizeof(beat_text));
    const double got = (double)counted * PerSecond(beat) / blanks;
    if (!Documented(documented)) {
        snprintf(out, out_size,
                 "counted %llu over %.3f vertical blanks at %s a second: %.1f a second; no "
                 "document gives its rate",
                 (unsigned long long)counted, blanks, beat_text, got);
        return CLOCKS_UNREFERENCED;
    }
    const double parts = PartsOff(got, PerSecond(documented));
    const double bound = ClocksBound(counted, quantum);
    snprintf(out, out_size,
             "counted %llu over %.3f vertical blanks at %s a second: %.1f a second, %+.1f parts in "
             "a million from the documented %s, within %.1f (%lu and a step of %llu)",
             (unsigned long long)counted, blanks, beat_text, got, parts, want, bound,
             (unsigned long)CLOCKS_RATE_PPM, (unsigned long long)quantum);
    return WithinParts(parts, bound) ? CLOCKS_PASS : CLOCKS_FAIL;
}

ClocksVerdict ClocksJudgeVblank(double per_blank, uint32_t edges, ClocksRate first_rate,
                                ClocksRate beat, char *out, size_t out_size) {
    if (per_blank <= 0.0) {
        snprintf(out, out_size, "%lu edges of vertical blanks, with nothing to fit a length to",
                 (unsigned long)edges);
        return CLOCKS_FAIL;
    }
    char want[32];
    ClocksRateText(beat, want, sizeof(want));
    if (!Documented(first_rate)) {
        snprintf(out, out_size,
                 "a vertical blank is %.1f counts of the first source over %lu edges, whose rate "
                 "has no reference",
                 per_blank, (unsigned long)edges);
        return CLOCKS_UNREFERENCED;
    }
    const double got = PerSecond(first_rate) / per_blank;
    if (!Documented(beat)) {
        snprintf(out, out_size,
                 "a vertical blank is %.1f counts of the first source over %lu edges: %.4f a "
                 "second; no document gives the blanks' rate",
                 per_blank, (unsigned long)edges, got);
        return CLOCKS_UNREFERENCED;
    }
    const double parts = PartsOff(got, PerSecond(beat));
    snprintf(out, out_size,
             "a vertical blank is %.1f counts of the first source over %lu edges: %.4f a second, "
             "%+.1f parts in a million from the documented %s, within %lu",
             per_blank, (unsigned long)edges, got, parts, want, (unsigned long)CLOCKS_RATE_PPM);
    return WithinParts(parts, (double)CLOCKS_RATE_PPM) ? CLOCKS_PASS : CLOCKS_FAIL;
}

ClocksVerdict ClocksJudgeAgree(uint64_t counted, uint64_t quantum, ClocksRate rate,
                               uint64_t first_counted, uint64_t first_quantum,
                               ClocksRate first_rate, char *out, size_t out_size) {
    if (first_counted == 0u) {
        snprintf(out, out_size, "the first source did not move while this one counted %llu",
                 (unsigned long long)counted);
        return CLOCKS_FAIL;
    }
    if (!Documented(first_rate)) {
        snprintf(out, out_size,
                 "counted %llu while the first source counted %llu, whose rate has no reference",
                 (unsigned long long)counted, (unsigned long long)first_counted);
        return CLOCKS_UNREFERENCED;
    }
    const double first_seconds = SecondsOf(first_counted, first_rate);
    if (!Documented(rate)) {
        snprintf(out, out_size,
                 "counted %llu in %.6f s of the first source: %.1f a second; no document gives "
                 "its rate",
                 (unsigned long long)counted, first_seconds, (double)counted / first_seconds);
        return CLOCKS_UNREFERENCED;
    }
    const double seconds = SecondsOf(counted, rate);
    const double parts = PartsOff(seconds, first_seconds);
    const double bound = ClocksBound(counted, quantum) + StepShare(first_counted, first_quantum);
    snprintf(out, out_size,
             "counted %llu, %.6f s, while the first source counted %llu, %.6f s: %+.1f parts in "
             "a million, within %.1f (%lu and steps of %llu and %llu)",
             (unsigned long long)counted, seconds, (unsigned long long)first_counted,
             first_seconds, parts, bound, (unsigned long)CLOCKS_RATE_PPM,
             (unsigned long long)quantum, (unsigned long long)first_quantum);
    return WithinParts(parts, bound) ? CLOCKS_PASS : CLOCKS_FAIL;
}

ClocksVerdict ClocksJudgeReported(uint64_t reported, ClocksRate documented, double counted,
                                  char *out, size_t out_size) {
    char counted_text[48] = "";
    if (counted > 0.0) {
        snprintf(counted_text, sizeof(counted_text), "; counted %.1f a second", counted);
    }
    if (!Documented(documented)) {
        snprintf(out, out_size, "reports %llu a second; no document gives its rate%s",
                 (unsigned long long)reported, counted_text);
        return CLOCKS_UNREFERENCED;
    }
    char want[32];
    ClocksRateText(documented, want, sizeof(want));
    snprintf(out, out_size, "reports %llu a second, documented %s%s", (unsigned long long)reported,
             want, counted_text);
    const bool fits = reported <= UINT64_MAX / documented.den;
    return fits && reported * documented.den == documented.num ? CLOCKS_PASS : CLOCKS_FAIL;
}

bool ClocksJudgeSleep(uint64_t asked_ns, const uint64_t slept_ns[CLOCKS_SLEEP_TRIES],
                      uint64_t slack_ns, char *out, size_t out_size) {
    uint64_t sorted[CLOCKS_SLEEP_TRIES];
    memcpy(sorted, slept_ns, sizeof(sorted));
    for (size_t i = 1; i < CLOCKS_SLEEP_TRIES; ++i) {
        for (size_t j = i; j > 0u && sorted[j - 1u] > sorted[j]; --j) {
            const uint64_t moved = sorted[j];
            sorted[j] = sorted[j - 1u];
            sorted[j - 1u] = moved;
        }
    }
    uint32_t early = 0;
    size_t first_early = 0;
    for (size_t i = 0; i < CLOCKS_SLEEP_TRIES; ++i) {
        if (slept_ns[i] + slack_ns < asked_ns && early++ == 0u) {
            first_early = i;
        }
    }
    const uint64_t middle = sorted[CLOCKS_SLEEP_TRIES / 2u];
    const uint64_t late = middle > asked_ns ? middle - asked_ns : 0u;
    char tries[160] = "";
    size_t used = 0;
    for (size_t i = 0; i < CLOCKS_SLEEP_TRIES && used < sizeof(tries); ++i) {
        const int wrote = snprintf(tries + used, sizeof(tries) - used, "%s%llu", i > 0u ? ", " : "",
                                   (unsigned long long)slept_ns[i]);
        if (wrote < 0) {
            break;
        }
        used += (size_t)wrote;
    }
    char early_text[96] = "none early";
    if (early > 0u) {
        snprintf(early_text, sizeof(early_text), "%lu early, the first, try %lu, by %llu ns",
                 (unsigned long)early, (unsigned long)first_early + 1ul,
                 (unsigned long long)(asked_ns - slept_ns[first_early]));
    }
    snprintf(out, out_size,
             "asked %llu ns; slept %s ns; the middle try ended %llu ns late, within %lu; %s (a "
             "step of the clock that timed them is %llu ns)",
             (unsigned long long)asked_ns, tries, (unsigned long long)late,
             (unsigned long)CLOCKS_SLEEP_LATE_NS, early_text, (unsigned long long)slack_ns);
    return early == 0u && late <= CLOCKS_SLEEP_LATE_NS;
}

ClocksVerdict ClocksJudgeDate(const ClocksDate *date, uint32_t wanted, ClocksRate first_rate,
                              char *out, size_t out_size) {
    if (date->back) {
        snprintf(out, out_size, "the date went back from %llu to %llu",
                 (unsigned long long)date->back_from, (unsigned long long)date->back_to);
        return CLOCKS_FAIL;
    }
    if (date->changes < wanted) {
        snprintf(out, out_size,
                 "the date changed %lu times after its first change, of %lu waited for",
                 (unsigned long)date->changes, (unsigned long)wanted);
        return CLOCKS_FAIL;
    }
    if (date->smallest != 1u || date->largest != 1u) {
        snprintf(out, out_size,
                 "the date moved from %llu to %llu in changes of %llu to %llu seconds, not one at "
                 "a time",
                 (unsigned long long)date->from, (unsigned long long)date->to,
                 (unsigned long long)date->smallest, (unsigned long long)date->largest);
        return CLOCKS_FAIL;
    }
    const uint64_t seconds = date->to - date->from;
    if (!Documented(first_rate)) {
        snprintf(out, out_size,
                 "the date moved from %llu to %llu over %llu counts of the first source, whose "
                 "rate has no reference",
                 (unsigned long long)date->from, (unsigned long long)date->to,
                 (unsigned long long)date->first_counted);
        return CLOCKS_UNREFERENCED;
    }
    const double first_seconds = SecondsOf(date->first_counted, first_rate);
    const double parts = PartsOff(first_seconds, (double)seconds);
    snprintf(out, out_size,
             "the date moved one second at a time from %llu to %llu, %llu s, over %.6f s of the "
             "first source: %+.1f parts in a million, within %lu",
             (unsigned long long)date->from, (unsigned long long)date->to,
             (unsigned long long)seconds, first_seconds, parts, (unsigned long)CLOCKS_DATE_PPM);
    return WithinParts(parts, (double)CLOCKS_DATE_PPM) ? CLOCKS_PASS : CLOCKS_FAIL;
}
