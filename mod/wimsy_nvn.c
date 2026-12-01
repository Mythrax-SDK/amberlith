// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <switch.h>

#include <nvnlayer.h>

#include "check.h"
#include "demo.h"
#include "fractal_nvn.h"
#include "gameref.h"
#include "mode.h"
#include "mod_shaders.h"
#include "music.h"
#include "report.h"
#include "tests/tests.h"
#include "wimsy_nvn.h"
#include "wimsymesh.h"
#include "wimsyref.h"
#include "wimsyrun.h"

// The game family's game level through the game's NVN (wimsyref.h, WIMSY_LEVEL_GAME): the frame
// the plain program draws through deko3d (tests/t_wimsy.c), the same models, world, textures and
// uniform buffers at the same addresses for the run, recorded the same way, on a device of the
// game's driver, its programs the plain program's GLSL compiled for NVN's layout (uam --nvn,
// mod.mk), but for those that sample a texture, which read its handle from NVN's own table
// (source/shaders-nvn/*_handles.frag.glsl). Its cases, judge and times are the plain program's
// (wimsyrun.h), so a report of it reads beside one of the plain program's.
//
// A mod has one thread, so the frame's two parts follow each other: the main thread's part works
// the frame out and writes its uniform buffers, and the render thread's records it, hands it to
// the queue, waits for the graphics unit and presents it. The other levels draw with deko3d's
// calls alone and are listed as skipped.

static const char *const SUITE = "wimsy";

#define WINDOW_TEXTURES 2
#define POOL_PAGE 0x1000u
#define POOL_ALIGNMENT 0x10000u
// A frame's 3,525 draws, each a few binds, with room to spare: a game's driver aborts when a
// list runs past its memory with no callback to give it more.
#define COMMAND_BYTES (4u * 1024u * 1024u)
#define CONTROL_BYTES (256u * 1024u)
#define CODE_BYTES 0x10000u
// A level of a texture is staged a band of rows at a time, the floor's level nought in four.
#define STAGING_BYTES (4u * 1024u * 1024u)
// What the models read: a uniform buffer a model, each where the device lets one start.
#define INSTANCE_STRIDE 0x100u
#define MATERIALS WIMSY_MATERIALS_MOST
// The places a model's uniform buffer and the view take turns with, a frame's at the next.
#define PLACE_BYTES ((size_t)WIMSY_INSTANCES_MAX * INSTANCE_STRIDE)
#define ACQUIRE_WAIT_NANOSECONDS 10000000000ull

_Static_assert(sizeof(WimsyInstance) <= INSTANCE_STRIDE,
               "an instance fits a uniform buffer's step");

/// The model's vertex as the vertex buffer holds it, as the plain program's.
typedef struct {
    float position[3];
    float normal[3];
    uint8_t colour[4];
} ModelVertex;

typedef struct {
    _Alignas(8) NVNmemoryPool pool;
    void *storage;
    size_t size;
    size_t used;
    bool up;
} Pool;

enum {
    PROGRAM_LOOK, // the four materials, PROGRAM_LOOK + m
    PROGRAM_LIT = PROGRAM_LOOK + MATERIALS, // the same with no texture, `textures=off`
    PROGRAM_WORLD_TEXTURED = PROGRAM_LIT + MATERIALS,
    PROGRAM_WORLD_FLAT,
    PROGRAM_SHOW,
    PROGRAMS,
};

/// The textures, by their place in the texture pool after the driver's own: the floor's, the
/// lane's, each drawing's, and the target the frame is resolved into.
enum {
    TEXTURE_FLOOR,
    TEXTURE_LANE,
    TEXTURE_LOOK,
    TEXTURE_TARGET = TEXTURE_LOOK + WIMSY_MESH_VARIANTS,
    TEXTURES,
};

/// The samplers: a texel and no other, clamped; every level of detail, a level between two
/// weighed, repeated.
enum { SAMPLER_NEAREST, SAMPLER_WORLD, SAMPLERS };

static struct {
    NvnProcs nvn;
    bool device_up;
    bool queue_up;
    bool command_up;
    bool window_up;
    bool sync_up;
    bool pools_up;
    int textures_made;
    int samplers_made;
    int programs_made;
    bool colour_up;
    bool depth_up;
    int window_made;
    _Alignas(8) NVNdevice device;
    _Alignas(8) NVNqueue queue;
    _Alignas(8) NVNcommandBuffer command;
    _Alignas(8) NVNtexture textures[TEXTURES];
    _Alignas(8) NVNsampler samplers[SAMPLERS];
    _Alignas(8) NVNtexture colour;
    _Alignas(8) NVNtexture depth;
    _Alignas(8) NVNtexture window_textures[WINDOW_TEXTURES];
    _Alignas(8) NVNwindow window;
    _Alignas(8) NVNsync sync;
    _Alignas(8) NVNprogram programs[PROGRAMS];
    _Alignas(8) NVNtexturePool texture_pool;
    _Alignas(8) NVNsamplerPool sampler_pool;
    Pool command_pool;
    Pool code_pool;
    Pool data_pool;
    Pool image_pool;
    Pool descriptor_pool;
    void *control;
    void *sections[PROGRAMS][2];
    int texture_base;
    int sampler_base;
    NVNtextureHandle handles[TEXTURES];
    NVNtextureHandle world_handle[2];
    // The data pool's parts, the processor's address and the graphics unit's.
    uint8_t *data;
    NVNbufferAddress data_gpu;
    size_t instances_at;
    size_t view_at;
    size_t light_at;
    size_t vertices_at[WIMSY_MESH_VARIANTS];
    size_t indices_at;
    size_t world_at;
    size_t shown_at;
    size_t staging_at;
    size_t readback_at;
    uint32_t world_vertex_count;
    WimsyWorldDraw world_draws[WIMSY_WORLD_DRAWS_MAX];
    uint32_t world_draw_count;
    char failure[240];
} g_wimsy;

// What the frames left, as the plain program keeps it.
static uint32_t frame_us[MODE_FRAMES_MAX];
static uint32_t main_us[MODE_FRAMES_MAX];
static uint32_t render_us[MODE_FRAMES_MAX];
static uint32_t recording_us[MODE_FRAMES_MAX];
static GameFrameWork frame_work[MODE_FRAMES_MAX];
static uint32_t thread_us[MODE_FRAMES_MAX];
static uint32_t waited_us[MODE_FRAMES_MAX];
static uint32_t waited_counted_us[MODE_FRAMES_MAX];
static uint32_t scratch_us[3u * MODE_FRAMES_MAX];
static uint32_t thread_result;
static WimsyInstance instances[WIMSY_INSTANCES_MAX];

static void Fail(const char *what) {
    if (g_wimsy.failure[0] == '\0') {
        snprintf(g_wimsy.failure, sizeof(g_wimsy.failure), "%s", what);
    }
}

static size_t RoundUp(size_t value, size_t to) {
    return (value + to - 1u) / to * to;
}

static uint32_t Microseconds(uint64_t ticks) {
    const uint64_t us = armTicksToNs(ticks) / 1000u;
    return us > UINT32_MAX ? UINT32_MAX : (uint32_t)us;
}

/// The kernel's count of this thread's processor time, as the plain program asks it
/// (tests/t_game.c, GameThreadTicks); the first answer that was not a count is kept.
static uint64_t ThreadNow(void) {
    uint64_t ticks = 0;
    Result rc =
        svcGetInfo(&ticks, InfoType_ThreadTickCount, CUR_THREAD_HANDLE, TickCountInfo_Total);
    if (R_FAILED(rc)) {
        rc = svcGetInfo(&ticks, InfoType_ThreadTickCountDeprecated, CUR_THREAD_HANDLE,
                        TickCountInfo_Total);
    }
    if (R_FAILED(rc)) {
        if (thread_result == 0u) {
            thread_result = (uint32_t)rc;
        }
        return 0u;
    }
    return ticks;
}

static bool MakePool(Pool *pool, size_t size, int flags) {
    pool->size = RoundUp(size, POOL_PAGE);
    pool->storage = aligned_alloc(POOL_ALIGNMENT, RoundUp(pool->size, POOL_ALIGNMENT));
    if (pool->storage == NULL) {
        return false;
    }
    memset(pool->storage, 0, pool->size);
    _Alignas(8) NVNmemoryPoolBuilder builder;
    g_wimsy.nvn.nvnMemoryPoolBuilderSetDefaults(&builder);
    g_wimsy.nvn.nvnMemoryPoolBuilderSetDevice(&builder, &g_wimsy.device);
    g_wimsy.nvn.nvnMemoryPoolBuilderSetStorage(&builder, pool->storage, pool->size);
    g_wimsy.nvn.nvnMemoryPoolBuilderSetFlags(&builder, flags);
    pool->up = g_wimsy.nvn.nvnMemoryPoolInitialize(&pool->pool, &builder);
    pool->used = 0;
    return pool->up;
}

static void DropPool(Pool *pool) {
    if (pool->up) {
        g_wimsy.nvn.nvnMemoryPoolFinalize(&pool->pool);
        pool->up = false;
    }
    free(pool->storage);
    pool->storage = NULL;
}

