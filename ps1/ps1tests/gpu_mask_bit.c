// SPDX-FileCopyrightText: Copyright (c) 2020 Jakub Czekanski
// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: MIT

// ps1-tests' gpu/mask-bit (main.cpp) in this program's C: the mask bit, a pixel's bit 15, which
// GP0(E6h) sets on each pixel written and holds a pixel that has it against the writes after.

#include "hw.h"
#include "ps1tests.h"

// Check if read pixel == written pixel
static void testWriteAndRead(void) {
    int x = 32;
    int y = 32;

    setMaskBitSetting(false, false);

    vramPut(x, y, 0x1234);

    assertEquals(vramGet(x, y), 0x1234);
}

// Check if GP0(0xE6) bit0 (Set mask while drawing) works
static void testSetBit(void) {
    int x = 33;
    int y = 32;

    setMaskBitSetting(true, false);
    vramPut(x, y, 0);

    assertEquals(vramGet(x, y), 0x8000);
}

// Check if GP0(0xE6) bit1 (Check mask before draw) works
static void testCheckMaskBit(void) {
    int x = 34;
    int y = 32;

    // Disable mask bit set
    setMaskBitSetting(false, false);
    vramPut(x, y, 0x8000); // Write mask bit

    // Enable check mask bit
    setMaskBitSetting(false, true);
    vramPut(x, y, 0x1234);

    assertEquals(vramGet(x, y), 0x8000);
}

// Check mask bit (written manually) can be overwritten
static void testCheckIsMaskBitStickyManually(void) {
    int x = 35;
    int y = 32;

    setMaskBitSetting(false, false);
    vramPut(x, y, 0x8123); // Write mask bit manually
    vramPut(x, y, 0x0456); // Try clearing it

    assertEquals(vramGet(x, y), 0x0456);
}

// Check mask bit (written automatically) can be overwritten
static void testCheckIsMaskBitStickySetBit(void) {
    int x = 36;
    int y = 32;

    setMaskBitSetting(true, false);
    vramPut(x, y, 0x0000); // Write mask bit using HW

    setMaskBitSetting(false, false);
    vramPut(x, y, 0x0456); // Try clearing it

    assertEquals(vramGet(x, y), 0x0456);
}

static void runTests(void) {
    testWriteAndRead();
    testSetBit();
    testCheckMaskBit();
    testCheckIsMaskBitStickyManually();
    testCheckIsMaskBitStickySetBit();

    PtPrintf("Done.\n");
}

void PtGpuMaskBit(void) {
    initVideo(320, 240);
    // The suite's main prints an empty line first, which the saved psx.log does not start with
    PtPrintf("gpu/mask-bit\n");

    setMaskBitSetting(false, false);
    clearScreen();

    runTests();
}
