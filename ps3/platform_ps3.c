// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

// The PS3's side of platform.h (docs/Frontends.md): its log is lv2's TTY, which a debugging
// console's tools and an emulator print; sockets are the network module's, brought up by PSL1GHT's
// netInitialize; no drawing surface, since its steps run no draw suite.

#include <net/net.h>
#include <net/netctl.h>
#include <stdio.h>
#include <string.h>
#include <sys/tty.h>
#include <sysmodule/sysmodule.h>

#include "platform.h"

static struct {
    char error[160];
} g_platform_ps3;

void PlatformLog(const char *line, size_t length) {
    // Channel 0, the one lv2's TTY tools show first. A retail console without a debugger drops
    // it, which is why every line also goes to the report file.
    u32 written = 0;
    sysTtyWrite(0, line, (u32)length, &written);
    sysTtyWrite(0, "\n", 1u, &written);
}

bool PlatformLogIsStandardOutput(void) {
    return false;
}

const char *PlatformError(void) {
    return g_platform_ps3.error;
}

bool PlatformSocketsOpen(void) {
    // The network module, loaded, and its stack brought up on 128 KiB of the program's heap
    const s32 opened = netInitialize();
    if (opened != 0) {
        snprintf(g_platform_ps3.error, sizeof(g_platform_ps3.error),
                 "netInitialize returned 0x%08lx: the network module cannot be brought up from "
                 "this program",
                 (unsigned long)(u32)opened);
        return false;
    }
    return true;
}

void PlatformSocketsClose(void) {
    netDeinitialize();
}

size_t PlatformNetworkOff(char *out, size_t out_size) {
    if (out == nullptr || out_size == 0u) {
        return 0;
    }
    out[0] = '\0';
    if (sysModuleLoad(SYSMODULE_NETCTL) != 0) {
        return 0;
    }
    // A state netctl never gives, so a call that answers without writing one says nothing
    s32 state = -1;
    const s32 started = netCtlInit();
    const s32 asked = started == 0 ? netCtlGetState(&state) : started;
    if (started == 0) {
        netCtlTerm();
    }
    sysModuleUnload(SYSMODULE_NETCTL);
    if (asked == 0 && state == NET_CTL_STATE_Disconnected) {
        snprintf(out, out_size, "netctl says no network is connected (state 0)");
    } else if (asked != 0) {
        snprintf(out, out_size, "netctl has no network state (0x%08lx)", (unsigned long)(u32)asked);
    }
    return strlen(out);
}

const PlatformClocks *PlatformClocksOf(void) {
    // No time sources listed yet: no step of the PS3's runs the clocks family
    return nullptr;
}
