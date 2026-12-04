// SPDX-FileCopyrightText: Copyright (c) 2020 Jakub Czekanski
// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: MIT

#include "spu.h"

#include "hw.h"
#include "ps1tests.h"

// The SPU's bus timing (psx-spx, "Memory Control": SPU_DELAY)
#define SPU_DELAY 0x1F801014u

bool SpuSetTransferMode(SpuTransferMode mode) {
    uint16_t cnt = read16(SPUCNT);
    cnt &= (uint16_t)~(0b11u << 4); // Clear transfer mode bits
    cnt |= (uint16_t)((uint16_t)mode << 4);
    write16(SPUCNT, cnt);

    // Wait for changes to be applied (SPUCNT bits 0..5 should be applied in SPUSTAT 0..5 after a while)
    for (int i = 0; i < 100; i++) {
        uint16_t stat = read16(SPUSTAT);

        if ((stat & 0x3f) == (cnt & 0x3f)) {
            return true;
        }
    }
    return false;
}

// Data Transfer Control - how data from FIFO is written to SPU RAM
// dtc = 2 - normal write
void SpuSetDTC(uint8_t dtc) {
    write16(SPUDTC, (uint16_t)((dtc & 0b111u) << 1));
}

// Address is divided by 8 internally
void SpuSetStartAddress(uint32_t addr) {
    if (addr > 512u * 1024u) {
        PtPrintf("\n[SPU] setStartAddress called with addr > SPU_RAM_SIZE\n");
    }
    write16(SPU_TRANSFER_ADDRESS, (uint16_t)(addr / 8u));
}

bool SpuWaitForDMAready(void) {
    for (int i = 0; i < 100; i++) {
        if ((read16(SPUSTAT) & (1 << 10)) == 0) {
            return true;
        }
    }
    PtPrintf("\n[SPU] SPUSTAT bit10 (DMA busy flag) is stuck high, fix your emulator\n");
    return false;
}

// common/dma.hpp's MADDR and BCR::mode0 or BCR::mode1 for channel 4
static void SetupChannel(uint32_t memory, size_t size, uint32_t BS, SpuSyncMode syncMode) {
    write32(PT_DMA_BASE(PT_DMA_SPU), memory & 0xFFFFFFu);
    if (syncMode == SPU_START_IMMEDIATELY) {
        const uint32_t WC = (uint32_t)size / 4u;
        write32(PT_DMA_BLOCK(PT_DMA_SPU), WC & 0xFFFFu);
    } else if (syncMode == SPU_SYNC_BLOCK_TO_DMA_REQUESTS) {
        const uint32_t BC = (uint32_t)size / (4u * BS);
        write32(PT_DMA_BLOCK(PT_DMA_SPU), (BS & 0xFFFFu) | ((BC & 0xFFFFu) << 16));
    }
}

void SpuSetupDMARead(uint32_t address, uint32_t dst, size_t size, uint32_t BS, SpuSyncMode syncMode) {
    write32(SPU_DELAY, 0x220931E1);
    SpuSetDTC(2);
    SpuSetTransferMode(SPU_STOP);
    SpuSetStartAddress(address);
    SpuSetTransferMode(SPU_DMA_READ);
    SpuWaitForDMAready();

    SetupChannel(dst, size, BS, syncMode);
}

void SpuSetupDMAWrite(uint32_t address, uint32_t src, size_t size, uint32_t BS, SpuSyncMode syncMode) {
    SpuSetDTC(2);
    SpuSetTransferMode(SPU_STOP);
    SpuSetStartAddress(address);
    SpuSetTransferMode(SPU_DMA_WRITE);
    SpuWaitForDMAready();

    SetupChannel(src, size, BS, syncMode);
}

// common/dma.hpp's CHCR::SPUread: to RAM, forward, started by the SPU's requests
void SpuStartDMARead(SpuSyncMode syncMode) {
    write32(PT_DMA_CHCR(PT_DMA_SPU), PT_CHCR_SYNC(syncMode) | PT_CHCR_ENABLED);
}

// common/dma.hpp's CHCR::SPUwrite: the same from RAM
void SpuStartDMAWrite(SpuSyncMode syncMode) {
    write32(PT_DMA_CHCR(PT_DMA_SPU), PT_CHCR_FROM_RAM | PT_CHCR_SYNC(syncMode) | PT_CHCR_ENABLED);
}

bool SpuWaitDmaTransferDone(void) {
    for (int i = 0; i < 10000; i++) {
        if ((read32(PT_DMA_CHCR(PT_DMA_SPU)) & PT_CHCR_ENABLED) == 0u) {
            return true;
        }
    }

    return false;
}

PtSpuState PtSpuSave(void) {
    return (PtSpuState){
        .delay = read32(SPU_DELAY),
        .dpcr = read32(PT_DMA_DPCR),
        .base = read32(PT_DMA_BASE(PT_DMA_SPU)),
        .block = read32(PT_DMA_BLOCK(PT_DMA_SPU)),
        .control = read32(PT_DMA_CHCR(PT_DMA_SPU)),
        .spucnt = read16(SPUCNT),
        .address = read16(SPU_TRANSFER_ADDRESS),
        .dtc = read16(SPUDTC),
    };
}

void PtSpuStart(void) {
    write32(PT_DMA_DPCR, PT_DPCR_RESETGRAPH);
    PtSpuInit();
    dmaMasterEnable(PT_DMA_SPU, true);
}

// The SPU's control as @p cnt, and its low six bits in SPUSTAT, which follow them after a while
static void SetControl(uint16_t cnt) {
    write16(SPUCNT, cnt);
    for (uint32_t looks = 0u; looks < PT_WAIT && ((read16(SPUSTAT) ^ cnt) & 0x3Fu) != 0u; ++looks) {
    }
}

void PtSpuRestore(const PtSpuState *state) {
    // A transfer the program left waiting is stopped before DPCR could let it go on
    write32(PT_DMA_CHCR(PT_DMA_SPU), 0u);
    SetControl(0u);
    write32(PT_DMA_DPCR, state->dpcr);
    write32(PT_DMA_BASE(PT_DMA_SPU), state->base);
    write32(PT_DMA_BLOCK(PT_DMA_SPU), state->block);
    write32(PT_DMA_CHCR(PT_DMA_SPU), state->control & ~(PT_CHCR_ENABLED | PT_CHCR_MANUAL));
    write32(SPU_DELAY, state->delay);
    write16(SPUDTC, state->dtc);
    write16(SPU_TRANSFER_ADDRESS, state->address);
    SetControl(state->spucnt);
}
