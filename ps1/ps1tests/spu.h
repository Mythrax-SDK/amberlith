// SPDX-FileCopyrightText: Copyright (c) 2020 Jakub Czekanski
// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: MIT

#pragma once

#include <stddef.h>
#include <stdint.h>

// The SPU namespace ps1-tests' dma/dpcr and spu/memory-transfer each carry in their main.cpp, once
// here in this program's C: the sound RAM's transfers, by hand through the FIFO and by DMA channel
// 4. Its waits are the suite's own, each of a set number of looks.

#define SPU_TRANSFER_ADDRESS 0x1F801DA6u
#define SPU_FIFO 0x1F801DA8u
#define SPUCNT 0x1F801DAAu
#define SPUSTAT 0x1F801DAEu
#define SPUDTC 0x1F801DACu

typedef enum { SPU_STOP = 0, SPU_MANUAL_WRITE, SPU_DMA_WRITE, SPU_DMA_READ } SpuTransferMode;
/// common/dma.hpp's CHCR::SyncMode, the two the programs use
typedef enum { SPU_START_IMMEDIATELY = 0, SPU_SYNC_BLOCK_TO_DMA_REQUESTS = 1 } SpuSyncMode;

bool SpuSetTransferMode(SpuTransferMode mode);
void SpuSetDTC(uint8_t dtc);
void SpuSetStartAddress(uint32_t addr);
bool SpuWaitForDMAready(void);
void SpuSetupDMARead(uint32_t address, uint32_t dst, size_t size, uint32_t BS, SpuSyncMode syncMode);
void SpuSetupDMAWrite(uint32_t address, uint32_t src, size_t size, uint32_t BS, SpuSyncMode syncMode);
void SpuStartDMARead(SpuSyncMode syncMode);
void SpuStartDMAWrite(SpuSyncMode syncMode);
bool SpuWaitDmaTransferDone(void);

/// What a program's run changes outside the sound RAM, for PtSpuRestore: the SPU's control, its
/// transfer address and control, its bus's timing, DPCR and DMA channel 4's registers
typedef struct {
    uint32_t delay;
    uint32_t dpcr;
    uint32_t base;
    uint32_t block;
    uint32_t control;
    uint16_t spucnt;
    uint16_t address;
    uint16_t dtc;
} PtSpuState;

PtSpuState PtSpuSave(void);
/// The SDK's start as the two programs have it before their tests: what ResetGraph leaves in DPCR,
/// then SpuInit (hw.h) and the suite's DMA::masterEnable for channel 4
void PtSpuStart(void);
void PtSpuRestore(const PtSpuState *state);
