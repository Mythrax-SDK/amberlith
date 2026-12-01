// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include <stdio.h>
#include <string.h>

#include "check.h"
#include "picture.h"
#include "report.h"
#include "wimsyrun.h"

static const char *const SUITE = "wimsy";

void WimsyCasesOf(WimsyCases *out, uint32_t level, uint32_t frames) {
    memset(out, 0, sizeof(*out));
    out->level = level;
    out->frames = frames;
    // The game level in a shape off the one it was made with is cases of their own, its shape in
    // their names, so a baseline never holds one shape to another's times.
    char *const label = out->label;
    snprintf(label, sizeof(out->label), "level %u", (unsigned)level);
    if (level == WIMSY_LEVEL_GAME && !WimsyShapeIsDefault(WimsyShapeOf())) {
        char shape[40];
        WimsyShapeTag(shape, sizeof(shape), WimsyShapeOf());
        snprintf(label, sizeof(out->label), "level %u (%s)", (unsigned)level, shape);
    }
    snprintf(out->bring_up, sizeof(out->bring_up),
             "%s, %s: a graphics device and a way to the display come up", label,
             WimsyLevelName(level));
    snprintf(out->frames_name, sizeof(out->frames_name), "%s: %u frames are drawn and presented",
             label, (unsigned)frames);
    out->judged_count = WimsyJudgedFrames(frames, out->judged);
    for (uint32_t j = 0; j < out->judged_count; ++j) {
        snprintf(out->judged_names[j], sizeof(out->judged_names[j]),
                 "%s, frame %u of %u is what the processor works out", label,
                 (unsigned)out->judged[j], (unsigned)frames);
    }
    snprintf(out->peek, sizeof(out->peek),
             "%s: the processor reads what a compute program stored, on each of %u frames", label,
             (unsigned)frames);
    static GameTimeCase named[GAME_TIME_CASES];
    (void)GameTimeCases(NULL, frames, named);
    for (uint32_t i = 0; i < GAME_TIME_CASES; ++i) {
        // The label is 48 characters at most, its tag's widest (WimsyShapeTag) in it.
        snprintf(out->times[i], sizeof(out->times[i]), "%.48s, %.*s", label,
                 (int)GAME_TIME_NAME_MAX, named[i].name);
    }
}

uint32_t WimsyJudgedIndex(const WimsyCases *cases, uint32_t frame) {
    for (uint32_t j = 0; j < cases->judged_count; ++j) {
        if (cases->judged[j] == frame) {
            return j;
        }
    }
    return WIMSY_JUDGED;
}

void WimsyJudgeKept(const WimsyCases *cases, uint32_t j, const uint8_t *kept, uint8_t *expected,
                    uint8_t *verdicts) {
    const char *const name = cases->judged_names[j];
    if (!ReportStart(SUITE, name)) {
        return;
    }
    WimsyVerdict verdict;
    WimsyJudge(cases->level, cases->judged[j], cases->frames, kept, expected, verdicts, &verdict);
    (void)PictureBeginOwn(WIMSY_WIDTH, WIMSY_HEIGHT, PICTURE_COLOUR, kept, expected, verdicts);
    char detail[400];
    WimsyDescribeVerdict(detail, sizeof(detail), &verdict);
    // Bit for bit where every range is one value; elsewhere the samples on an edge may fall
    // either way and a colour is held to a range.
    ReportCase(SUITE, name, verdict.exact ? CHECK_EXACT : CHECK_POSITION,
               WimsyVerdictPasses(&verdict), WimsyVerdictPasses(&verdict) ? NULL : detail);
    if (WimsyVerdictPasses(&verdict) && !verdict.exact) {
        ReportNote("wimsy: %s, frame %u: %s", cases->label, (unsigned)cases->judged[j], detail);
    }
}

void WimsyReportTimes(const WimsyCases *cases, const WimsyRunTimes *run, const char *frames_said) {
    const uint32_t frames = cases->frames;
    uint32_t *const sorted = run->scratch;
    uint32_t *const apart_us = run->scratch + frames;
    uint32_t *const apart_frame = run->scratch + 2u * frames;
    static GameTimes times;
    GameTimesOf(&times, frames, run->present_us, run->main_us, run->render_us, run->recording_us,
                sorted);
    // Present to present again without the judged frames: the copies the judge keeps come after
    // a judged frame's present, so they are in its time to the next present and no machine's
    // doing. The frames left keep their own numbers.
    uint32_t apart = 0;
    for (uint32_t k = GAME_WARMUP_FRAMES; k < frames; ++k) {
        if (WimsyJudgedIndex(cases, k) >= WIMSY_JUDGED) {
            apart_us[apart] = run->present_us[k];
            apart_frame[apart++] = k;
        }
    }
    GameFrameStatsOf(apart_us, 0u, apart, sorted, &times.present);
    if (apart != 0u) {
        times.present.longest_at = apart_frame[times.present.longest_at];
        for (uint32_t i = 0; i < times.present.hitches && i < GAME_HITCHES_LISTED; ++i) {
            times.present.hitch_at[i] = apart_frame[times.present.hitch_at[i]];
        }
    }
    static GameTimeCase timed_cases[GAME_TIME_CASES];
    const uint32_t timed = GameTimeCases(&times, frames, timed_cases);
    char detail[160];
    snprintf(detail, sizeof(detail), "%u frames past the warm-up; %u of %u presented",
             (unsigned)timed, (unsigned)run->presented, (unsigned)frames);
    for (uint32_t i = 0; i < GAME_TIME_CASES; ++i) {
        if (timed == 0u) {
            ReportSkip(SUITE, cases->times[i], REPORT_REASON_DEPENDS,
                       "the run's one frame is the warm-up, which the times leave out");
        } else if (ReportStart(SUITE, cases->times[i])) {
            ReportCaseTime(SUITE, cases->times[i], CHECK_NONE, run->presented == frames, detail,
                           timed_cases[i].us);
        }
    }
    char scene[96];
    snprintf(scene, sizeof(scene), "wimsy: %s, %s", cases->label, WimsyLevelName(cases->level));
    char note[REPORT_NOTE_MAX + 1];
    GameDescribeFramesOf(note, sizeof(note), scene, &times);
    ReportNote("%s", note);
    GameDescribePartsOf(note, sizeof(note), scene, &times);
    ReportNote("%s; the %u copies the judge keeps, each after its frame's present, took %u us at "
               "most, and those frames' present to present is left out%s%s",
               note, (unsigned)run->copied, (unsigned)run->copy_longest,
               frames_said != NULL ? "; " : "", frames_said != NULL ? frames_said : "");
    static GameWorkDone done;
    GameWorkDoneOf(&done, frames, run->work, run->thread_result, run->thread_us, run->waited_us,
                   run->waited_counted_us, sorted);
    GameDescribeWorkDoneOf(note, sizeof(note), scene, &times, &done);
    ReportNote("%s", note);
}
