// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <stdint.h>

// What the ported programs of ps1-tests take from the suite's common folder and from its SDK,
// written here over the registers as psx-spx maps them: this program has no SDK (docs/PS1.md).
// Every wait has a limit, PT_WAIT looks, so a machine that never answers fails its program's line
// and does not hang the run.

#define PT_WAIT 1000000u

// The suite's common/io.c, a compilation unit of its own so a call is a call
uint32_t read32(uint32_t addr);
uint16_t read16(uint32_t addr);
uint8_t read8(uint32_t addr);
void write32(uint32_t addr, uint32_t val);
void write16(uint32_t addr, uint16_t val);
void write8(uint32_t addr, uint8_t val);

/// The BIOS's EnterCriticalSection and ExitCriticalSection (SYS(01h), SYS(02h)): interrupts off
/// and on again
void PtEnterCriticalSection(void);
void PtExitCriticalSection(void);

// The DMA's registers (psx-spx, DMA Channels): a channel's base address, block control and channel
// control 16 bytes apart from 0x1f801080, then the control register, DPCR
enum { PT_DMA_MDEC_IN, PT_DMA_MDEC_OUT, PT_DMA_GPU, PT_DMA_CDROM, PT_DMA_SPU, PT_DMA_PIO, PT_DMA_OTC };
#define PT_DMA_BASE(channel) (0x1F801080u + 0x10u * (uint32_t)(channel))
#define PT_DMA_BLOCK(channel) (0x1F801084u + 0x10u * (uint32_t)(channel))
#define PT_DMA_CHCR(channel) (0x1F801088u + 0x10u * (uint32_t)(channel))
#define PT_DMA_DPCR 0x1F8010F0u
#define PT_DMA_DICR 0x1F8010F4u
/// What the SDK's ResetGraph writes to DPCR: every channel at priority 3, the GPU's and the
/// ordering table's enabled
#define PT_DPCR_RESETGRAPH 0x3B333B33u
// A channel control's fields, as common/dma.hpp's CHCR names them
#define PT_CHCR_FROM_RAM (1u << 0)
#define PT_CHCR_BACKWARD (1u << 1)
#define PT_CHCR_CHOPPING (1u << 8)
#define PT_CHCR_SYNC(mode) ((uint32_t)(mode) << 9)
#define PT_CHCR_DMA_WINDOW(size) ((uint32_t)(size) << 16)
#define PT_CHCR_CPU_WINDOW(size) ((uint32_t)(size) << 20)
#define PT_CHCR_ENABLED (1u << 24)
#define PT_CHCR_MANUAL (1u << 28)
/// common/dma.hpp's CHCR::OTC(): to RAM, backward, started by hand
#define PT_CHCR_OTC (PT_CHCR_BACKWARD | PT_CHCR_ENABLED | PT_CHCR_MANUAL)

/// The suite's dmaMasterEnable: @p channel's enable bit in DPCR
void dmaMasterEnable(int channel, bool enabled);

// The GPU (psx-spx, GPU I/O Ports): GP0 and GPUREAD at 0x1f801810, GP1 and GPUSTAT at 0x1f801814
#define PT_GP0 0x1F801810u
#define PT_GP1 0x1F801814u

/// The suite's initVideo, without the SDK's handlers: the GPU reset (GP1(00h)), the display
/// @p width by @p height at the top left of the VRAM, NTSC, and the drawing area the whole VRAM, as
/// common/gpu.cpp's setResolution leaves it
void initVideo(int width, int height);
/// The SDK's DrawPrim for a primitive of @p count words: each to GP0, once the GPU says it takes
/// a command
void PtGpuSend(const uint32_t *words, uint32_t count);
void clearScreen(void);
void setMaskBitSetting(bool set_bit, bool check_bit);
uint32_t ReadGPUstat(void);
void writeGP0(uint8_t cmd, uint32_t value);
void writeGP1(uint8_t cmd, uint32_t data);
void vramPut(int x, int y, uint16_t pixel);
uint32_t vramGet(int x, int y);

/// The SDK's SpuInit, what of it the ported programs' answers stand on (psx-spx, "SPU Control and
/// Status Register"): the SPU's control cleared, its transfer control 0004h, channel 4 enabled in
/// DPCR at priority 3, then the SPU on, unmuted, with the CD's audio (C001h)
void PtSpuInit(void);

/// The suite's measure (common/measure.hpp, with common/timer.h): how long @p func takes in CPU
/// cycles, by root counter 2 at an eighth of the CPU clock, in a critical section; the counter's
/// mode is put back after
uint32_t measure(void (*func)(void));
