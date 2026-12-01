// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/// The game family's levels in a game's process, @p levels the mode file's `level=` words, bit n
/// for level n: the game level through the game's NVN, as the plain program's wimsy step runs it
/// through deko3d, the same cases, judge and times (wimsyrun.h); every other level's first case
/// skipped as unavailable, since it draws through deko3d alone; then, when any was named, that the
/// demos' music made nothing while they ran.
void RunWimsyNvn(uint32_t levels);

#ifdef __cplusplus
}
#endif
