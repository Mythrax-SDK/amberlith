// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// texture.frag through a game's NVN (mod/wimsy_nvn.c): the texture read by its handle in the
// stage's table NVN's driver keeps, slot 0's at 0x20, as docs/NvnLayer.md's two rules have it
// ("What a shader may use"). Built with deko3d's layout (mod.mk), where the block at binding 0
// is that table.

#version 460
#extension GL_ARB_bindless_texture : require

layout (location = 0) in vec2 inUv;
layout (location = 1) flat in vec4 inColor;

layout (location = 0) out vec4 outColor;

layout (std140, binding = 0) uniform Handles
{
    uvec4 lead[2];
    uvec4 pair[8];
} handles;

void main()
{
    outColor = texture(sampler2D(handles.pair[0].xy), inUv);
}
