// SPDX-FileCopyrightText: Copyright (c) 2020 Jakub Czekanski
// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: MIT

// ps1-tests' spu/memory-transfer (main.cpp) in this program's C: the sound RAM written by hand
// and by DMA channel 4 and read back by it, the time a transfer of 1024 bytes takes, and the
// control bits SPUSTAT copies.

#include <string.h>

#include "hw.h"
#include "ps1tests.h"
#include "spu.h"

alignas(4) static const char TEST_STRING[] = "Hello there   :)";

static struct {
    // The suite's loopCount, which its timed loop leaves for the test
    int loopCount;
    // The tests' buffers, which the suite keeps on the stack and the heap: here, word-aligned as
    // DMA takes its address
    alignas(4) volatile char buf[32];
    alignas(4) uint8_t timed[1024];
} g_spu_memory_transfer;

static void ControlBits(uint16_t bits) {
    uint16_t cnt = bits;
    write16(SPUCNT, cnt);

    for (int i = 0; i < 100; i++) {
        uint16_t stat = read16(SPUSTAT);

        if ((stat & 0x3f) == (cnt & 0x3f)) {
            break;
        }
    }
    assertEquals(read16(SPUSTAT) & 0x3f, cnt & 0x3f);
}

// Note: If this test is run in the first place than all read tests fail ?
static void testControlBitsAreCopiedToStatusRegister(void) {
    TEST_MULTIPLE_BEGIN();
    ControlBits(0x3f);
    ControlBits(0x00);
    ControlBits(0x15);
    ControlBits(0x2a);
    TEST_MULTIPLE_END();
}

static void Dtc(uint16_t bits) {
    write16(SPUDTC, bits);
    assertEquals(read16(SPUDTC), bits);
}

static void testDtcRegister(void) {
    TEST_MULTIPLE_BEGIN();
    Dtc(0x0000);
    Dtc(0xffff);
    Dtc(0x0000);
    Dtc(0x5555);
    Dtc(0x0000);
    Dtc(0xaaaa);
    TEST_MULTIPLE_END();
}

static void testManualWriteToSpuRam(void) {
    SpuSetDTC(2);
    SpuSetTransferMode(SPU_STOP);
    SpuSetStartAddress(0x1000);

    for (size_t i = 0; i < strlen(TEST_STRING); i += 2) {
        write16(SPU_FIFO, (uint16_t)((unsigned char)TEST_STRING[i] | (unsigned char)TEST_STRING[i + 1] << 8));
    }

    SpuSetTransferMode(SPU_MANUAL_WRITE);

    for (int i = 0; i < 100; i++) {
        if ((read16(SPUSTAT) & (1 << 10)) == 0) {
            break;
        }
    }

    assertEquals(read16(SPUSTAT) & (1 << 10), 0);
}

// The suite's buf, every byte 0xcc
static volatile char *Buffer(void) {
    volatile char *const buf = g_spu_memory_transfer.buf;
    for (int i = 0; i < 32; i++) {
        buf[i] = (char)0xcc;
    }
    return buf;
}

// Note: Must be run after ManualWrite test, so that data is already in SPU RAM
static void testDMAReadFromSpuRam(void) {
    volatile char *const buf = Buffer();

    SpuSetupDMARead(0x1000, (uint32_t)(uintptr_t)buf, strlen(TEST_STRING), 1, SPU_SYNC_BLOCK_TO_DMA_REQUESTS);
    SpuStartDMARead(SPU_SYNC_BLOCK_TO_DMA_REQUESTS);
    SpuWaitDmaTransferDone();

    TEST_MULTIPLE_BEGIN();
    for (size_t i = 0; i < strlen(TEST_STRING); i++) {
        assertEquals(buf[i], TEST_STRING[i]);
    }
    TEST_MULTIPLE_END();
}

static void testDMAWriteToSpuRam(void) {
    SpuSetupDMAWrite(0x2000, (uint32_t)(uintptr_t)TEST_STRING, strlen(TEST_STRING), 1,
                     SPU_SYNC_BLOCK_TO_DMA_REQUESTS);
    SpuStartDMAWrite(SPU_SYNC_BLOCK_TO_DMA_REQUESTS);
    SpuWaitDmaTransferDone();

    // Assuming DMAread was already tested

    volatile char *const buf = Buffer();

    SpuSetupDMARead(0x2000, (uint32_t)(uintptr_t)buf, strlen(TEST_STRING), 1, SPU_SYNC_BLOCK_TO_DMA_REQUESTS);
    SpuStartDMARead(SPU_SYNC_BLOCK_TO_DMA_REQUESTS);
    SpuWaitDmaTransferDone();

    TEST_MULTIPLE_BEGIN();
    for (size_t i = 0; i < strlen(TEST_STRING); i++) {
        assertEquals(buf[i], TEST_STRING[i]);
    }
    TEST_MULTIPLE_END();
}

