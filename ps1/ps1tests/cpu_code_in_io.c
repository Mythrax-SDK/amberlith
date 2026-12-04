// SPDX-FileCopyrightText: Copyright (c) 2020 Jakub Czekanski
// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: MIT

// ps1-tests' cpu/code-in-io (main.cpp, code.s) in this program's C: a function of two words
// copied to the RAM, the scratchpad and the I/O ports and called there, and whether the fetch
// raises a bus error.

#include "exception.h"
#include "hw.h"
#include "ps1tests.h"

// cpu_code_in_io_code.S
extern const uint32_t testCode[2];

static struct {
    // Where testCodeInRam puts the code
    uint32_t ram[2];
    // Whether the call into the scratchpad raised an exception, as the console's did
    bool raised;
} g_cpu_code_in_io;

static void memcpy32(uint32_t dst, const uint32_t *src, size_t words) {
    for (size_t i = 0u; i < words; i++) {
        write32(dst + 4u * (uint32_t)i, src[i]);
    }
}

static uint32_t copyCodeTo(uint32_t addr) {
    PtEnterCriticalSection();

    memcpy32(addr, testCode, 2);

    FlushCache();
    PtExitCriticalSection();

    return addr;
}

// The suite copies to 0x00040000, which is inside this program (it starts at 0x80010000 and is
// longer than the suite's): here two words of the program's own data, by their address in KUSEG
// as the suite's is
static void testCodeInRam(void) {
    uint32_t tested = copyCodeTo((uint32_t)(uintptr_t)g_cpu_code_in_io.ram & 0x001FFFFFu);
    PtCall(tested);

    assertFalse(wasExceptionThrown());
}

// The call of the code at @p tested, which every machine can make after the console's answer for
// the scratchpad, an exception. On a machine that gave another, whose program has failed by then,
// it is made only where the two words read back as they were written: a processor that fetches
// what an I/O port reads runs it, and nothing says where to. Such a test fails here and returns.
static bool Call(const char *function, uint32_t tested) {
    if (!g_cpu_code_in_io.raised && (read32(tested) != testCode[0] || read32(tested + 4u) != testCode[1])) {
        PtPrintf("fail - %s: not called, since 0x%08lx reads back as other words than the code's and the "
                 "scratchpad's call raised no exception\n",
                 function, (unsigned long)tested);
        return false;
    }
    PtCall(tested);
    return true;
}

static void testCodeInScratchpad(void) {
    uint32_t tested = copyCodeTo(0x1F800000);
    PtCall(tested);

    g_cpu_code_in_io.raised = wasExceptionThrown();
    TEST_MULTIPLE_BEGIN();
    assertTrue(g_cpu_code_in_io.raised);
    assertEquals(getExceptionType(), PT_EXCEPTION_BUS_ERROR_INSTRUCTION);
    TEST_MULTIPLE_END();
}

static void testCodeInMDEC(void) {
    uint32_t tested = copyCodeTo(0x1F801820);
    if (!Call(__func__, tested)) {
        return;
    }

    TEST_MULTIPLE_BEGIN();
    assertTrue(wasExceptionThrown());
    assertEquals(getExceptionType(), PT_EXCEPTION_BUS_ERROR_INSTRUCTION);
    TEST_MULTIPLE_END();
}

static void testCodeInInterrupts(void) {
    PtEnterCriticalSection();
    uint32_t imask = read32(0x1F801074);

    uint32_t tested = copyCodeTo(0x1F801070);
    if (!Call(__func__, tested)) {
        write32(0x1F801074, imask);
        PtExitCriticalSection();
        return;
    }

    TEST_MULTIPLE_BEGIN();
    assertTrue(wasExceptionThrown());
    assertEquals(getExceptionType(), PT_EXCEPTION_BUS_ERROR_INSTRUCTION);
    TEST_MULTIPLE_END();

    write32(0x1F801074, imask);
    PtExitCriticalSection();
}

static void testCodeInSPU(void) {
    uint32_t tested = copyCodeTo(0x1F801C00);
    if (!Call(__func__, tested)) {
        return;
    }

    assertFalse(wasExceptionThrown());
}

static void testCodeInDMA0(void) {
    uint32_t tested = copyCodeTo(0x1F801084);
    if (!Call(__func__, tested)) {
        return;
    }

    assertFalse(wasExceptionThrown());
}

static void testCodeInDMAControl(void) {
    uint32_t tested = copyCodeTo(0x1F8010F0);
    if (!Call(__func__, tested)) {
        return;
    }

    assertFalse(wasExceptionThrown());
}

static void runTests(void) {
    testCodeInRam();
    testCodeInScratchpad();
    testCodeInMDEC();
    testCodeInInterrupts();
    testCodeInSPU();
    testCodeInDMA0();
    testCodeInDMAControl();

    PtPrintf("Done.\n");
}

void PtCpuCodeInIo(void) {
    // The suite's main starts with initVideo and clearScreen, for its picture alone, and prints an
    // empty line first, which the saved psx.log does not start with
    PtPrintf("cpu/code-in-io\n");
    PtPrintf("Test code execution from Scratchpad and various IO ports\n");

    // What the two words overwrite and this puts back: the scratchpad's first two, voice 0's
    // volumes, sample rate and start address, DMA channel 0's block and channel control, DPCR and
    // DICR. The interrupts the word written to I_STAT acknowledged are gone, as on the suite's run.
    const uint32_t scratchpad[2] = { read32(0x1F800000u), read32(0x1F800004u) };
    uint16_t voice[4];
    for (uint32_t i = 0u; i < 4u; ++i) {
        voice[i] = read16(0x1F801C00u + 2u * i);
    }
    const uint32_t block = read32(PT_DMA_BLOCK(PT_DMA_MDEC_IN));
    const uint32_t control = read32(PT_DMA_CHCR(PT_DMA_MDEC_IN));
    const uint32_t dpcr = read32(PT_DMA_DPCR);
    const uint32_t dicr = read32(PT_DMA_DICR);
    PtExceptionHook();

    wasExceptionThrown(); // Clear flag
    runTests();

    PtExceptionUnhook();
    // The channel's control without its start bits; DICR without its flags, which a 1 would clear
    write32(PT_DMA_CHCR(PT_DMA_MDEC_IN), control & ~(PT_CHCR_ENABLED | PT_CHCR_MANUAL));
    write32(PT_DMA_BLOCK(PT_DMA_MDEC_IN), block);
    write32(PT_DMA_DPCR, dpcr);
    write32(PT_DMA_DICR, dicr & 0x00FFFFFFu);
    for (uint32_t i = 0u; i < 4u; ++i) {
        write16(0x1F801C00u + 2u * i, voice[i]);
    }
    // The MDEC took the first word as a command (MDEC(0), no function): its reset, control's bit 31
    write32(0x1F801824u, 0x80000000u);
    write32(0x1F800000u, scratchpad[0]);
    write32(0x1F800004u, scratchpad[1]);
}
