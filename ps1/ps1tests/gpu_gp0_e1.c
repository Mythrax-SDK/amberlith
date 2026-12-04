// SPDX-FileCopyrightText: Copyright (c) 2020 Jakub Czekanski
// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: MIT

// ps1-tests' gpu/gp0-e1 (main.cpp) in this program's C: whether GP0(E1h), GPUSTAT and a textured
// polygon's texture page are one register.

#include "hw.h"
#include "ps1tests.h"

static const uint32_t E1_MASK = 0b10000111'11111111;

// The SDK's POLY_FT4 as the suite fills it: grey, CLUT 0, the texture's corners 0 and 255, a square
// of 32 from the top left, and @p texpage as its texture page
static void drawTexturedPolygon(uint16_t texpage) {
    const uint32_t words[9] = {
        0x2C808080u,
        0u | (0u << 16),
        0u | (0u << 8) | (0u << 16),
        0u | (32u << 16),
        255u | (0u << 8) | ((uint32_t)texpage << 16),
        32u | (0u << 16),
        0u | (255u << 8),
        32u | (32u << 16),
        255u | (255u << 8),
    };
    PtGpuSend(words, 9u);
}

// Allow setting E1.11 bit
static void allowTextureDisable(bool allow) {
    writeGP1(0x09, allow);
}

// Check if writing zeroes to GP0_E1 == what GPSTAT read
static void testWriteZerosToE1(void) {
    allowTextureDisable(false); // Disable E1.11 bit
    writeGP0(0xe1, 0x000);

    assertEquals((ReadGPUstat() & E1_MASK), 0b00000000'00000000);
}

// Check if writing ones to GP0_E1 == what GPSTAT read (no "Texture Disable")
static void testWriteOnesToE1(void) {
    allowTextureDisable(false);
    writeGP0(0xe1, 0xfff);

    assertEquals((ReadGPUstat() & E1_MASK), 0b00000111'11111111);
}

// Check if writing ones to GP0_E1 == what GPSTAT read (with "Texture Disable")
static void testWriteOnesToE1WithTextureDisable(void) {
    allowTextureDisable(true);
    writeGP0(0xe1, 0xfff);

    assertEquals((ReadGPUstat() & E1_MASK), 0b10000111'11111111);
}

// Check which bits in GP0_E1 are changed by Textured Polygon draw commands
//        vv - These two bits can be set via GP0_E1, but not via draw command
// 0b10000111'11111111
static void testTexturedPolygons(void) {
    allowTextureDisable(false);
    writeGP0(0xe1, 0x000);
    drawTexturedPolygon(0xffff);

    assertEquals((ReadGPUstat() & E1_MASK), 0b0000001'11111111);
}

// Check which bits in GP0_E1 are changed by Textured Polygon draw commands (Texture Disable allowed)
static void testTexturedPolygonsTextureDisable(void) {
    allowTextureDisable(true);
    writeGP0(0xe1, 0x000);
    drawTexturedPolygon(0xffff);

    assertEquals((ReadGPUstat() & E1_MASK), 0b10000001'11111111);
}

// Check if drawing textured polygons doesn't change other bits in E1 register
static void testTexturedPolygonsDoesNotChangeOtherBits(void) {
    allowTextureDisable(true);
    writeGP0(0xe1, 0xfff);
    drawTexturedPolygon(0x0000);

    assertEquals((ReadGPUstat() & E1_MASK), 0b00000110'00000000);
}

// Check if write to "Texture disabled" bit in e1 is ignored when "Allow Texture Disable" is unset
static void testTextureDisableBitIsIgnoredWhenNotAllowed(void) {
    allowTextureDisable(false);
    writeGP0(0xe1, 1 << 11); // Write Texture disabled bit

    assertEquals(ReadGPUstat() & 0b10000000'00000000, 0 << 15);
}

// Check if write to "Texture disabled" bit in e1 is allowed when "Allow Texture Disable" is set
static void testTextureDisableBitIsWrittenWhenAllowed(void) {
    allowTextureDisable(true);
    writeGP0(0xe1, 1 << 11);

    assertEquals(ReadGPUstat() & 0b10000000'00000000, 1 << 15);
}

// Check if "Texture disabled" bit is preserved when disabling "Allow Texture Disable"
// Conclusion - "Allow Texture Disable" Bit only prevents write to this bit, read is unaffected
static void testUnsetAllowTextureDisablePreservesBit(void) {
    allowTextureDisable(true);
    writeGP0(0xe1, 1 << 11);
    allowTextureDisable(false);

    assertEquals(ReadGPUstat() & 0b10000000'00000000, 1 << 15);
}

// Check if "Texture disabled" bit is cleared after write if "Allow Texture Disable" is unset
// Note - you cannot preserve this bit in e1 after write
static void testUnsetAllowTextureDisableClearsBitAfterWrite(void) {
    allowTextureDisable(true);
    writeGP0(0xe1, 1 << 11);
    allowTextureDisable(false);
    writeGP0(0xe1, 0); // Clear Texture disabled bit

    assertEquals(ReadGPUstat() & 0b10000000'00000000, 0);
}

static void runTests(void) {
    testWriteZerosToE1();
    testWriteOnesToE1();
    testWriteOnesToE1WithTextureDisable();
    testTexturedPolygons();
    testTexturedPolygonsTextureDisable();
    testTexturedPolygonsDoesNotChangeOtherBits();
    testTextureDisableBitIsIgnoredWhenNotAllowed();
    testTextureDisableBitIsWrittenWhenAllowed();
    testUnsetAllowTextureDisablePreservesBit();
    testUnsetAllowTextureDisableClearsBitAfterWrite();

    PtPrintf("Done.\n");
}

void PtGpuGp0E1(void) {
    initVideo(320, 240);
    // The suite's main prints an empty line first, which the saved psx.log does not start with
    PtPrintf("gpu/gp0-e1\n");

    clearScreen();
    writeGP0(1, 0); // Wait for gpu to complete all commands

    runTests();
}