// The suite's dmaSpuControl->enabled
static uint32_t Enabled(void) {
    return (read32(PT_DMA_CHCR(PT_DMA_SPU)) & PT_CHCR_ENABLED) != 0u ? 1u : 0u;
}

// The loop the two timing tests measure
static void Loop(void) {
    for (; g_spu_memory_transfer.loopCount < 10000; g_spu_memory_transfer.loopCount++) {
        if (Enabled() == 0u) {
            break;
        }
    }
}

// The suite's assertEqualsWithComment under the name of the test that calls Timing
#define assertTimed(given, expected, comment)                                                      \
    PtAssertEquals(function, __LINE__, #given, #expected, (uint32_t)(given), (uint32_t)(expected), \
                   " - (" #comment ")")

// What the two timing tests check once their transfer of @p size bytes started
static void Timing(const char *function, size_t size) {
    g_spu_memory_transfer.loopCount = 0;
    uint32_t measuredCycles = measure(Loop);

    TEST_MULTIPLE_BEGIN();

    assertTimed(Enabled(), 0,
                "DMA transfer was not completed, make sure you're setting bit24 (Transfer completed) in DMAn_CHCR "
                "register");

    bool transferFinishedImmediately = g_spu_memory_transfer.loopCount == 0;
    assertTimed(transferFinishedImmediately, false,
                "DMA in mode 1 should allow for code execution between block transfers");

    // TODO: The transfer speed does not match those mentioned in NoCash docs (4cycles/word)
    assertTimed((float)measuredCycles > (float)(size * 16u) * 0.1f, true, "DMA transfer was too fast");
    assertTimed((float)measuredCycles < (float)(size * 16u) * 1.1f, true, "DMA transfer was too slow");

    PtMultipleEnd(function);
}

static void testDMAWriteTiming(void) {
    const size_t writeSize = 1024;
    SpuSetupDMAWrite(0x1000, (uint32_t)(uintptr_t)g_spu_memory_transfer.timed, writeSize, 0x10,
                     SPU_SYNC_BLOCK_TO_DMA_REQUESTS);

    SpuStartDMAWrite(SPU_SYNC_BLOCK_TO_DMA_REQUESTS);

    Timing(__func__, writeSize);
}

// Note: Timing tests are almost identical, they could be refactored into single one
static void testDMAReadTiming(void) {
    const size_t readSize = 1024;
    SpuSetupDMARead(0x1000, (uint32_t)(uintptr_t)g_spu_memory_transfer.timed, readSize, 0x10,
                    SPU_SYNC_BLOCK_TO_DMA_REQUESTS);

    SpuStartDMARead(SPU_SYNC_BLOCK_TO_DMA_REQUESTS);

    Timing(__func__, readSize);
}

// The suite's runTests, without testDMAWriteToRamSyncMode0 and testDMAReadToRamSyncMode0: its
// main.cpp calls them before the last test, and the console's psx.log, saved with the program's
// first version (0b83b35), before the commit that added both (850acdc), has no line for either.
// With no answer from a console they are not run (docs/Autotests.md, "The port").
static void runTests(void) {
    testDtcRegister();
    testManualWriteToSpuRam();
    testDMAReadFromSpuRam();
    testDMAWriteToSpuRam();
    testDMAWriteTiming();
    testDMAReadTiming();
    testControlBitsAreCopiedToStatusRegister();

    // TODO: Different DTC transfer behaviour

    PtPrintf("Done.\n");
}

void PtSpuMemoryTransfer(void) {
    // The suite's main starts with initVideo, clearScreen and GP0(01h), for its picture alone, and
    // prints an empty line first, which the saved psx.log does not start with
    PtPrintf("spu/memory-transfer\n");
    PtPrintf("Test SPU memory access using DMA and regular IO.\n\n");

    const PtSpuState state = PtSpuSave();
    PtSpuStart();

    PtEnterCriticalSection();
    runTests();
    PtExitCriticalSection();

    PtSpuRestore(&state);
}
