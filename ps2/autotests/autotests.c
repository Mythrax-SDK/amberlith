// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "autotests.h"

#include <kernel.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "autotestsref.h"
#include "report.h"

// The largest output the console printed for one of the suite's programs is 93677 bytes
// (cpu/ee_simd/muldiv); the suite's own schedf buffer is 64 KiB (common-ee.cpp)
#define AT_CAPTURE (128u * 1024u)
#define AT_SCHEDF (64u * 1024u)
// common-ee.cpp's TEST_THREAD_PRIORITY and TEST_THREAD_STACK_SIZE: the kernel tests read the
// priorities around 0x40, from 0x20 below to 0x20 above
#define AT_PRIORITY 0x40
#define AT_STACK 0x8000u

static const char *const SUITE = "ps2autotests";

static struct {
    char capture[AT_CAPTURE];
    size_t length;
    bool overflow;
    char schedf[AT_SCHEDF];
    size_t scheduled;
    void (*program)(void);
    s32 done;
    alignas(16) unsigned char stack[AT_STACK];
    char detail[512];
    // AtDerive's lines, and the console's output with them in place
    struct {
        char prefix[64];
        char value[32];
    } derived[4];
    size_t derived_count;
    char console[AT_CAPTURE];
} g_autotests;

static void Append(char *buffer, size_t size, size_t *length, const char *format, va_list args) {
    const size_t left = size - *length;
    const int wrote = vsnprintf(buffer + *length, left, format, args);
    if (wrote < 0 || (size_t)wrote >= left) {
        g_autotests.overflow = true;
        *length = size - 1u;
        return;
    }
    *length += (size_t)wrote;
}

void AtPrintf(const char *format, ...) {
    va_list args;
    va_start(args, format);
    Append(g_autotests.capture, sizeof(g_autotests.capture), &g_autotests.length, format, args);
    va_end(args);
}

void AtSchedf(const char *format, ...) {
    va_list args;
    va_start(args, format);
    Append(g_autotests.schedf, sizeof(g_autotests.schedf), &g_autotests.scheduled, format, args);
    va_end(args);
}

void AtFlushSchedf(void) {
    AtPrintf("%s", g_autotests.schedf);
    g_autotests.schedf[0] = '\0';
    g_autotests.scheduled = 0u;
}

void AtDerive(const char *prefix, const char *value) {
    if (g_autotests.derived_count < sizeof(g_autotests.derived) / sizeof(g_autotests.derived[0])) {
        snprintf(g_autotests.derived[g_autotests.derived_count].prefix,
                 sizeof(g_autotests.derived[0].prefix), "%s", prefix);
        snprintf(g_autotests.derived[g_autotests.derived_count].value,
                 sizeof(g_autotests.derived[0].value), "%s", value);
    }
    ++g_autotests.derived_count;
}

// The console's output with each derived line's value in place of the one the suite's build
// printed, or nullptr with the reason in g_autotests.detail
static const char *Console(const char *console) {
    if (g_autotests.derived_count == 0u) {
        return console;
    }
    const size_t most = sizeof(g_autotests.derived) / sizeof(g_autotests.derived[0]);
    if (g_autotests.derived_count > most) {
        snprintf(g_autotests.detail, sizeof(g_autotests.detail),
                 "the program derived %u lines, more than the %u kept", (unsigned)g_autotests.derived_count,
                 (unsigned)most);
        return nullptr;
    }
    size_t at = 0u;
    char *const out = g_autotests.console;
    const size_t size = sizeof(g_autotests.console);
    for (const char *line = console; *line != '\0';) {
        const char *end = strchr(line, '\n');
        const size_t length = end ? (size_t)(end - line) + 1u : strlen(line);
        size_t keep = length;
        const char *value = nullptr;
        for (size_t i = 0u; i < g_autotests.derived_count; ++i) {
            const size_t n = strlen(g_autotests.derived[i].prefix);
            if (strncmp(line, g_autotests.derived[i].prefix, n) == 0) {
                keep = n;
                value = g_autotests.derived[i].value;
            }
        }
        const int wrote = snprintf(out + at, size - at, "%.*s%s%s", (int)keep, line, value ? value : "",
                                   value && end ? "\n" : "");
        if (wrote < 0 || (size_t)wrote >= size - at) {
            snprintf(g_autotests.detail, sizeof(g_autotests.detail),
                     "the console's output with its derived lines is past %u bytes", (unsigned)size);
            return nullptr;
        }
        at += (size_t)wrote;
        line += length;
    }
    for (size_t i = 0u; i < g_autotests.derived_count; ++i) {
        if (strstr(console, g_autotests.derived[i].prefix) == nullptr) {
            snprintf(g_autotests.detail, sizeof(g_autotests.detail),
                     "the console printed no line starting \"%s\", which the program derives",
                     g_autotests.derived[i].prefix);
            return nullptr;
        }
    }
    return out;
}

