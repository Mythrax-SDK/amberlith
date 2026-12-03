// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "screens.h"

/// The PS3's display and pad for the screens every frontend shares (source/screens.c): the RSX
/// scanning out a 1280 by 720 frame composed by the processor, centred on the mode the console's
/// video output is in, the first pad as the console's (Cross A, Circle B, Square X, Triangle Y,
/// Start plus, Select minus, L1 and R1 L and R, L2 and R2 ZL and ZR), and the keeper's thread
/// beside the run's on the PPU's other hardware thread. The display comes up the first time a
/// screen asks for it and stays up until Ps3ScreenDown.
const ScreenBackend *Ps3Screen(void);

/// Why the display did not come up, a sentence for the report; "" when it did or was not asked.
const char *Ps3ScreenWhy(void);

/// Takes the display down once the last screen is done, the console's own picture back. Safe when
/// it never came up.
void Ps3ScreenDown(void);
