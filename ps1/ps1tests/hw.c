// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "hw.h"

#include "ps1tests.h"

uint32_t read32(uint32_t addr) {
    return *(const volatile uint32_t *)addr;
}

uint16_t read16(uint32_t addr) {
    return *(const volatile uint16_t *)addr;
}

uint8_t read8(uint32_t addr) {
    return *(const volatile uint8_t *)addr;
}

void write32(uint32_t addr, uint32_t val) {
    *(volatile uint32_t *)addr = val;
}

void write16(uint32_t addr, uint16_t val) {
    *(volatile uint16_t *)addr = val;
}

void write8(uint32_t addr, uint8_t val) {
    *(volatile uint8_t *)addr = val;
}

void dmaMasterEnable(int channel, bool enabled) {
    uint32_t control = read32(PT_DMA_DPCR);
    const uint32_t mask = 8u << ((uint32_t)channel * 4u);
    if (enabled) {
        control |= mask;
    } else {
        control &= ~mask;
    }
    write32(PT_DMA_DPCR, control);
}

uint32_t ReadGPUstat(void) {
    return read32(PT_GP1);
}

void writeGP1(uint8_t cmd, uint32_t data) {
    write32(PT_GP1, ((uint32_t)cmd << 24) | (data & 0xFFFFFFu));
}

// GPUSTAT's bit 26, ready to receive a command word; the word is sent after the limit too, and the
// program's own check then says what the GPU did with it
static void WaitForCommand(void) {
    for (uint32_t looks = 0u; looks < PT_WAIT && (ReadGPUstat() & (1u << 26)) == 0u; ++looks) {
    }
}

void PtGpuSend(const uint32_t *words, uint32_t count) {
    WaitForCommand();
    for (uint32_t i = 0u; i < count; ++i) {
        write32(PT_GP0, words[i]);
    }
}

void writeGP0(uint8_t cmd, uint32_t value) {
    const uint32_t word = ((uint32_t)cmd << 24) | (value & 0xFFFFFFu);
    PtGpuSend(&word, 1u);
}

void initVideo(int width, int height) {
    // GP1(08h)'s horizontal resolutions: 256, 320, 512, 640, and 368 by its bit 6
    const uint32_t mode = width == 256 ? 0u : width == 320 ? 1u : width == 512 ? 2u : width == 640 ? 3u : 0x40u;
    writeGP1(0x00u, 0u);
    writeGP1(0x08u, mode | (height == 480 ? 0x24u : 0u));
    writeGP1(0x05u, 0u);
    writeGP1(0x06u, 0x260u | (0xC60u << 12));
    writeGP1(0x07u, 0x010u | (0x100u << 10));
    // The drawing area the whole VRAM, no offset, and drawing to the displayed lines when interlaced
    writeGP0(0xE1u, height == 480 ? 0x400u : 0u);
    writeGP0(0xE3u, 0u);
    writeGP0(0xE4u, 1023u | (511u << 10));
    writeGP0(0xE5u, 0u);
    writeGP1(0x03u, 0u);
}

// The suite's fillRect, black: GP0(02h), which neither the drawing area nor the mask setting holds
static void FillBlack(uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
    const uint32_t words[3] = { 0x02000000u, x | (y << 16), w | (h << 16) };
    PtGpuSend(words, 3u);
}

void clearScreen(void) {
    FillBlack(0u, 0u, 512u, 256u);
    FillBlack(512u, 0u, 512u, 256u);
    FillBlack(0u, 256u, 512u, 256u);
    FillBlack(512u, 256u, 0x3F1u, 256u);
}

void setMaskBitSetting(bool set_bit, bool check_bit) {
    writeGP0(0xE6u, (set_bit ? 1u : 0u) | (check_bit ? 2u : 0u));
}

void vramPut(int x, int y, uint16_t pixel) {
    const uint32_t words[4] = { 0xA0000000u, (uint32_t)x | ((uint32_t)y << 16), 1u | (1u << 16), pixel };
    PtGpuSend(words, 4u);
}

uint32_t vramGet(int x, int y) {
    const uint32_t words[3] = { 0xC0000000u, (uint32_t)x | ((uint32_t)y << 16), 1u | (1u << 16) };
    PtGpuSend(words, 3u);
    // DMA direction: VRAM to CPU
    writeGP1(0x04u, 3u);
    // GPUSTAT's bit 27, ready to send VRAM to the CPU
    for (uint32_t looks = 0u; looks < PT_WAIT && (ReadGPUstat() & (1u << 27)) == 0u; ++looks) {
    }
    return read32(PT_GP0);
}

// The SPU's control and status (1f801daah, 1f801daeh) and its data transfer control (1f801dach)
#define SPU_CONTROL 0x1F801DAAu
#define SPU_TRANSFER_CONTROL 0x1F801DACu
#define SPU_STATUS 0x1F801DAEu

// SPUSTAT's low six bits are SPUCNT's, after a while
static void SpuControl(uint16_t control) {
    write16(SPU_CONTROL, control);
    for (uint32_t looks = 0u; looks < PT_WAIT && ((read16(SPU_STATUS) ^ control) & 0x3Fu) != 0u; ++looks) {
    }
}

void PtSpuInit(void) {
    SpuControl(0u);
    write16(SPU_TRANSFER_CONTROL, 0x0004u);
    write32(PT_DMA_DPCR, read32(PT_DMA_DPCR) | 0x000B0000u);
    SpuControl(0xC001u);
}

// Root counter 2 (psx-spx, "Timers"): its count at 1f801120h and its mode at 1f801124h
#define TIMER2_COUNT 0x1F801120u
#define TIMER2_MODE 0x1F801124u

uint32_t measure(void (*func)(void)) {
    PtEnterCriticalSection();
    // The clock source, the mode's bits 8 and 9: 2 is an eighth of the CPU clock
    const uint16_t previous = read16(TIMER2_MODE);
    write16(TIMER2_MODE, 2u << 8);

    // A read of the mode clears its bit 12, the count reached ffffh
    read16(TIMER2_MODE);
    write16(TIMER2_COUNT, 0u);

    func();

    uint32_t value = read16(TIMER2_COUNT);
    if ((read16(TIMER2_MODE) & (1u << 12)) != 0u) {
        value += 0xFFFFu;
    }

    write16(TIMER2_MODE, previous);
    PtExitCriticalSection();

    return value * 8u;
}
