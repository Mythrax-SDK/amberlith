// SPDX-FileCopyrightText: Copyright (c) 2020 Jakub Czekanski
// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: MIT

// ps1-tests' dma/otc-test (main.cpp, otc.cpp) in this program's C: DMA channel 6, which writes an
// ordering table, each word the address of the one below it and the last 0xffffff.

#include <stdlib.h>

#include "hw.h"
#include "ps1tests.h"

static void waitForDma(int channel) {
    for (uint32_t looks = 0u; looks < PT_WAIT; ++looks) {
        const uint32_t control = read32(PT_DMA_CHCR(channel));
        if ((control & PT_CHCR_MANUAL) == 0u || (control & PT_CHCR_ENABLED) == 0u) {
            return;
        }
    }
}

static void setupDmaOtc(uint32_t address, uint16_t wordCount, uint32_t control) {
    waitForDma(PT_DMA_OTC);
    write32(PT_DMA_BASE(PT_DMA_OTC), address & 0xFFFFFFu);
    write32(PT_DMA_BLOCK(PT_DMA_OTC), wordCount);
    write32(PT_DMA_CHCR(PT_DMA_OTC), control);
}

// Check DMA6 OTC with standard parameters
// DMA should create a reverse linked list where nth item points to n-1 item
// and item 0 is terminated with 0xffffff
static void testOtcStandard(void) {
    volatile uint32_t buf[4] = { 0x11111111, 0x22222222, 0x33333333, 0x44444444 };

    setupDmaOtc((uint32_t)&buf[3], 4, PT_CHCR_OTC);

    TEST_MULTIPLE_BEGIN();
    assertEquals(buf[3], ((uint32_t)&buf[2]) & 0xffffff);
    assertEquals(buf[2], ((uint32_t)&buf[1]) & 0xffffff);
    assertEquals(buf[1], ((uint32_t)&buf[0]) & 0xffffff);
    assertEquals(buf[0], 0xffffff);
    TEST_MULTIPLE_END();
}

// Check if DMA transfer doesn't start with StartTrigger bit (28) cleared
static void testOtcWontStartOnAutomaticMode(void) {
    volatile uint32_t buf = 0x11111111;

    setupDmaOtc((uint32_t)&buf, 1, PT_CHCR_OTC & ~PT_CHCR_MANUAL);

    assertEquals(buf, 0x11111111);
}

// Check if DMA transfer doesn't start with enabled bit (24) cleared
static void testOtcWontStartWithoutStartFlag(void) {
    volatile uint32_t buf = 0x11111111;

    setupDmaOtc((uint32_t)&buf, 1, PT_CHCR_OTC & ~PT_CHCR_ENABLED);

    assertEquals(buf, 0x11111111);
}

// The table of four every test below fills and checks, with the control word that differs
static void Table(const char *function, uint32_t control, bool wait) {
    volatile uint32_t buf[4] = { 0x11111111, 0x22222222, 0x33333333, 0x44444444 };

    setupDmaOtc((uint32_t)&buf[3], 4, control);
    if (wait) {
        waitForDma(PT_DMA_OTC);
    }

    TEST_MULTIPLE_BEGIN();
    assertEquals(buf[3], ((uint32_t)&buf[2]) & 0xffffff);
    assertEquals(buf[2], ((uint32_t)&buf[1]) & 0xffffff);
    assertEquals(buf[1], ((uint32_t)&buf[0]) & 0xffffff);
    assertEquals(buf[0], 0xffffff);
    PtMultipleEnd(function);
}

// Check if memoryAddressStep == Forward bit is ignored
static void testOtcForward(void) {
    Table(__func__, PT_CHCR_OTC & ~PT_CHCR_BACKWARD, false);
}

// Check if reverse direction (From RAM) is ignored
static void testOtcFromRam(void) {
    Table(__func__, PT_CHCR_OTC | PT_CHCR_FROM_RAM, false);
}

// Check if using SyncMode syncBlockToDmaRequests is allowed
static void testOtcSyncModeBlocks(void) {
    Table(__func__, PT_CHCR_OTC | PT_CHCR_SYNC(1), true);
}

// Check if using SyncMode Linked List is allowed
static void testOtcSyncModeLinkedList(void) {
    Table(__func__, PT_CHCR_OTC | PT_CHCR_SYNC(2), true);
}

// Check if using SyncMode Reserved is allowed
static void testOtcSyncModeReserved(void) {
    Table(__func__, PT_CHCR_OTC | PT_CHCR_SYNC(3), false);
}

