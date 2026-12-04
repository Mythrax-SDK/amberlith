// SPDX-FileCopyrightText: Copyright (c) 2020 Jakub Czekanski
// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: MIT

// ps1-tests' cpu/cop (main.cpp) in this program's C: which coprocessors' instructions raise an
// exception with the coprocessor's bit in SR clear and with it set. The instructions themselves
// are cpu_cop_code.S's.

#include "exception.h"
#include "hw.h"
#include "ps1tests.h"

// cpu_cop_code.S
uint32_t cop0_valid(void);
void cop0_invalid(void);
void swc0(uint32_t address);
void cop1_valid(void);
uint32_t cop2_valid(void);
void cop2_invalid(void);
void swc2(uint32_t address);
void cop3_valid(void);
void swc3(uint32_t address);

// The address the suite's swc0, swc2 and swc3 store to: its `val`, which is 0
#define STORE_AT 0u

// The suite's setCop<cop, enabled>: SR's bit 28 + cop
static void setCop(uint32_t cop, bool enabled) {
    PtEnterCriticalSection();

    uint32_t status = PtCop0Status();
    const uint32_t bit = 1u << (28u + cop);
    status = enabled ? (status | bit) : (status & ~bit);

    PtSetCop0Status(status);

    PtExitCriticalSection();
}

static void enableCop(uint32_t cop) {
    setCop(cop, true);
}

static void disableCop(uint32_t cop) {
    setCop(cop, false);
}

// COP0
static void testCop0Disabled(void) {
    disableCop(0); // cop0Enable toggles Kernel/User availability, cannot be disabled

    cop0_valid();
    assertFalse(wasExceptionThrown());
}

static void testCop0Enabled(void) {
    enableCop(0);

    cop0_valid();
    assertFalse(wasExceptionThrown());
}

static void testCop0InvalidOpcode(void) {
    enableCop(0);

    cop0_invalid();
    assertFalse(wasExceptionThrown()); // ????
}

static void testSwc0Disabled(void) {
    disableCop(0);

    swc0(STORE_AT);
    assertTrue(wasExceptionThrown());
}

static void testSwc0Enabled(void) {
    enableCop(0);

    swc0(STORE_AT);
    assertFalse(wasExceptionThrown());
}

// COP1
static void testCop1Disabled(void) {
    disableCop(1);

    cop1_valid();
    assertTrue(wasExceptionThrown());
}

static void testCop1Enabled(void) {
    enableCop(1);

    cop1_valid();
    assertFalse(wasExceptionThrown());
}

// COP2
static void testCop2Disabled(void) {
    disableCop(2);

    cop2_valid();
    assertTrue(wasExceptionThrown());
}

static void testCop2Enabled(void) {
    enableCop(2);

    cop2_valid();
    assertFalse(wasExceptionThrown());
}

static void testCop2InvalidOpcode(void) {
    enableCop(2);

    cop2_invalid();
    assertFalse(wasExceptionThrown()); // ?? It should throw?
}

static void testSwc2Disabled(void) {
    disableCop(2);

    swc2(STORE_AT);
    assertTrue(wasExceptionThrown());
}

static void testSwc2Enabled(void) {
    enableCop(2);

    swc2(STORE_AT);
    assertFalse(wasExceptionThrown());
}

// COP3
static void testCop3Disabled(void) {
    disableCop(3);

    cop3_valid();
    assertTrue(wasExceptionThrown());
}

static void testCop3Enabled(void) {
    enableCop(3);

    cop3_valid();
    assertFalse(wasExceptionThrown());
}

static void testSwc3Disabled(void) {
    disableCop(3);

    swc3(STORE_AT);
    assertTrue(wasExceptionThrown());
}

static void testSwc3Enabled(void) {
    enableCop(3);

    swc3(STORE_AT);
    assertFalse(wasExceptionThrown());
}

static void testDisabledCoprocessorThrowsCoprocessorUnusable(void) {
    disableCop(3);

    cop3_valid();
    assertEquals(getExceptionType(), PT_EXCEPTION_COPROCESSOR_UNUSABLE);
}

static void runTests(void) {
    testCop0Disabled();
    testCop0Enabled();
    testCop0InvalidOpcode();
    testSwc0Disabled();
    testSwc0Enabled();

    testCop1Disabled();
    testCop1Enabled();

    testCop2Disabled();
    testCop2Enabled();
    testCop2InvalidOpcode();
    testSwc2Disabled();
    testSwc2Enabled();

    testCop3Disabled();
    testCop3Enabled();
    testSwc3Disabled();
    testSwc3Enabled();

    testDisabledCoprocessorThrowsCoprocessorUnusable();

    PtPrintf("Done.\n");
}

void PtCpuCop(void) {
    // The suite's main starts with initVideo and clearScreen, for its picture alone, and prints an
    // empty line first, which the saved psx.log does not start with
    PtPrintf("cpu/cop\n");

    // What the program changes and this puts back: SR's coprocessor bits, and the word at address
    // 0, which the stores write when their coprocessor is on (read here through KSEG0)
    const uint32_t status = PtCop0Status();
    const uint32_t word = read32(0x80000000u);
    PtExceptionHook();

    wasExceptionThrown(); // Just to clear the flag
    runTests();

    PtExceptionUnhook();
    write32(0x80000000u, word);
    PtSetCop0Status(status);
}