/// @p bytes of @p pool on a boundary of @p alignment: their offset, or SIZE_MAX when it is full.
static size_t Carve(Pool *pool, size_t bytes, size_t alignment) {
    const size_t at = RoundUp(pool->used, alignment);
    if (at > pool->size || bytes > pool->size - at) {
        return SIZE_MAX;
    }
    pool->used = at + bytes;
    return at;
}

/// @p bytes of the data pool, their offset in @p at, or false with @p what in @p why.
static bool Data(size_t bytes, size_t *at, const char *what, char *why, size_t why_size) {
    *at = Carve(&g_wimsy.data_pool, bytes, 0x100u);
    if (*at == SIZE_MAX) {
        snprintf(why, why_size, "%s: %zu bytes, where the data pool's %zu have %zu used", what,
                 bytes, g_wimsy.data_pool.size, g_wimsy.data_pool.used);
        return false;
    }
    return true;
}

static NVNbufferAddress Gpu(size_t at) {
    return g_wimsy.data_gpu + at;
}

/// A builder of a texture of @p format, @p width by @p height, with @p levels and @p samples.
static void Builder(NVNtextureBuilder *builder, NVNtextureTarget target, NVNformat format,
                    int width, int height, int levels, int samples, int flags) {
    memset(builder, 0, sizeof(*builder));
    g_wimsy.nvn.nvnTextureBuilderSetDevice(builder, &g_wimsy.device);
    g_wimsy.nvn.nvnTextureBuilderSetDefaults(builder);
    g_wimsy.nvn.nvnTextureBuilderSetFlags(builder, flags);
    g_wimsy.nvn.nvnTextureBuilderSetTarget(builder, target);
    g_wimsy.nvn.nvnTextureBuilderSetFormat(builder, format);
    g_wimsy.nvn.nvnTextureBuilderSetSize2D(builder, width, height);
    g_wimsy.nvn.nvnTextureBuilderSetLevels(builder, levels);
    if (samples > 1) {
        g_wimsy.nvn.nvnTextureBuilderSetSamples(builder, samples);
    }
}

/// A texture of the image pool from @p builder, or false saying which.
static bool MakeTexture(NVNtexture *texture, NVNtextureBuilder *builder, const char *what,
                        char *why, size_t why_size) {
    const size_t size = g_wimsy.nvn.nvnTextureBuilderGetStorageSize(builder);
    const size_t alignment = g_wimsy.nvn.nvnTextureBuilderGetStorageAlignment(builder);
    const size_t at = size == 0u || alignment == 0u || alignment > POOL_ALIGNMENT
                          ? SIZE_MAX
                          : Carve(&g_wimsy.image_pool, size, alignment);
    if (at == SIZE_MAX) {
        snprintf(why, why_size, "%s: its storage is %zu bytes at an alignment of %zu, which the "
                 "image pool's %zu bytes, %zu used, cannot hold",
                 what, size, alignment, g_wimsy.image_pool.size, g_wimsy.image_pool.used);
        return false;
    }
    g_wimsy.nvn.nvnTextureBuilderSetStorage(builder, &g_wimsy.image_pool.pool, (ptrdiff_t)at);
    if (!g_wimsy.nvn.nvnTextureInitialize(texture, builder)) {
        snprintf(why, why_size, "%s: nvnTextureInitialize answered false", what);
        return false;
    }
    return true;
}

/// What a texture of the image pool needs of it, its alignment included.
static size_t Needs(NVNtextureTarget target, NVNformat format, int width, int height, int levels,
                    int samples, int flags) {
    _Alignas(8) NVNtextureBuilder builder;
    Builder(&builder, target, format, width, height, levels, samples, flags);
    return RoundUp(g_wimsy.nvn.nvnTextureBuilderGetStorageSize(&builder), POOL_ALIGNMENT);
}

/// One stage from @p module, a whole DKSH compiled for NVN's layout: its control section, kept
/// in @p section for as long as the program lives, and its code copied into the code pool.
static bool Stage(const void *module, size_t bytes, void **section, NVNshaderData *stage,
                  const char *what, char *why, size_t why_size) {
    uint8_t *const code_memory = (uint8_t *)g_wimsy.nvn.nvnMemoryPoolMap(&g_wimsy.code_pool.pool);
    *section = aligned_alloc(8u, RoundUp(NVN_LAYER_CONTROL_BYTES, 8u));
    NvnLayerShaderCode code;
    NvnLayerClearError();
    if (*section == NULL || code_memory == NULL ||
        !NvnLayerShaderControl(module, bytes, *section, &code)) {
        snprintf(why, why_size, "%s: %s", what,
                 NvnLayerError()[0] != '\0' ? NvnLayerError()
                                            : "no memory for its control section, or no code "
                                              "pool mapping");
        return false;
    }
    const size_t at = Carve(&g_wimsy.code_pool, code.code_bytes, 0x100u);
    if (at == SIZE_MAX) {
        snprintf(why, why_size, "%s: no 0x%x bytes left in the code pool", what,
                 (unsigned)code.code_bytes);
        return false;
    }
    memcpy(code_memory + at, code.code, code.code_bytes);
    stage->data = g_wimsy.nvn.nvnMemoryPoolGetBufferAddress(&g_wimsy.code_pool.pool) + at;
    stage->control = *section;
    return true;
}

/// Program @p index of a vertex and a fragment stage.
static bool Program(int index, const uint8_t *vertex, size_t vertex_bytes, const uint8_t *fragment,
                    size_t fragment_bytes, const char *what, char *why, size_t why_size) {
    NVNshaderData stages[2];
    if (!Stage(vertex, vertex_bytes, &g_wimsy.sections[index][0], &stages[0], what, why,
               why_size) ||
        !Stage(fragment, fragment_bytes, &g_wimsy.sections[index][1], &stages[1], what, why,
               why_size)) {
        return false;
    }
    if (!g_wimsy.nvn.nvnProgramInitialize(&g_wimsy.programs[index], &g_wimsy.device)) {
        snprintf(why, why_size, "%s: nvnProgramInitialize answered false", what);
        return false;
    }
    g_wimsy.programs_made = index + 1;
    if (!g_wimsy.nvn.nvnProgramSetShaders(&g_wimsy.programs[index], 2, stages)) {
        snprintf(why, why_size, "%s: nvnProgramSetShaders answered false", what);
        return false;
    }
    return true;
}

/// Begins a recording on the whole of the command buffer's memory again: a game's driver never
/// takes it back by itself, and each frame here waits for the graphics unit, so it is free.
static void ContinueRecording(void);

static void BeginRecording(void) {
    const NvnProcs *const n = &g_wimsy.nvn;
    n->nvnCommandBufferAddCommandMemory(&g_wimsy.command, &g_wimsy.command_pool.pool, 0,
                                        COMMAND_BYTES);
    n->nvnCommandBufferAddControlMemory(&g_wimsy.command, g_wimsy.control, CONTROL_BYTES);
    ContinueRecording();
}

/// Begins another recording of the same frame in what is left of the memory, which the lists the
/// frame handed over before it still hold until the graphics unit has run them.
static void ContinueRecording(void) {
    const NvnProcs *const n = &g_wimsy.nvn;
    n->nvnCommandBufferBeginRecording(&g_wimsy.command);
    n->nvnCommandBufferSetTexturePool(&g_wimsy.command, &g_wimsy.texture_pool);
    n->nvnCommandBufferSetSamplerPool(&g_wimsy.command, &g_wimsy.sampler_pool);
}

/// Ends the recording and hands it to the queue, flushed, with no wait. False when there was no
/// list.
static bool Hand(const char *what) {
    const NVNcommandHandle handle = g_wimsy.nvn.nvnCommandBufferEndRecording(&g_wimsy.command);
    if (handle == 0u) {
        char said[160];
        snprintf(said, sizeof(said), "%s: nvnCommandBufferEndRecording gave no list", what);
        Fail(said);
        return false;
    }
    g_wimsy.nvn.nvnQueueSubmitCommands(&g_wimsy.queue, 1, &handle);
    g_wimsy.nvn.nvnQueueFlush(&g_wimsy.queue);
    return true;
}

/// Ends the recording, submits it and waits for the graphics unit.
static void Submit(const char *what) {
    if (Hand(what)) {
        g_wimsy.nvn.nvnQueueFinish(&g_wimsy.queue);
    }
}

