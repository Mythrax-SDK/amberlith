// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "gameref.h"
#include "wimsyref.h"

#ifdef __cplusplus
extern "C" {
#endif

/// What a run of a level says, the same on every frontend that draws one, whatever it draws it
/// through: its cases' names, its judged frames held to the reference, and its times and notes.
/// The plain program draws a level through deko3d (tests/t_wimsy.c), the mod through a game's
/// NVN (mod/wimsy_nvn.c); a report of either is a report of the same cases. No libnx, so the host
/// build holds the names.

/// Room for a name as the journal keeps one (JOURNAL_NAME_MAX); the widest a level makes, its
/// shape's tag and 36000 frames in it, is 127 characters at most, which a report line carries
/// whole.
#define WIMSY_CASE_NAME_MAX 160u

/// A level's cases, in the order a run reports them.
typedef struct {
    uint32_t level;
    uint32_t frames;
    /// What every name starts with: `level 5`, and at the game level in a shape off its default
    /// the shape's tag (WimsyShapeTag), `level 5 (c100 s4)`.
    char label[64];
    /// The bring-up, the frames, the judged frames by number, a heavy level's read back of what
    /// its compute program stored, and the timed cases.
    char bring_up[WIMSY_CASE_NAME_MAX];
    char frames_name[WIMSY_CASE_NAME_MAX];
    uint32_t judged[WIMSY_JUDGED];
    uint32_t judged_count;
    char judged_names[WIMSY_JUDGED][WIMSY_CASE_NAME_MAX];
    char peek[WIMSY_CASE_NAME_MAX];
    char times[GAME_TIME_CASES][WIMSY_CASE_NAME_MAX];
} WimsyCases;

/// The cases of @p level in a run of @p frames frames.
void WimsyCasesOf(WimsyCases *out, uint32_t level, uint32_t frames);

/// Which judged frame frame @p frame is, or WIMSY_JUDGED when it is none.
uint32_t WimsyJudgedIndex(const WimsyCases *cases, uint32_t frame);

/// The case of judged frame @p j: @p kept, the machine's frame, held to the reference, the
/// judge's picture its own. @p expected (WIMSY_IMAGE_BYTES) and @p verdicts (WIMSY_PIXELS) are
/// the judge's scratch.
void WimsyJudgeKept(const WimsyCases *cases, uint32_t j, const uint8_t *kept, uint8_t *expected,
                    uint8_t *verdicts);

/// What a run's frames left for its times: each frame's present to present, the main and render
/// threads' parts and the render thread's recording, in microseconds; what each frame put on the
/// graphics unit and the kernel's count of the render thread's time (GameWorkDoneOf); how many
/// frames were presented; and the copies the judge keeps after their frames' present, how many
/// and the longest.
typedef struct {
    const uint32_t *present_us;
    const uint32_t *main_us;
    const uint32_t *render_us;
    const uint32_t *recording_us;
    const GameFrameWork *work;
    uint32_t thread_result;
    const uint32_t *thread_us;
    const uint32_t *waited_us;
    const uint32_t *waited_counted_us;
    uint32_t presented;
    uint32_t copied;
    uint32_t copy_longest;
    /// Room for 3 * frames values the stats are worked out in: a frontend that runs no level
    /// keeps none.
    uint32_t *scratch;
} WimsyRunTimes;

/// The timed cases and the three notes of a run, frame 0 left out as the warm-up and present to
/// present without the judged frames, whose copies fall in it; @p frames_said, how the frames ran,
/// ends the parts' note when not NULL (the mod's one thread says it there).
void WimsyReportTimes(const WimsyCases *cases, const WimsyRunTimes *times, const char *frames_said);

#ifdef __cplusplus
}
#endif
