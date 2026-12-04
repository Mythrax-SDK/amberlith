// SPDX-FileCopyrightText: Copyright (c) 2020 Jakub Czekanski
// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: MIT

// ps1-tests' dma/dpcr (main.cpp) in this program's C: whether DMA channel 4 reads the sound RAM
// with its enable bit in DPCR set and with it clear, at two priorities.

#include <string.h>

#include "hw.h"
#include "ps1tests.h"
#include "spu.h"

alignas(4) static const char TEST_STRING[] = "Hello there   :)";

static struct {
    // testSPUDMARead's buf: here and not on its stack, since a transfer DPCR held back goes on
    // when the test puts DPCR back, and may end after the test returned
    alignas(4) volatile char buf[32];
} g_dma_dpcr;

static void writeToSPURAM(void) {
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

static void testSPUDMARead(bool dpcr_enable, unsigned priority) {
    PtPrintf("Testing DMA read with master enable = %s, priority = %u\n", dpcr_enable ? "true" : "false", priority);

    const uint32_t old_dpcr = read32(PT_DMA_DPCR);
    const uint32_t test_dpcr =
        (old_dpcr & ~(uint32_t)0xF0000) | ((dpcr_enable ? 1u : 0u) << 19) | ((uint32_t)priority << 16);
    PtPrintf("  DPCR was 0x%08lX, setting to 0x%08lX\n", (unsigned long)old_dpcr, (unsigned long)test_dpcr);
    write32(PT_DMA_DPCR, test_dpcr);

    volatile char *const buf = g_dma_dpcr.buf;
    for (int i = 0; i < 32; i++) {
        buf[i] = (char)0xcc;
    }

    SpuSetupDMARead(0x1000, (uint32_t)(uintptr_t)buf, strlen(TEST_STRING), 1, SPU_SYNC_BLOCK_TO_DMA_REQUESTS);
    SpuStartDMARead(SPU_SYNC_BLOCK_TO_DMA_REQUESTS);
    if (!SpuWaitDmaTransferDone()) {
        PtPrintf("  ... transfer timed out\n");
        write32(PT_DMA_DPCR, old_dpcr);
        return;
    }

    PtPrintf("  ... transfer complete\n");
    write32(PT_DMA_DPCR, old_dpcr);

    TEST_MULTIPLE_BEGIN();
    for (size_t i = 0; i < strlen(TEST_STRING); i++) {
        assertEquals(buf[i], TEST_STRING[i]);
    }
    TEST_MULTIPLE_END();
}

static void runTests(void) {
    writeToSPURAM();
    testSPUDMARead(true, 5);
    testSPUDMARead(false, 5);
    testSPUDMARead(false, 0);

    PtPrintf("Done.\n");
}

void PtDmaDpcr(void) {
    // The suite's main starts with initVideo, clearScreen and GP0(01h), for its picture alone, and
    // prints an empty line first, which the saved psx.log does not start with
    PtPrintf("dma/dpcr\n");
    PtPrintf("Tests DMA transfer behaviour with various DPCR values.\n\n");

    const PtSpuState state = PtSpuSave();
    // DPCR as the SDK's start leaves it, 0x3b3b3b33, which the console's log prints
    PtSpuStart();

    PtEnterCriticalSection();
    runTests();
    PtExitCriticalSection();
    // The saved psx.log ends with an empty line, which the suite's source does not print
    PtPrintf("\n");

    PtSpuRestore(&state);
}