/// Fills every level of texture @p index with @p texture's texels, a band of rows at a time
/// through the staging.
static bool UploadLevels(int index, WimsyTexture texture, char *why, size_t why_size) {
    const NvnProcs *const n = &g_wimsy.nvn;
    uint8_t *const staging = g_wimsy.data + g_wimsy.staging_at;
    for (uint32_t level = 0; level < WimsyTextureLevels(texture); ++level) {
        const uint32_t side = WimsyTextureSide(texture) >> level;
        const uint32_t fits = STAGING_BYTES / (side * 4u);
        const uint32_t band = fits < side ? fits : side;
        for (uint32_t y0 = 0; y0 < side; y0 += band) {
            const uint32_t rows = side - y0 < band ? side - y0 : band;
            for (uint32_t y = 0; y < rows; ++y) {
                for (uint32_t x = 0; x < side; ++x) {
                    WimsyTexel(texture, level, x, y0 + y,
                               staging + ((size_t)y * side + x) * 4u);
                }
            }
            BeginRecording();
            // The staging was rewritten since the band before was copied out of it.
            n->nvnCommandBufferBarrier(&g_wimsy.command, NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
            _Alignas(8) NVNtextureView view;
            n->nvnTextureViewSetDefaults(&view);
            n->nvnTextureViewSetLevels(&view, (int)level, 1);
            const NVNcopyRegion region = { 0, (int)y0, 0, (int)side, (int)rows, 1 };
            n->nvnCommandBufferSetCopyRowStride(&g_wimsy.command, 0);
            n->nvnCommandBufferCopyBufferToTexture(&g_wimsy.command, Gpu(g_wimsy.staging_at),
                                                   &g_wimsy.textures[index], &view, &region,
                                                   NVN_COPY_FLAGS_NONE);
            Submit("a texture's upload");
            if (g_wimsy.failure[0] != '\0') {
                snprintf(why, why_size, "level %u of a texture: %s", (unsigned)level,
                         g_wimsy.failure);
                return false;
            }
        }
    }
    return true;
}

static bool DeviceUp(char *why, size_t why_size) {
    const NvnProcs *const n = &g_wimsy.nvn;
    char missing[64] = "";
    if (!NvnLoadProcs(&g_wimsy.nvn, missing, sizeof(missing))) {
        snprintf(why, why_size, "the game's driver gave no %s", missing);
        return false;
    }
    _Alignas(8) NVNdeviceBuilder device_builder;
    n->nvnDeviceBuilderSetDefaults(&device_builder);
    n->nvnDeviceBuilderSetFlags(&device_builder, 0);
    if (!(g_wimsy.device_up = n->nvnDeviceInitialize(&g_wimsy.device, &device_builder))) {
        snprintf(why, why_size, "nvnDeviceInitialize answered false");
        return false;
    }
    // The plain program's conventions, which the level's frames and its reference are drawn in:
    // the first row at the top, and depth from nought at the near distance.
    n->nvnDeviceSetWindowOriginMode(&g_wimsy.device, NVN_WINDOW_ORIGIN_MODE_UPPER_LEFT);
    n->nvnDeviceSetDepthMode(&g_wimsy.device, NVN_DEPTH_MODE_NEAR_IS_ZERO);
    _Alignas(8) NVNqueueBuilder queue_builder;
    n->nvnQueueBuilderSetDevice(&queue_builder, &g_wimsy.device);
    n->nvnQueueBuilderSetDefaults(&queue_builder);
    if (!(g_wimsy.queue_up = n->nvnQueueInitialize(&g_wimsy.queue, &queue_builder))) {
        snprintf(why, why_size, "nvnQueueInitialize answered false");
        return false;
    }
    int padding = 0, texture_size = 0, sampler_size = 0;
    n->nvnDeviceGetInteger(&g_wimsy.device, NVN_DEVICE_INFO_SHADER_CODE_MEMORY_POOL_PADDING_SIZE,
                           &padding);
    n->nvnDeviceGetInteger(&g_wimsy.device, NVN_DEVICE_INFO_RESERVED_TEXTURE_DESCRIPTORS,
                           &g_wimsy.texture_base);
    n->nvnDeviceGetInteger(&g_wimsy.device, NVN_DEVICE_INFO_RESERVED_SAMPLER_DESCRIPTORS,
                           &g_wimsy.sampler_base);
    n->nvnDeviceGetInteger(&g_wimsy.device, NVN_DEVICE_INFO_TEXTURE_DESCRIPTOR_SIZE, &texture_size);
    n->nvnDeviceGetInteger(&g_wimsy.device, NVN_DEVICE_INFO_SAMPLER_DESCRIPTOR_SIZE, &sampler_size);
    texture_size = texture_size > 0 ? texture_size : 32;
    sampler_size = sampler_size > 0 ? sampler_size : 32;
    const size_t texture_descriptors =
        RoundUp((size_t)(g_wimsy.texture_base + TEXTURES) * (size_t)texture_size, 0x100u);
    const size_t sampler_descriptors =
        (size_t)(g_wimsy.sampler_base + SAMPLERS) * (size_t)sampler_size;

    // The data: the uniform buffers kept for the run, the light, the models' vertices and
    // indices, the world's, the quad shown, the staging and a frame read back.
    const size_t data_bytes =
        WIMSY_RING_MOST * (PLACE_BYTES + 0x100u) + 2u * 0x100u +
        WIMSY_MESH_VARIANTS * RoundUp(WIMSY_MESH_VERTICES * sizeof(ModelVertex), 0x100u) +
        RoundUp(WIMSY_MESH_INDICES * sizeof(uint16_t), 0x100u) +
        RoundUp(WIMSY_WORLD_VERTICES_MAX * sizeof(WimsyWorldVertex), 0x100u) + 0x100u +
        STAGING_BYTES + WIMSY_IMAGE_BYTES + 0x1000u;
    // The images: both textures with their levels, the drawings', the target of four samples
    // and its depth, the resolved target, and the window's two.
    const NVNtextureTarget flat = NVN_TEXTURE_TARGET_2D, many = NVN_TEXTURE_TARGET_2D_MULTISAMPLE;
    const size_t image_bytes =
        Needs(flat, NVN_FORMAT_RGBA8, (int)WimsyTextureSide(WIMSY_TEXTURE_FLOOR),
              (int)WimsyTextureSide(WIMSY_TEXTURE_FLOOR),
              (int)WimsyTextureLevels(WIMSY_TEXTURE_FLOOR), 1, 0) +
        Needs(flat, NVN_FORMAT_RGBA8, (int)WimsyTextureSide(WIMSY_TEXTURE_LANE),
              (int)WimsyTextureSide(WIMSY_TEXTURE_LANE),
              (int)WimsyTextureLevels(WIMSY_TEXTURE_LANE), 1, 0) +
        WIMSY_MESH_VARIANTS *
            Needs(flat, NVN_FORMAT_RGBA8, WIMSY_LOOK_SIDE, WIMSY_LOOK_SIDE, 1, 1, 0) +
        Needs(many, NVN_FORMAT_RGBA8, WIMSY_WIDTH, WIMSY_HEIGHT, 1, 4, 0) +
        Needs(many, NVN_FORMAT_DEPTH24_STENCIL8, WIMSY_WIDTH, WIMSY_HEIGHT, 1, 4, 0) +
        Needs(flat, NVN_FORMAT_RGBA8, WIMSY_WIDTH, WIMSY_HEIGHT, 1, 1, 0) +
        WINDOW_TEXTURES * Needs(flat, NVN_FORMAT_RGBA8, WIMSY_WIDTH, WIMSY_HEIGHT, 1, 1,
                                NVN_TEXTURE_FLAGS_DISPLAY);
    const int cpu = NVN_MEMORY_POOL_FLAGS_CPU_UNCACHED | NVN_MEMORY_POOL_FLAGS_GPU_CACHED;
    if (!MakePool(&g_wimsy.command_pool, COMMAND_BYTES, cpu) ||
        !MakePool(&g_wimsy.code_pool, CODE_BYTES + (size_t)(padding > 0 ? padding : 0),
                  cpu | NVN_MEMORY_POOL_FLAGS_SHADER_CODE) ||
        !MakePool(&g_wimsy.data_pool, data_bytes, cpu) ||
        !MakePool(&g_wimsy.descriptor_pool, texture_descriptors + sampler_descriptors, cpu) ||
        !MakePool(&g_wimsy.image_pool, image_bytes,
                  NVN_MEMORY_POOL_FLAGS_CPU_NO_ACCESS | NVN_MEMORY_POOL_FLAGS_GPU_CACHED)) {
        snprintf(why, why_size,
                 "a memory pool: no memory, or nvnMemoryPoolInitialize answered false (the "
                 "data's %zu bytes, the images' %zu, code padding %d)",
                 data_bytes, image_bytes, padding);
        return false;
    }
    g_wimsy.pools_up = true;
    g_wimsy.data = (uint8_t *)g_wimsy.nvn.nvnMemoryPoolMap(&g_wimsy.data_pool.pool);
    g_wimsy.data_gpu = g_wimsy.nvn.nvnMemoryPoolGetBufferAddress(&g_wimsy.data_pool.pool);
    if (g_wimsy.data == NULL) {
        snprintf(why, why_size, "nvnMemoryPoolMap gave no address for the data pool");
        return false;
    }
    if (!n->nvnTexturePoolInitialize(&g_wimsy.texture_pool, &g_wimsy.descriptor_pool.pool, 0,
                                     g_wimsy.texture_base + TEXTURES) ||
        !n->nvnSamplerPoolInitialize(&g_wimsy.sampler_pool, &g_wimsy.descriptor_pool.pool,
                                     (ptrdiff_t)texture_descriptors,
                                     g_wimsy.sampler_base + SAMPLERS)) {
        snprintf(why, why_size, "the texture and sampler pools: nvn...PoolInitialize answered "
                 "false");
        return false;
    }
    if (!(g_wimsy.command_up = n->nvnCommandBufferInitialize(&g_wimsy.command, &g_wimsy.device))) {
        snprintf(why, why_size, "nvnCommandBufferInitialize answered false");
        return false;
    }
    g_wimsy.control = aligned_alloc(8u, CONTROL_BYTES);
    if (g_wimsy.control == NULL) {
        snprintf(why, why_size, "no memory for %u bytes of control memory",
                 (unsigned)CONTROL_BYTES);
        return false;
    }
    return true;
}

/// The window of the mod's own, with two images.
static bool WindowUp(char *why, size_t why_size) {
    const NvnProcs *const n = &g_wimsy.nvn;
    const char *no_window = NULL;
    void *const native = NvnGameWindow(&no_window);
    if (native == NULL) {
        snprintf(why, why_size, "no way to the display: %s", no_window);
        return false;
    }
    for (; g_wimsy.window_made < WINDOW_TEXTURES; ++g_wimsy.window_made) {
        _Alignas(8) NVNtextureBuilder builder;
        Builder(&builder, NVN_TEXTURE_TARGET_2D, NVN_FORMAT_RGBA8, WIMSY_WIDTH, WIMSY_HEIGHT, 1, 1,
                NVN_TEXTURE_FLAGS_DISPLAY);
        if (!MakeTexture(&g_wimsy.window_textures[g_wimsy.window_made], &builder, "a window image",
                         why, why_size)) {
            return false;
        }
    }
    NVNtexture *const list[WINDOW_TEXTURES] = { &g_wimsy.window_textures[0],
                                                &g_wimsy.window_textures[1] };
    _Alignas(8) NVNwindowBuilder builder;
    n->nvnWindowBuilderSetDefaults(&builder);
    n->nvnWindowBuilderSetDevice(&builder, &g_wimsy.device);
    n->nvnWindowBuilderSetNativeWindow(&builder, (NVNnativeWindow)native);
    n->nvnWindowBuilderSetTextures(&builder, WINDOW_TEXTURES, list);
    if (!(g_wimsy.window_up = n->nvnWindowInitialize(&g_wimsy.window, &builder))) {
        snprintf(why, why_size, "nvnWindowInitialize on the mod's window answered false");
        return false;
    }
    if (!(g_wimsy.sync_up = n->nvnSyncInitialize(&g_wimsy.sync, &g_wimsy.device))) {
        snprintf(why, why_size, "nvnSyncInitialize answered false");
        return false;
    }
    return true;
}

/// The textures of the level: made, filled, and their descriptors written into the pools.
static bool TexturesUp(char *why, size_t why_size) {
    const NvnProcs *const n = &g_wimsy.nvn;
    _Alignas(8) NVNtextureBuilder builder;
    for (; g_wimsy.textures_made < TEXTURES; ++g_wimsy.textures_made) {
        const int t = g_wimsy.textures_made;
        if (t == TEXTURE_FLOOR || t == TEXTURE_LANE) {
            const WimsyTexture texture = t == TEXTURE_FLOOR ? WimsyFloorTexture(WIMSY_LEVEL_GAME)
                                                            : WIMSY_TEXTURE_LANE;
            Builder(&builder, NVN_TEXTURE_TARGET_2D, NVN_FORMAT_RGBA8,
                    (int)WimsyTextureSide(texture), (int)WimsyTextureSide(texture),
                    (int)WimsyTextureLevels(texture), 1, 0);
        } else if (t == TEXTURE_TARGET) {
            Builder(&builder, NVN_TEXTURE_TARGET_2D, NVN_FORMAT_RGBA8, WIMSY_WIDTH, WIMSY_HEIGHT, 1,
                    1, 0);
        } else {
            Builder(&builder, NVN_TEXTURE_TARGET_2D, NVN_FORMAT_RGBA8, WIMSY_LOOK_SIDE,
                    WIMSY_LOOK_SIDE, 1, 1, 0);
        }
        if (!MakeTexture(&g_wimsy.textures[t], &builder, "a texture", why, why_size)) {
            return false;
        }
    }
    Builder(&builder, NVN_TEXTURE_TARGET_2D_MULTISAMPLE, NVN_FORMAT_RGBA8, WIMSY_WIDTH,
            WIMSY_HEIGHT, 1, 4, 0);
    if (!(g_wimsy.colour_up = MakeTexture(&g_wimsy.colour, &builder, "the target of four samples",
                                          why, why_size))) {
        return false;
    }
    Builder(&builder, NVN_TEXTURE_TARGET_2D_MULTISAMPLE, NVN_FORMAT_DEPTH24_STENCIL8, WIMSY_WIDTH,
            WIMSY_HEIGHT, 1, 4, 0);
    if (!(g_wimsy.depth_up = MakeTexture(&g_wimsy.depth, &builder, "its depth", why, why_size))) {
        return false;
    }
    for (; g_wimsy.samplers_made < SAMPLERS; ++g_wimsy.samplers_made) {
        const bool world = g_wimsy.samplers_made == SAMPLER_WORLD;
        _Alignas(8) NVNsamplerBuilder sampler;
        memset(&sampler, 0, sizeof(sampler));
        n->nvnSamplerBuilderSetDevice(&sampler, &g_wimsy.device);
        n->nvnSamplerBuilderSetDefaults(&sampler);
        n->nvnSamplerBuilderSetMinMagFilter(
            &sampler, world ? NVN_MIN_FILTER_LINEAR_MIPMAP_LINEAR : NVN_MIN_FILTER_NEAREST,
            world ? NVN_MAG_FILTER_LINEAR : NVN_MAG_FILTER_NEAREST);
        const NVNwrapMode wrap = world ? NVN_WRAP_MODE_REPEAT : NVN_WRAP_MODE_CLAMP_TO_EDGE;
        n->nvnSamplerBuilderSetWrapMode(&sampler, wrap, wrap, wrap);
        n->nvnSamplerBuilderSetMaxAnisotropy(&sampler, 1.0f);
        if (!n->nvnSamplerInitialize(&g_wimsy.samplers[g_wimsy.samplers_made], &sampler)) {
            snprintf(why, why_size, "nvnSamplerInitialize answered false");
            return false;
        }
        n->nvnSamplerPoolRegisterSampler(&g_wimsy.sampler_pool,
                                         g_wimsy.sampler_base + g_wimsy.samplers_made,
                                         &g_wimsy.samplers[g_wimsy.samplers_made]);
    }
    for (int t = 0; t < TEXTURES; ++t) {
        const int id = g_wimsy.texture_base + t;
        n->nvnTexturePoolRegisterTexture(&g_wimsy.texture_pool, id, &g_wimsy.textures[t], NULL);
        g_wimsy.handles[t] = n->nvnDeviceGetTextureHandle(&g_wimsy.device, id,
                                                          g_wimsy.sampler_base + SAMPLER_NEAREST);
    }
    for (int w = 0; w < 2; ++w) {
        g_wimsy.world_handle[w] = n->nvnDeviceGetTextureHandle(
            &g_wimsy.device, g_wimsy.texture_base + (w == 0 ? TEXTURE_FLOOR : TEXTURE_LANE),
            g_wimsy.sampler_base + SAMPLER_WORLD);
    }
    // Her drawings' textures, then the floor's and the lane's, level by level.
    uint8_t *const staging = g_wimsy.data + g_wimsy.staging_at;
    for (uint32_t v = 0; v < WIMSY_MESH_VARIANTS; ++v) {
        for (uint32_t y = 0; y < WIMSY_LOOK_SIDE; ++y) {
            for (uint32_t x = 0; x < WIMSY_LOOK_SIDE; ++x) {
                WimsyLookTexel(v, x, y, staging + ((size_t)y * WIMSY_LOOK_SIDE + x) * 4u);
            }
        }
        BeginRecording();
        n->nvnCommandBufferBarrier(&g_wimsy.command, NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
        const NVNcopyRegion region = { 0, 0, 0, WIMSY_LOOK_SIDE, WIMSY_LOOK_SIDE, 1 };
        n->nvnCommandBufferSetCopyRowStride(&g_wimsy.command, 0);
        n->nvnCommandBufferCopyBufferToTexture(&g_wimsy.command, Gpu(g_wimsy.staging_at),
                                               &g_wimsy.textures[TEXTURE_LOOK + (int)v], NULL,
                                               &region, NVN_COPY_FLAGS_NONE);
        Submit("a drawing's texture");
    }
    return UploadLevels(TEXTURE_FLOOR, WimsyFloorTexture(WIMSY_LEVEL_GAME), why, why_size) &&
           UploadLevels(TEXTURE_LANE, WIMSY_TEXTURE_LANE, why, why_size);
}

/// The data that lives for the run: the models' vertices and indices, the world's, the quad
/// shown and the light, and where each frame's uniform buffers and view stay.
static bool DataUp(char *why, size_t why_size) {
    if (!Data(WIMSY_RING_MOST * PLACE_BYTES, &g_wimsy.instances_at,
              "the uniform buffers kept for the run", why, why_size) ||
        !Data(WIMSY_RING_MOST * 0x100u, &g_wimsy.view_at, "the view", why, why_size) ||
        !Data(0x100u, &g_wimsy.light_at, "the light", why, why_size) ||
        !Data(WIMSY_MESH_INDICES * sizeof(uint16_t), &g_wimsy.indices_at, "the model's indices",
              why, why_size) ||
        !Data(WIMSY_WORLD_VERTICES_MAX * sizeof(WimsyWorldVertex), &g_wimsy.world_at,
              "the world's vertices", why, why_size) ||
        !Data(6u * sizeof(WimsyWorldVertex), &g_wimsy.shown_at, "the quad shown", why, why_size) ||
        !Data(STAGING_BYTES, &g_wimsy.staging_at, "the textures' staging", why, why_size) ||
        !Data(WIMSY_IMAGE_BYTES, &g_wimsy.readback_at, "a frame read back", why, why_size)) {
        return false;
    }
    for (uint32_t v = 0; v < WIMSY_MESH_VARIANTS; ++v) {
        if (!Data(WIMSY_MESH_VERTICES * sizeof(ModelVertex), &g_wimsy.vertices_at[v],
                  "the model's vertices", why, why_size)) {
            return false;
        }
        ModelVertex *const to = (ModelVertex *)(void *)(g_wimsy.data + g_wimsy.vertices_at[v]);
        for (uint32_t i = 0; i < WIMSY_MESH_VERTICES; ++i) {
            const WimsyMeshVertex *const from = &WIMSY_MESH_VERTEX[i];
            // The floats the reference reads the mesh as (wimsyref.c, HoldInstance).
            to[i].position[0] = (float)from->x / (float)WIMSY_MESH_SCALE;
            to[i].position[1] = (float)from->y / (float)WIMSY_MESH_SCALE;
            to[i].position[2] = (float)from->z / (float)WIMSY_MESH_SCALE;
            to[i].normal[0] = (float)from->nx / 127.0f;
            to[i].normal[1] = (float)from->ny / 127.0f;
            to[i].normal[2] = (float)from->nz / 127.0f;
            memcpy(to[i].colour, WIMSY_MESH_PALETTE[v][from->colour], 3u);
            to[i].colour[3] = 255u;
        }
    }
    memcpy(g_wimsy.data + g_wimsy.indices_at, WIMSY_MESH_INDEX,
           WIMSY_MESH_INDICES * sizeof(uint16_t));
    WimsyWorldVertex *const world = (WimsyWorldVertex *)(void *)(g_wimsy.data + g_wimsy.world_at);
    g_wimsy.world_draw_count = WimsyWorldOf(WIMSY_LEVEL_GAME, world, &g_wimsy.world_vertex_count,
                                            g_wimsy.world_draws);
    // The target over the whole of the window's image, its texels a pixel each.
    static const float CORNER[6][4] = {
        { -1.0f, 1.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 1.0f, 0.0f },  { 1.0f, -1.0f, 1.0f, 1.0f },
        { -1.0f, 1.0f, 0.0f, 0.0f }, { 1.0f, -1.0f, 1.0f, 1.0f }, { -1.0f, -1.0f, 0.0f, 1.0f },
    };
    WimsyWorldVertex *const shown = (WimsyWorldVertex *)(void *)(g_wimsy.data + g_wimsy.shown_at);
    for (uint32_t i = 0; i < 6u; ++i) {
        const WimsyWorldVertex corner = { CORNER[i][0], CORNER[i][1], 0.0f, CORNER[i][2],
                                          CORNER[i][3], 1.0f,         1.0f, 1.0f,
                                          1.0f };
        shown[i] = corner;
    }
    WimsyLight light;
    WimsyLightOf(WIMSY_LEVEL_GAME, &light);
    memset(g_wimsy.data + g_wimsy.light_at, 0, 0x100u);
    memcpy(g_wimsy.data + g_wimsy.light_at, &light, sizeof(light));
    return true;
}

static bool Up(char *why, size_t why_size) {
    memset(&g_wimsy, 0, sizeof(g_wimsy));
    if (!ModGraphicsReady(why, why_size) || !DeviceUp(why, why_size) ||
        !DataUp(why, why_size)) {
        return false;
    }
    const struct {
        const uint8_t *vertex;
        size_t vertex_size;
        const uint8_t *fragment;
        size_t fragment_size;
        const char *what;
    } MADE[PROGRAMS] = {
        { wimsy_vert_dksh, (size_t)wimsy_vert_dksh_size, wimsy_look_handles_frag_dksh,
          (size_t)wimsy_look_handles_frag_dksh_size, "the first material's program" },
        { wimsy_vert_dksh, (size_t)wimsy_vert_dksh_size, wimsy_look_1_handles_frag_dksh,
          (size_t)wimsy_look_1_handles_frag_dksh_size, "the second material's program" },
        { wimsy_vert_dksh, (size_t)wimsy_vert_dksh_size, wimsy_look_2_handles_frag_dksh,
          (size_t)wimsy_look_2_handles_frag_dksh_size, "the third material's program" },
        { wimsy_vert_dksh, (size_t)wimsy_vert_dksh_size, wimsy_look_3_handles_frag_dksh,
          (size_t)wimsy_look_3_handles_frag_dksh_size, "the fourth material's program" },
        { wimsy_vert_dksh, (size_t)wimsy_vert_dksh_size, wimsy_lit_frag_dksh,
          (size_t)wimsy_lit_frag_dksh_size, "the first material's program with no texture" },
        { wimsy_vert_dksh, (size_t)wimsy_vert_dksh_size, wimsy_lit_1_frag_dksh,
          (size_t)wimsy_lit_1_frag_dksh_size, "the second material's program with no texture" },
        { wimsy_vert_dksh, (size_t)wimsy_vert_dksh_size, wimsy_lit_2_frag_dksh,
          (size_t)wimsy_lit_2_frag_dksh_size, "the third material's program with no texture" },
        { wimsy_vert_dksh, (size_t)wimsy_vert_dksh_size, wimsy_lit_3_frag_dksh,
          (size_t)wimsy_lit_3_frag_dksh_size, "the fourth material's program with no texture" },
        { wimsy_world_vert_dksh, (size_t)wimsy_world_vert_dksh_size, texture_handles_frag_dksh,
          (size_t)texture_handles_frag_dksh_size, "the world's textured program" },
        { wimsy_world_vert_dksh, (size_t)wimsy_world_vert_dksh_size, flat_frag_dksh,
          (size_t)flat_frag_dksh_size, "the world's flat program" },
        { common_vert_dksh, (size_t)common_vert_dksh_size, texture_handles_frag_dksh,
          (size_t)texture_handles_frag_dksh_size, "the program that shows the frame" },
    };
    for (int p = 0; p < PROGRAMS; ++p) {
        if (!Program(p, MADE[p].vertex, MADE[p].vertex_size, MADE[p].fragment,
                     MADE[p].fragment_size, MADE[p].what, why, why_size)) {
            return false;
        }
    }
    return TexturesUp(why, why_size) && WindowUp(why, why_size);
}

static int Acquire(void) {
    int index = -1;
    const NVNwindowAcquireTextureResult got =
        g_wimsy.nvn.nvnWindowAcquireTexture(&g_wimsy.window, &g_wimsy.sync, &index);
    if (got != NVN_WINDOW_ACQUIRE_TEXTURE_RESULT_SUCCESS || index < 0 ||
        index >= WINDOW_TEXTURES) {
        char what[120];
        snprintf(what, sizeof(what), "nvnWindowAcquireTexture answered %d with image %d of %d",
                 (int)got, index, WINDOW_TEXTURES);
        Fail(what);
        return -1;
    }
    const NVNsyncWaitResult wait = g_wimsy.nvn.nvnSyncWait(&g_wimsy.sync, ACQUIRE_WAIT_NANOSECONDS);
    if (wait != NVN_SYNC_WAIT_RESULT_ALREADY_SIGNALED &&
        wait != NVN_SYNC_WAIT_RESULT_CONDITION_SATISFIED) {
        char what[120];
        snprintf(what, sizeof(what), "the sync of window image %d answered a wait of up to 10 s "
                 "with %d",
                 index, (int)wait);
        Fail(what);
    }
    return index;
}

/// The vertex layout of a model's vertex or of a world's, one stream.
static void BindVertexLayout(bool model) {
    const NvnProcs *const n = &g_wimsy.nvn;
    static const struct {
        NVNformat format;
        ptrdiff_t offset;
    } MODEL[3] = { { NVN_FORMAT_RGB32F, offsetof(ModelVertex, position) },
                   { NVN_FORMAT_RGB32F, offsetof(ModelVertex, normal) },
                   { NVN_FORMAT_RGBA8, offsetof(ModelVertex, colour) } },
      WORLD[3] = { { NVN_FORMAT_RGB32F, offsetof(WimsyWorldVertex, x) },
                   { NVN_FORMAT_RG32F, offsetof(WimsyWorldVertex, u) },
                   { NVN_FORMAT_RGBA32F, offsetof(WimsyWorldVertex, r) } };
    _Alignas(8) NVNvertexAttribState attributes[3];
    for (int i = 0; i < 3; ++i) {
        n->nvnVertexAttribStateSetDefaults(&attributes[i]);
        n->nvnVertexAttribStateSetFormat(&attributes[i], model ? MODEL[i].format : WORLD[i].format,
                                         model ? MODEL[i].offset : WORLD[i].offset);
        n->nvnVertexAttribStateSetStreamIndex(&attributes[i], 0);
    }
    _Alignas(8) NVNvertexStreamState stream;
    n->nvnVertexStreamStateSetDefaults(&stream);
    n->nvnVertexStreamStateSetStride(
        &stream, (ptrdiff_t)(model ? sizeof(ModelVertex) : sizeof(WimsyWorldVertex)));
    n->nvnCommandBufferBindVertexAttribState(&g_wimsy.command, 3, attributes);
    n->nvnCommandBufferBindVertexStreamState(&g_wimsy.command, 1, &stream);
}

/// The polygon state: which faces are culled, and whether the depth bias is on.
static void BindPolygon(NVNface cull, bool biased) {
    _Alignas(8) NVNpolygonState polygon;
    g_wimsy.nvn.nvnPolygonStateSetDefaults(&polygon);
    g_wimsy.nvn.nvnPolygonStateSetCullFace(&polygon, cull);
    g_wimsy.nvn.nvnPolygonStateSetFrontFace(&polygon, NVN_FRONT_FACE_CCW);
    g_wimsy.nvn.nvnPolygonStateSetPolygonOffsetEnables(
        &polygon, biased ? NVN_POLYGON_OFFSET_ENABLE_FILL : NVN_POLYGON_OFFSET_ENABLE_NONE);
    g_wimsy.nvn.nvnCommandBufferBindPolygonState(&g_wimsy.command, &polygon);
}

static void BindDepth(bool test, bool write) {
    _Alignas(8) NVNdepthStencilState depth;
    g_wimsy.nvn.nvnDepthStencilStateSetDefaults(&depth);
    g_wimsy.nvn.nvnDepthStencilStateSetDepthTestEnable(&depth, test);
    g_wimsy.nvn.nvnDepthStencilStateSetDepthWriteEnable(&depth, write);
    g_wimsy.nvn.nvnDepthStencilStateSetDepthFunc(&depth, NVN_DEPTH_FUNC_LESS);
    g_wimsy.nvn.nvnCommandBufferBindDepthStencilState(&g_wimsy.command, &depth);
}

/// Every state a pass draws with but the polygon's and the depth's, said: a list of a game's
/// NVN starts with none.
static void BindStates(int samples) {
    const NvnProcs *const n = &g_wimsy.nvn;
    NVNcommandBuffer *const list = &g_wimsy.command;
    n->nvnCommandBufferSetViewport(list, 0, 0, WIMSY_WIDTH, WIMSY_HEIGHT);
    n->nvnCommandBufferSetScissor(list, 0, 0, WIMSY_WIDTH, WIMSY_HEIGHT);
    _Alignas(8) NVNblendState blend;
    n->nvnBlendStateSetDefaults(&blend);
    n->nvnCommandBufferBindBlendState(list, &blend);
    _Alignas(8) NVNchannelMaskState mask;
    n->nvnChannelMaskStateSetDefaults(&mask);
    n->nvnCommandBufferBindChannelMaskState(list, &mask);
    _Alignas(8) NVNcolorState colour;
    n->nvnColorStateSetDefaults(&colour);
    n->nvnCommandBufferBindColorState(list, &colour);
    _Alignas(8) NVNmultisampleState multisample;
    n->nvnMultisampleStateSetDefaults(&multisample);
    if (samples > 1) {
        n->nvnMultisampleStateSetMultisampleEnable(&multisample, 1);
        n->nvnMultisampleStateSetSamples(&multisample, samples);
    }
    n->nvnCommandBufferBindMultisampleState(list, &multisample);
}

/// The models' pass, its target of four samples and its depth bound and every state a list of a
/// game's NVN starts with none of said: at the frame's start, and again in each list the frame's
/// draws are split into.
static void BeginModels(void) {
    const NvnProcs *const n = &g_wimsy.nvn;
    NVNcommandBuffer *const list = &g_wimsy.command;
    const NVNtexture *const colours[1] = { &g_wimsy.colour };
    n->nvnCommandBufferSetRenderTargets(list, 1, colours, NULL, &g_wimsy.depth, NULL);
    BindStates(4);
    BindDepth(true, true);
    BindPolygon(NVN_FACE_BACK, false);
    BindVertexLayout(true);
    n->nvnCommandBufferBindUniformBuffer(list, NVN_SHADER_STAGE_FRAGMENT, 0, Gpu(g_wimsy.light_at),
                                         0x100u);
}

/// The frame's models in the game level's shape, as the plain program's game level draws them
/// (tests/t_wimsy.c, RecordGameModels): each model in `parts` draws taking turns with `materials`
/// programs, material by material or model by model, each draw's vertices, uniform buffer, at
/// @p place in the ring, and drawing's texture bound again or only when changed, and the draws
/// split evenly among `submits` lists, the last the frame's own. A list after the first starts
/// with no state, so it binds the pass and everything a draw reads again.
static void RecordModels(uint32_t count, uint32_t place, GameFrameWork *doing) {
    const NvnProcs *const n = &g_wimsy.nvn;
    NVNcommandBuffer *const list = &g_wimsy.command;
    const WimsyShape *const shape = WimsyShapeOf();
    const uint32_t parts = shape->value[WIMSY_SHAPE_PARTS];
    const uint32_t materials = shape->value[WIMSY_SHAPE_MATERIALS];
    const uint32_t submits = shape->value[WIMSY_SHAPE_SUBMITS];
    const bool every = shape->value[WIMSY_SHAPE_BINDS] != WIMSY_BINDS_CHANGED;
    const bool by_model = shape->value[WIMSY_SHAPE_ORDER] == WIMSY_ORDER_MODEL;
    const bool textured = shape->value[WIMSY_SHAPE_TEXTURES] != WIMSY_TEXTURES_OFF;
    const uint32_t draws = count * parts;
    const NVNbufferAddress blocks =
        Gpu(g_wimsy.instances_at) + (NVNbufferAddress)place * PLACE_BYTES;
    uint32_t bound_program = UINT32_MAX, bound_texture = UINT32_MAX;
    NVNbufferAddress bound_vertices = 0, bound_block = 0;
    uint32_t drawn = 0, split = 0;
    BeginModels();
    for (uint32_t pass = 0; pass < (by_model ? 1u : materials); ++pass) {
        for (uint32_t i = 0; i < count; ++i) {
            const uint32_t variant = WimsyInstanceVariant(WIMSY_LEVEL_GAME, i);
            const NVNbufferAddress block = blocks + (NVNbufferAddress)i * INSTANCE_STRIDE;
            const NVNbufferAddress vertices = Gpu(g_wimsy.vertices_at[variant]);
            for (uint32_t run = 0; run < parts; ++run) {
                const uint32_t material = run % materials;
                if (!by_model && material != pass) {
                    continue;
                }
                if (material != bound_program) {
                    n->nvnCommandBufferBindProgram(
                        list,
                        &g_wimsy.programs[(textured ? PROGRAM_LOOK : PROGRAM_LIT) + (int)material],
                        NVN_SHADER_STAGE_VERTEX_BIT | NVN_SHADER_STAGE_FRAGMENT_BIT);
                    bound_program = material;
                }
                if (every || bound_vertices != vertices) {
                    n->nvnCommandBufferBindVertexBuffer(list, 0, vertices,
                                                        WIMSY_MESH_VERTICES * sizeof(ModelVertex));
                    bound_vertices = vertices;
                }
                if (every || bound_block != block) {
                    n->nvnCommandBufferBindUniformBuffer(list, NVN_SHADER_STAGE_VERTEX, 0, block,
                                                         INSTANCE_STRIDE);
                    bound_block = block;
                }
                if (textured && (every || bound_texture != variant)) {
                    n->nvnCommandBufferBindTexture(list, NVN_SHADER_STAGE_FRAGMENT, 0,
                                                   g_wimsy.handles[TEXTURE_LOOK + (int)variant]);
                    bound_texture = variant;
                }
                uint32_t first = 0, indices = 0;
                WimsyShapeRun(shape, run, &first, &indices);
                n->nvnCommandBufferDrawElements(list, NVN_DRAW_PRIMITIVE_TRIANGLES,
                                                NVN_INDEX_TYPE_UNSIGNED_SHORT, (int)indices,
                                                Gpu(g_wimsy.indices_at) + first * sizeof(uint16_t));
                ++doing->draws;
                ++drawn;
                while (split + 1u < submits && drawn >= (split + 1u) * draws / submits) {
                    // A list of the frame's handed over with no wait, and the next begun.
                    if (Hand("a part of a frame")) {
                        ++doing->submissions;
                    }
                    ContinueRecording();
                    BeginModels();
                    bound_program = bound_texture = UINT32_MAX;
                    bound_vertices = bound_block = 0;
                    ++split;
                }
            }
        }
    }
}

/// The world's draws, after the models, none culled: the floor and the lane through their
/// textures, every level of detail of them, the marks with their bias.
static void RecordWorld(uint32_t place, GameFrameWork *doing) {
    const NvnProcs *const n = &g_wimsy.nvn;
    NVNcommandBuffer *const list = &g_wimsy.command;
    BindVertexLayout(false);
    n->nvnCommandBufferBindVertexBuffer(list, 0, Gpu(g_wimsy.world_at),
                                        g_wimsy.world_vertex_count * sizeof(WimsyWorldVertex));
    for (uint32_t d = 0; d < g_wimsy.world_draw_count; ++d) {
        const WimsyWorldDraw *const draw = &g_wimsy.world_draws[d];
        const bool textured =
            draw->material == WIMSY_MATERIAL_FLOOR || draw->material == WIMSY_MATERIAL_LANE;
        n->nvnCommandBufferBindProgram(
            list, &g_wimsy.programs[textured ? PROGRAM_WORLD_TEXTURED : PROGRAM_WORLD_FLAT],
            NVN_SHADER_STAGE_VERTEX_BIT | NVN_SHADER_STAGE_FRAGMENT_BIT);
        if (textured) {
            n->nvnCommandBufferBindTexture(
                list, NVN_SHADER_STAGE_FRAGMENT, 0,
                g_wimsy.world_handle[draw->material == WIMSY_MATERIAL_FLOOR ? 0 : 1]);
        }
        const NVNbufferAddress view = Gpu(g_wimsy.view_at) + (NVNbufferAddress)place * 0x100u;
        n->nvnCommandBufferBindUniformBuffer(list, NVN_SHADER_STAGE_VERTEX, 0, view, 0x100u);
        const bool biased = draw->material == WIMSY_MATERIAL_MARK;
        BindPolygon(NVN_FACE_NONE, biased);
        n->nvnCommandBufferSetPolygonOffsetClamp(list, biased ? WIMSY_MARK_BIAS_SLOPE : 0.0f,
                                                 biased ? WIMSY_MARK_BIAS_UNITS : 0.0f, 0.0f);
        n->nvnCommandBufferDrawArrays(list, NVN_DRAW_PRIMITIVE_TRIANGLES, (int)draw->first,
                                      (int)draw->count);
        ++doing->draws;
    }
    BindPolygon(NVN_FACE_NONE, false);
}

/// Records frame @p k, hands it to the queue, waits for the graphics unit and presents it on
/// window image @p image. Its parts are timed as the plain program's are, from @p began, the
/// image in hand.
static void DrawFrame(uint32_t k, int image, uint64_t began, uint64_t thread_began,
                      uint32_t count, uint32_t place) {
    const NvnProcs *const n = &g_wimsy.nvn;
    NVNcommandBuffer *const list = &g_wimsy.command;
    GameFrameWork doing = { 0u, 0u, 0u };
    BeginRecording();
    // The processor rewrote the uniform buffers after the graphics unit last read them.
    n->nvnCommandBufferBarrier(list, NVN_BARRIER_INVALIDATE_SHADER_BIT |
                                         NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    BeginModels();
    const float clear[4] = { (float)WIMSY_CLEAR[0] / 255.0f, (float)WIMSY_CLEAR[1] / 255.0f,
                             (float)WIMSY_CLEAR[2] / 255.0f, (float)WIMSY_CLEAR[3] / 255.0f };
    n->nvnCommandBufferClearColor(list, 0, clear, NVN_CLEAR_COLOR_MASK_RGBA);
    n->nvnCommandBufferClearDepthStencil(list, 1.0f, 1, 0, 0);
    RecordModels(count, place, &doing);
    RecordWorld(place, &doing);
    // The samples resolved into the target the frame is judged in, then the target drawn onto
    // the window's image, a pixel a pixel.
    n->nvnCommandBufferBarrier(list, NVN_BARRIER_ORDER_FRAGMENTS_BIT);
    n->nvnCommandBufferDownsample(list, &g_wimsy.colour, &g_wimsy.textures[TEXTURE_TARGET]);
    n->nvnCommandBufferBarrier(list, NVN_BARRIER_ORDER_FRAGMENTS_BIT |
                                         NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    const NVNtexture *const shown[1] = { &g_wimsy.window_textures[image] };
    n->nvnCommandBufferSetRenderTargets(list, 1, shown, NULL, NULL, NULL);
    BindStates(1);
    BindDepth(false, false);
    BindVertexLayout(false);
    n->nvnCommandBufferBindProgram(list, &g_wimsy.programs[PROGRAM_SHOW],
                                   NVN_SHADER_STAGE_VERTEX_BIT | NVN_SHADER_STAGE_FRAGMENT_BIT);
    n->nvnCommandBufferBindTexture(list, NVN_SHADER_STAGE_FRAGMENT, 0,
                                   g_wimsy.handles[TEXTURE_TARGET]);
    n->nvnCommandBufferBindVertexBuffer(list, 0, Gpu(g_wimsy.shown_at),
                                        6u * sizeof(WimsyWorldVertex));
    n->nvnCommandBufferDrawArrays(list, NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 6);
    ++doing.draws;
    const bool handed = Hand("a frame");
    ++doing.submissions;
    const uint64_t flushed = armGetSystemTick();
    const uint64_t thread_flushed = ThreadNow();
    if (handed) {
        n->nvnQueueFinish(&g_wimsy.queue);
    }
    const uint64_t idle = armGetSystemTick();
    const uint64_t thread_idle = ThreadNow();
    recording_us[k] = Microseconds(flushed - began);
    waited_us[k] = Microseconds(idle - flushed);
    render_us[k] = Microseconds(idle - began);
    thread_us[k] = thread_idle > thread_began ? Microseconds(thread_idle - thread_began) : 0u;
    waited_counted_us[k] =
        thread_idle > thread_flushed ? Microseconds(thread_idle - thread_flushed) : 0u;
    frame_work[k] = doing;
}

/// The resolved target copied out for the judge, after the frame's present: its pixels, valid
/// until the next copy, or NULL.
static const uint8_t *ReadBack(void) {
    const NvnProcs *const n = &g_wimsy.nvn;
    BeginRecording();
    n->nvnCommandBufferBarrier(&g_wimsy.command, NVN_BARRIER_ORDER_FRAGMENTS_BIT |
                                                     NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    const NVNcopyRegion whole = { 0, 0, 0, WIMSY_WIDTH, WIMSY_HEIGHT, 1 };
    n->nvnCommandBufferSetCopyRowStride(&g_wimsy.command, 0);
    n->nvnCommandBufferCopyTextureToBuffer(&g_wimsy.command, &g_wimsy.textures[TEXTURE_TARGET],
                                           NULL, &whole, Gpu(g_wimsy.readback_at),
                                           NVN_COPY_FLAGS_NONE);
    Submit("a judged frame's copy");
    return g_wimsy.failure[0] == '\0' ? g_wimsy.data + g_wimsy.readback_at : NULL;
}

static void Close(void) {
    const NvnProcs *const n = &g_wimsy.nvn;
    if (g_wimsy.queue_up) {
        n->nvnQueueFinish(&g_wimsy.queue);
    }
    if (g_wimsy.sync_up) {
        n->nvnSyncFinalize(&g_wimsy.sync);
    }
    if (g_wimsy.window_up) {
        n->nvnWindowFinalize(&g_wimsy.window);
    }
    for (int i = 0; i < g_wimsy.window_made; ++i) {
        n->nvnTextureFinalize(&g_wimsy.window_textures[i]);
    }
    if (g_wimsy.depth_up) {
        n->nvnTextureFinalize(&g_wimsy.depth);
    }
    if (g_wimsy.colour_up) {
        n->nvnTextureFinalize(&g_wimsy.colour);
    }
    for (int i = 0; i < g_wimsy.samplers_made; ++i) {
        n->nvnSamplerFinalize(&g_wimsy.samplers[i]);
    }
    for (int i = 0; i < g_wimsy.textures_made; ++i) {
        n->nvnTextureFinalize(&g_wimsy.textures[i]);
    }
    for (int i = 0; i < g_wimsy.programs_made; ++i) {
        n->nvnProgramFinalize(&g_wimsy.programs[i]);
    }
    for (int i = 0; i < PROGRAMS; ++i) {
        free(g_wimsy.sections[i][0]);
        free(g_wimsy.sections[i][1]);
    }
    if (g_wimsy.command_up) {
        n->nvnCommandBufferFinalize(&g_wimsy.command);
    }
    free(g_wimsy.control);
    if (g_wimsy.pools_up) {
        n->nvnSamplerPoolFinalize(&g_wimsy.sampler_pool);
        n->nvnTexturePoolFinalize(&g_wimsy.texture_pool);
    }
    DropPool(&g_wimsy.image_pool);
    DropPool(&g_wimsy.descriptor_pool);
    DropPool(&g_wimsy.data_pool);
    DropPool(&g_wimsy.code_pool);
    DropPool(&g_wimsy.command_pool);
    if (g_wimsy.queue_up) {
        n->nvnQueueFinalize(&g_wimsy.queue);
    }
    if (g_wimsy.device_up) {
        n->nvnDeviceFinalize(&g_wimsy.device);
    }
    memset(&g_wimsy, 0, sizeof(g_wimsy));
}

/// What the frames came to, for the frames' case and the judge.
typedef struct {
    uint32_t presented;
    uint32_t copied;
    uint32_t copy_longest;
} Ran;

/// Runs the frames, one thread doing each frame's two parts in turn, and keeps the judged ones.
static Ran RunFrames(const WimsyCases *cases, uint8_t *const kept[WIMSY_JUDGED]) {
    const NvnProcs *const n = &g_wimsy.nvn;
    Ran ran = { 0u, 0u, 0u };
    uint64_t previous = 0;
    const uint32_t frames = cases->frames;
    float view[0x100u / sizeof(float)];
    memset(view, 0, sizeof(view));
    for (uint32_t k = 0; k < frames && g_wimsy.failure[0] == '\0'; ++k) {
        // The main thread's part: the frame worked out and written where its buffers stay. The
        // graphics unit finished the frame before, which read them, as this one starts.
        const uint64_t main_began = armGetSystemTick();
        // At this frame's place in the ring: with one place, where the frame before's were.
        const uint32_t place = k % WimsyShapeOf()->value[WIMSY_SHAPE_RING];
        const uint32_t count = WimsyInstancesOf(WIMSY_LEVEL_GAME, k, frames, instances);
        WimsyViewOf(WIMSY_LEVEL_GAME, k, frames, view);
        memcpy(g_wimsy.data + g_wimsy.view_at + (size_t)place * 0x100u, view, sizeof(view));
        uint8_t *const at = g_wimsy.data + g_wimsy.instances_at + (size_t)place * PLACE_BYTES;
        for (uint32_t i = 0; i < count; ++i) {
            memcpy(at + (size_t)i * INSTANCE_STRIDE, &instances[i], sizeof(instances[i]));
        }
        main_us[k] = Microseconds(armGetSystemTick() - main_began);
        const int image = Acquire();
        if (image < 0) {
            break;
        }
        if (k == 0u) {
            previous = armGetSystemTick();
        }
        const uint64_t began = armGetSystemTick();
        DrawFrame(k, image, began, ThreadNow(), count, place);
        n->nvnQueuePresentTexture(&g_wimsy.queue, &g_wimsy.window, image);
        const uint64_t now = armGetSystemTick();
        frame_us[k] = Microseconds(now - previous);
        previous = now;
        if (g_wimsy.failure[0] != '\0') {
            break;
        }
        ++ran.presented;
        const uint32_t j = WimsyJudgedIndex(cases, k);
        if (j < WIMSY_JUDGED && kept[j] != NULL) {
            const uint64_t copy_began = armGetSystemTick();
            const uint8_t *const pixels = ReadBack();
            if (pixels != NULL) {
                memcpy(kept[j], pixels, WIMSY_IMAGE_BYTES);
                ++ran.copied;
            }
            const uint32_t took = Microseconds(armGetSystemTick() - copy_began);
            ran.copy_longest = took > ran.copy_longest ? took : ran.copy_longest;
        }
    }
    return ran;
}

/// The game level, through the game's NVN: as the plain program runs it, its cases in the same
/// order, each after the bring-up skipped as depending on what did not come up.
static void RunGameLevel(uint32_t frames, bool timing) {
    static WimsyCases cases;
    WimsyCasesOf(&cases, WIMSY_LEVEL_GAME, frames);
    const char *after[2u + WIMSY_JUDGED + GAME_TIME_CASES];
    size_t after_count = 0;
    after[after_count++] = cases.frames_name;
    for (uint32_t j = 0; j < cases.judged_count; ++j) {
        after[after_count++] = cases.judged_names[j];
    }
    for (uint32_t i = 0; timing && i < GAME_TIME_CASES; ++i) {
        after[after_count++] = cases.times[i];
    }
    const char *depends = NULL;
    char why[400] = "";
    uint8_t *kept[WIMSY_JUDGED] = { NULL };
    uint8_t *expected = NULL, *verdicts = NULL;
    if (!ReportStart(SUITE, cases.bring_up)) {
        depends = "the level's bring-up did not run, so neither did its frames";
    } else if (NvnGameScreenUp()) {
        ReportSkip(SUITE, cases.bring_up, REPORT_REASON_UNAVAILABLE,
                   "the mod's screens are up on its window, and the level presents on a window "
                   "of its own there: it runs in a quick run from the mode file");
        depends = "the level did not come up, so its frames did not run";
    } else {
        bool up = Up(why, sizeof(why));
        for (uint32_t j = 0; j < cases.judged_count && up; ++j) {
            kept[j] = (uint8_t *)malloc(WIMSY_IMAGE_BYTES);
            up = kept[j] != NULL;
        }
        expected = up ? (uint8_t *)malloc(WIMSY_IMAGE_BYTES) : NULL;
        verdicts = up ? (uint8_t *)malloc(WIMSY_PIXELS) : NULL;
        if (up && (expected == NULL || verdicts == NULL)) {
            up = false;
        }
        if (!up && why[0] == '\0') {
            snprintf(why, sizeof(why), "no memory for the %u frames the judge keeps, %u bytes "
                     "each, and its own",
                     (unsigned)cases.judged_count, (unsigned)WIMSY_IMAGE_BYTES);
        }
        CHECK_TRUE(SUITE, cases.bring_up, CHECK_NONE, up, "%s", why);
        if (!up) {
            depends = "the level did not come up, so its frames did not run";
        }
    }
    if (depends == NULL && !ReportStart(SUITE, cases.frames_name)) {
        --after_count;
        memmove(after, after + 1, after_count * sizeof(after[0]));
        depends = "the frames' case did not run, so there are no frames to judge";
    } else if (depends == NULL) {
        memset(frame_work, 0, sizeof(frame_work));
        memset(recording_us, 0, sizeof(recording_us));
        memset(thread_us, 0, sizeof(thread_us));
        memset(waited_us, 0, sizeof(waited_us));
        memset(waited_counted_us, 0, sizeof(waited_counted_us));
        thread_result = 0u;
        const Ran ran = RunFrames(&cases, kept);
        char detail[400];
        snprintf(detail, sizeof(detail), "%u of %u frames were presented and %u of %u kept; %s",
                 (unsigned)ran.presented, (unsigned)frames, (unsigned)ran.copied,
                 (unsigned)cases.judged_count,
                 g_wimsy.failure[0] != '\0' ? g_wimsy.failure
                                            : "the graphics queue reported no fault");
        const bool whole = ran.presented == frames && ran.copied == cases.judged_count;
        ReportCase(SUITE, cases.frames_name, CHECK_NONE, whole, whole ? NULL : detail);
        if (whole) {
            for (uint32_t j = 0; j < cases.judged_count; ++j) {
                WimsyJudgeKept(&cases, j, kept[j], expected, verdicts);
            }
            if (timing) {
                const WimsyRunTimes times = {
                    .present_us = frame_us,
                    .main_us = main_us,
                    .render_us = render_us,
                    .recording_us = recording_us,
                    .work = frame_work,
                    .thread_result = thread_result,
                    .thread_us = thread_us,
                    .waited_us = waited_us,
                    .waited_counted_us = waited_counted_us,
                    .presented = ran.presented,
                    .copied = ran.copied,
                    .copy_longest = ran.copy_longest,
                    .scratch = scratch_us,
                };
                WimsyReportTimes(&cases, &times,
                                 "the mod's one thread works each frame out and then draws it, so "
                                 "the main thread's part and the render thread's follow each "
                                 "other rather than overlap");
            }
        } else {
            --after_count;
            memmove(after, after + 1, after_count * sizeof(after[0]));
            depends = "not every frame was presented and kept, so none is judged or timed";
        }
    }
    if (depends != NULL) {
        for (size_t i = 0; i < after_count; ++i) {
            ReportSkip(SUITE, after[i], REPORT_REASON_DEPENDS, depends);
        }
    }
    Close();
    for (uint32_t j = 0; j < WIMSY_JUDGED; ++j) {
        free(kept[j]);
    }
    free(expected);
    free(verdicts);
}

void RunWimsyNvn(uint32_t levels) {
    const MusicMade before = MusicMadeSoFar();
    const DemoRun run = DemoScriptRun();
    for (uint32_t level = 0; level < WIMSY_LEVELS; ++level) {
        if ((levels >> level & 1u) == 0u) {
            continue;
        }
        if (level == WIMSY_LEVEL_GAME) {
            RunGameLevel(run.frames, run.timing);
            continue;
        }
        char name[WIMSY_CASE_NAME_MAX];
        snprintf(name, sizeof(name),
                 "level %u, %s: a graphics device and a way to the display come up",
                 (unsigned)level, WimsyLevelName(level));
        ReportSkip(SUITE, name, REPORT_REASON_UNAVAILABLE,
                   "the level draws through deko3d, which the mod has not: in a game's process "
                   "only the game level draws, through the game's NVN");
    }
    if (levels != 0u) {
        MusicJudgeOff(SUITE, "while the levels ran", before);
    }
}
