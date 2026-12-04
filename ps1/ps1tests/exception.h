// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <stdint.h>

// The suite's common/exception.hpp for the ported programs that ask which instructions raise an
// exception, written over the processor as psx-spx has it ("COP0 - Exception Handling"): the
// vector at 0x80000080 jumps to this program's handler (cop0.S) between PtExceptionHook and
// PtExceptionUnhook, where the suite hooks the BIOS's A(40h) and reads its thread's block. The
// handler leaves interrupts and system calls to the BIOS, by the jump its vector held.

/// An exception's code in CAUSE, as common/cop0.hpp's cop0::CAUSE::Exception names them
enum {
    PT_EXCEPTION_BUS_ERROR_INSTRUCTION = 6,
    PT_EXCEPTION_COPROCESSOR_UNUSABLE = 11,
};

/// The vector to this program's handler, the BIOS's four words kept; interrupts are off meanwhile
/// and the instruction cache is emptied after
void PtExceptionHook(void);
/// The BIOS's four words back in the vector
void PtExceptionUnhook(void);
/// The suite's wasExceptionThrown: whether the handler took an exception since the last call
bool wasExceptionThrown(void);
/// The suite's getExceptionType: the code of the last exception the handler took
uint32_t getExceptionType(void);

// cop0.S
uint32_t PtCop0Status(void);
void PtSetCop0Status(uint32_t status);
/// The BIOS's FlushCache, A(44h)
void FlushCache(void);
/// A call of the code at @p address
void PtCall(uint32_t address);
void PtExceptionEntry(void);
