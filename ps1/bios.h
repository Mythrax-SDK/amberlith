// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

// The BIOS calls the PS1's frontend makes (ps1/start.S).

#pragma once

/// A(3Ch) putchar: @p character to the BIOS's TTY.
void Ps1BiosPutchar(int character);

/// A(06h) exit: the program ends with @p code.
[[noreturn]] void Ps1BiosExit(int code);
