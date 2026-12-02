// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

// The PS3's frontend (docs/Frontends.md, docs/PS3.md): the engine as the other frontends run it,
// from the game folder of its title, AMBR00001, with the PS3's steps: the judge, then the libc
// family whole, the C library (PSL1GHT's newlib, as the consoles'), its threads and clock, and the
// network module's sockets on loopback. No screens: a run leaves when its report is closed,
// whatever the mode file says.

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/process.h>
#include <sys/stat.h>

#include "mode.h"
#include "platform.h"
#include "report.h"
#include "runner.h"
#include "tests/tests.h"

static void RunSupportSteps(void) {
    RunSupport();
    RunSupportPerf();
    RunSupportSettle();
}

// The judge first and always, as on every frontend; then the C library's cases.
static const RunnerStep STEPS[] = {
    { "selfcheck", RunSelfcheck, 0, false, false },
    { "support", RunSupportSteps, 0, false, false },
    { "reference", RunReference, 0, false, false },
    { "libc", RunLibc, MODE_FAMILY_LIBC, false, true },
    { "system", RunSystem, MODE_FAMILY_LIBC, false, true },
    { "socket", RunSocket, MODE_FAMILY_LIBC, false, true },
};

/// The title's folder on the internal drive, where its package installs it: the root and, under
/// it, the C library's place for temporary files, which the support suite writes its checks in.
#define PS3_GAME "/dev_hdd0/game/AMBR00001"
#define PS3_ROOT PS3_GAME "/USRDIR"
#define PS3_TMP PS3_ROOT "/tmp"

static struct {
    RunnerFrontend frontend;
    Runner runner;
} g_frontend_ps3 = {
    .frontend = {
        .root = PS3_ROOT,
        .version = AMBERLITH_VERSION,
        .build = AMBERLITH_BUILD,
        .hash = AMBERLITH_HASH,
        .steps = STEPS,
        .step_count = sizeof(STEPS) / sizeof(STEPS[0]),
        .present = (uint32_t)MODE_FAMILY_LIBC,
        .asked = 0u,
    },
};

// The main thread's priority, lv2's usual for a program's, and its stack, which the process
// parameters give lv2: the most it takes, 1 MiB, which the judge's support cases need for the
// records they keep on it, as on the other frontends.
SYS_PROCESS_PARAM(1001, SYS_PROCESS_SPAWN_STACK_SIZE_1M)

/// @p path made, when it is not there: a folder lv2 refuses goes on the log with its errno, and
/// the runner says what it cannot write under it.
static void MakeFolder(const char *path) {
    if (mkdir(path, 0777) != 0 && errno != EEXIST) {
        char said[160];
        snprintf(said, sizeof(said), "amberlith: mkdir %s failed with errno %d", path, errno);
        PlatformLog(said, strlen(said));
    }
}

int main(void) {
    // The title's folders, which a program started on its own, not from its package, may not
    // have yet
    MakeFolder("/dev_hdd0/game");
    MakeFolder(PS3_GAME);
    MakeFolder(PS3_ROOT);
    MakeFolder(PS3_TMP);
    setenv("TMPDIR", PS3_TMP, 1);
    Runner *const runner = &g_frontend_ps3.runner;
    if (!RunnerInit(runner, &g_frontend_ps3.frontend)) {
        static const char said[] = "amberlith: the runner refused " PS3_ROOT;
        PlatformLog(said, sizeof(said) - 1u);
        return 1;
    }
    const RunMode from_file = RunnerModeFromFile(runner->mode_path);
    RunnerPlan(runner, &from_file);
    // No screen to ask whether to go on with a run left in the middle: it goes on, as a quick run
    // does on the console.
    RunMode mode = RunnerModeAtStart(runner, &from_file);
    RunnerOpen(runner, &mode);
    if (runner->plan.start == JOURNAL_FRESH) {
        RunnerBeginJournal(runner, &from_file, &mode);
    }
    const uint32_t families = RunnerFamilies(runner, &mode);
    RunnerApplyMode(runner, &mode);
    if (runner->plan.start == JOURNAL_FRESH && mode.detailed) {
        ReportNote("detailed: the PS3's frontend has no screens, so the run leaves once its "
                   "report is closed, as a quick one does");
    }
    const bool timing = !mode.no_timing;
    RunnerSteps(runner, families, timing, nullptr);
    RunnerFinish(runner, &mode, timing);
    return (int)ReportFailed();
}