int AtThreadPriority(int thread) {
    ee_thread_status_t status = { 0 };
    return ReferThreadStatus(thread, &status) >= 0 ? status.current_priority : -1;
}

// The suite's testThreadProc: the program, then the semaphore its main waits on
static void Thread(void *unused) {
    g_autotests.program();
    SignalSema(g_autotests.done);
}

// Runs @p program as the suite's main does and hands back what it printed, or nullptr with the
// reason in g_autotests.detail
static const char *Caught(void (*program)(void)) {
    g_autotests.length = 0u;
    g_autotests.capture[0] = '\0';
    g_autotests.scheduled = 0u;
    g_autotests.schedf[0] = '\0';
    g_autotests.overflow = false;
    g_autotests.derived_count = 0u;
    g_autotests.program = program;
    ee_sema_t sema = { .init_count = 0, .max_count = 1, .option = 0 };
    g_autotests.done = CreateSema(&sema);
    if (g_autotests.done < 0) {
        snprintf(g_autotests.detail, sizeof(g_autotests.detail),
                 "the kernel made no semaphore for the program's end (%d)", (int)g_autotests.done);
        return nullptr;
    }
    ee_thread_t thread = {
        .func = (void *)Thread,
        .stack = g_autotests.stack,
        .stack_size = (int)sizeof(g_autotests.stack),
        .initial_priority = AT_PRIORITY,
    };
    const s32 id = CreateThread(&thread);
    if (id < 0) {
        DeleteSema(g_autotests.done);
        snprintf(g_autotests.detail, sizeof(g_autotests.detail),
                 "the kernel made no thread at priority 0x%x with a %u-byte stack (%d)", AT_PRIORITY,
                 AT_STACK, (int)id);
        return nullptr;
    }
    StartThread(id, nullptr);
    WaitSema(g_autotests.done);
    // The program's thread may not have returned yet, when this one's priority is higher
    TerminateThread(id);
    DeleteThread(id);
    DeleteSema(g_autotests.done);
    if (g_autotests.overflow) {
        snprintf(g_autotests.detail, sizeof(g_autotests.detail),
                 "the program printed more than the %u bytes kept of its output", AT_CAPTURE - 1u);
        return nullptr;
    }
    return g_autotests.capture;
}

void AtRun(const AtProgram *programs, size_t count) {
    for (size_t i = 0u; i < count; ++i) {
        const AtProgram *const program = &programs[i];
        if (!ReportStart(SUITE, program->name)) {
            continue;
        }
        const char *const got = Caught(program->main);
        const char *const console = got ? Console(program->console) : nullptr;
        const bool same = console && AutotestsSame(got, console, program->floats, g_autotests.detail,
                                                   sizeof(g_autotests.detail));
        if (!same && console && g_autotests.derived_count > 0u) {
            const size_t used = strlen(g_autotests.detail);
            snprintf(g_autotests.detail + used, sizeof(g_autotests.detail) - used,
                     " (\"%s%s\" derived from this build: the console's value is its build's layout)",
                     g_autotests.derived[0].prefix, g_autotests.derived[0].value);
        }
        ReportCaseFrom(SUITE, program->name, CHECK_EXACT, REPORT_FROM_CONSOLE, same,
                       same ? nullptr : g_autotests.detail);
    }
}