// Note: bit 24 Enabled (Start/Busy in Nocash docs) is cleared here
// to prevent DMA from running
static void testOtcWhichBitsAreHardwiredToZero(void) {
    const uint32_t control = 0b01110000'01110111'00000111'00000011;

    write32(PT_DMA_CHCR(PT_DMA_OTC), control);

    assertEquals(read32(PT_DMA_CHCR(PT_DMA_OTC)), 0b01010000'00000000'00000000'00000010);
}

static void testOtcWhichBitsAreHardwiredToOne(void) {
    const uint32_t control = 0b00000000'00000000'00000000'00000000;

    write32(PT_DMA_CHCR(PT_DMA_OTC), control);

    assertEquals(read32(PT_DMA_CHCR(PT_DMA_OTC)), 0b00000000'00000000'00000000'00000010);
}

// Check if reading from unused bits returns 0
// Note: Bit1 Memory Address Step is hardwired for Backwards operation
static void testOtcUnusedControlBitsAreAlwaysZero(void) {
    const uint32_t control = 0b10001110'10001000'11111000'11111100;

    write32(PT_DMA_CHCR(PT_DMA_OTC), control);

    assertEquals(read32(PT_DMA_CHCR(PT_DMA_OTC)), 0b00000000'00000000'00000000'00000010);
}

// Check Control register contents right after running DMA
static void testOtcControlBitsAfterTransfer(void) {
    const uint32_t SIZE = 32u * 1024u;
    uint32_t *buf = malloc(sizeof(uint32_t) * SIZE);
    if (buf == nullptr) {
        PtPrintf("fail - %s: no %lu bytes for the table\n", __func__, (unsigned long)(sizeof(uint32_t) * SIZE));
        return;
    }

    setupDmaOtc((uint32_t)&buf[SIZE - 1u], (uint16_t)SIZE, PT_CHCR_OTC);

    assertEquals(read32(PT_DMA_CHCR(PT_DMA_OTC)), 0b00000000'00000000'00000000'00000010);

    free(buf);
}

static void testOtcStandardWithMasterDisabled(void) {
    volatile uint32_t buf[4] = { 0x11111111, 0x22222222, 0x33333333, 0x44444444 };

    dmaMasterEnable(PT_DMA_OTC, false);

    setupDmaOtc((uint32_t)&buf[3], 4, PT_CHCR_OTC);

    TEST_MULTIPLE_BEGIN();
    assertEquals(buf[3], 0x44444444);
    assertEquals(buf[2], 0x33333333);
    assertEquals(buf[1], 0x22222222);
    assertEquals(buf[0], 0x11111111);
    TEST_MULTIPLE_END();

    dmaMasterEnable(PT_DMA_OTC, true);
}

// The suite's runTests, without testOtcBigTransfer and testOtcControlBitsAfterTransferWithChopping:
// its main.cpp calls them second and second to last, and the console's psx.log, saved in the commit
// that added both (ff1144c), has no line for either, pass or fail. With no answer from a console
// they are not run (docs/Autotests.md, "The port").
static void runTests(void) {
    testOtcStandard();
    testOtcWontStartOnAutomaticMode();
    testOtcWontStartWithoutStartFlag();
    testOtcForward();
    testOtcFromRam();
    testOtcSyncModeBlocks();
    testOtcSyncModeLinkedList();
    testOtcSyncModeReserved();
    testOtcWhichBitsAreHardwiredToZero();
    testOtcWhichBitsAreHardwiredToOne();
    testOtcUnusedControlBitsAreAlwaysZero();
    testOtcControlBitsAfterTransfer();
    testOtcStandardWithMasterDisabled();

    PtPrintf("Done.\n");
}

void PtDmaOtcTest(void) {
    // The suite's main starts with initVideo and clearScreen, for its picture alone, and prints an
    // empty line first, which the saved psx.log does not start with
    PtPrintf("dma/otc-test (DMA Channel 6)\n");

    const uint32_t dpcr = read32(PT_DMA_DPCR);
    PtEnterCriticalSection();

    dmaMasterEnable(PT_DMA_MDEC_IN, false);
    dmaMasterEnable(PT_DMA_MDEC_OUT, false);
    dmaMasterEnable(PT_DMA_GPU, false);
    dmaMasterEnable(PT_DMA_CDROM, false);
    dmaMasterEnable(PT_DMA_SPU, false);
    dmaMasterEnable(PT_DMA_PIO, false);
    dmaMasterEnable(PT_DMA_OTC, true);
    runTests();

    PtExitCriticalSection();
    // DPCR as it was, for the suites after this one
    write32(PT_DMA_DPCR, dpcr);
}
