// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/// What a frontend gives the engine that its C library does not: the one place the engine and the
/// shared cases meet the machine they run on (docs/Frontends.md). Files, time and threads come
/// from the C library itself, which every frontend has: stdio, clock_gettime and pthreads, newlib
/// on the consoles, bionic on Android, glibc on a PC. Each frontend links one source that defines
/// these: source/platform_switch.c, source/platform_host.c, android's platform_android.c.

/// Writes one line to the machine's log: the debug string service on the console, which an
/// emulator logs; logcat on Android; standard output on a PC. @p line is @p length bytes, with no
/// newline. Every report line goes here as well as to the file, and so does the program's last
/// word, `AMBERLITH DONE ...`.
void PlatformLog(const char *line, size_t length);

/// Whether PlatformLog writes to standard output, where a case can read its own line back: the
/// host build's alone.
bool PlatformLogIsStandardOutput(void);

/// Why the last call below that answered false did: a sentence for the case's detail.
const char *PlatformError(void);

/// Brings up the sockets the shared socket cases use, and takes them down again. False when the
/// machine has none, and those cases skip with PlatformError's sentence.
bool PlatformSocketsOpen(void);
void PlatformSocketsClose(void);

/// Whether the machine says its network is off, as a clause in @p out: on the console nifm, with
/// wireless communication off (flight mode) or no connection up. Returns its length; nought, with
/// an empty string, when the machine says it is on or the frontend has no such question to ask.
size_t PlatformNetworkOff(char *out, size_t out_size);

/// A surface the shared drawing cases draw into and read back: RGBA, 8 bits a channel, rows from
/// the top. Only a frontend whose steps run the draw suite defines these. One open at a time, at
/// most PLATFORM_SURFACE_MAX pixels a side.
#define PLATFORM_SURFACE_MAX 256u
bool PlatformSurfaceOpen(uint32_t width, uint32_t height);

/// Fills the surface with one colour.
bool PlatformSurfaceClear(const uint8_t rgba[4]);

/// One triangle of one colour, its corners in pixels from the surface's top-left corner, x right
/// and y down, filled by the machine's own rasteriser with its usual rules.
bool PlatformSurfaceTriangle(const float xy[6], const uint8_t rgba[4]);

/// Every pixel into @p out: width times height times 4 bytes, rows from the top.
bool PlatformSurfaceRead(uint8_t *out);

void PlatformSurfaceClose(void);

/// What one of the machine's time sources keeps, for the clocks family (docs/families/Clocks.md):
/// a counter, read in counts that come at a rate, or a date, in whole seconds since an epoch.
typedef enum {
    PLATFORM_CLOCK_COUNTER,
    PLATFORM_CLOCK_DATE,
} PlatformClockKind;

/// How a read of a time source went: a count, a clock this machine does not have, whose cases
/// skip as unavailable, or a refusal, whose cases fail with what the machine answered.
typedef enum {
    PLATFORM_CLOCK_READ,
    PLATFORM_CLOCK_ABSENT,
    PLATFORM_CLOCK_FAILED,
} PlatformClockRead;

/// One of the machine's time sources, as its frontend lists it. Every value it documents names
/// where: a manual, an SDK's header or source, a public hardware reference, never an emulator.
/// A nought is a value no document gives yet, which the family reports as unreferenced, with
/// what it measured.
typedef struct {
    /// What the case names call it: the register or the call ("CNTPCT_EL0").
    const char *name;
    PlatformClockKind kind;
    /// Its width: 64, or fewer for a counter that wraps, which the family reads often enough to
    /// see every wrap.
    uint32_t bits;
    /// Counts a second, the fraction rate_num / rate_den; rate_num nought for no reference. A
    /// date's is one.
    uint64_t rate_num;
    uint64_t rate_den;
    const char *rate_from;
    /// The counts it moves by, its resolution; nought for no reference. A date's is one.
    uint64_t step;
    const char *step_from;
    /// Reads it into @p count; when it does not, @p why says what the machine answered.
    PlatformClockRead (*read)(uint64_t *count, char *why, size_t why_size);
    /// The rate the machine reports for it, in counts a second, and the call that reports it;
    /// NULL for a source whose rate the machine reports nowhere.
    bool (*reported)(uint64_t *hz);
    const char *reported_by;
} PlatformClock;

/// The machine's time sources and its display's vertical blank, the beat the family counts them
/// against.
typedef struct {
    /// The first is the one the others, the sleeps and the vertical blank are timed with: a
    /// counter whose rate is documented.
    const PlatformClock *sources;
    size_t count;
    /// Brings up what the sources need (a timer to start), and takes it down again; NULL when
    /// nothing does. False, with @p why, skips every case of the family.
    bool (*open)(char *why, size_t why_size);
    void (*close)(void);
    /// Brings up the vertical blank, and takes it down again; NULL for a machine with no
    /// display, whose sources' rates are then not counted. False, with @p why, skips the cases
    /// that count against it.
    bool (*vblank_open)(char *why, size_t why_size);
    void (*vblank_close)(void);
    /// How many vertical blanks came since vblank_open. Asked in a loop that reads the sources
    /// in between, so a machine that can only look whether one came looks each time.
    uint32_t (*vblanks)(void);
    /// What the case names call the beat, its rate in vertical blanks a second as a fraction
    /// (vblank_num nought for no reference), and where that rate is documented.
    const char *vblank_name;
    uint64_t vblank_num;
    uint64_t vblank_den;
    const char *vblank_from;
} PlatformClocks;

/// The machine's time sources, for the clocks family; NULL for a frontend that lists none yet,
/// with PlatformError's sentence, which every case of the family is then skipped with.
const PlatformClocks *PlatformClocksOf(void);

#ifdef __cplusplus
}
#endif
