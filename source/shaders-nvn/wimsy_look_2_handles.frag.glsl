// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// wimsy_look_2.frag through a game's NVN (mod/wimsy_nvn.c), as docs/NvnLayer.md's two rules have it: the
// drawing's texture read by its handle in the stage's table NVN's driver keeps, slot 0's at 0x20,
// and the light at binding 1, NVN's uniform buffer slot 0. Built with deko3d's layout (mod.mk).

#version 460
#extension GL_ARB_bindless_texture : require

layout (location = 0) in vec3 inNormal;
layout (location = 1) flat in vec4 inColor;

layout (location = 0) out vec4 outColor;

layout (std140, binding = 0) uniform Handles
{
    uvec4 lead[2];
    uvec4 pair[8];
} handles;

layout (std140, binding = 1) uniform Light
{
    vec4 light;
    vec4 shade;
} l;

void main()
{
    float facing = max(dot(normalize(inNormal), l.light.xyz), 0.0);
    vec3 drawing =
        texelFetch(sampler2D(handles.pair[0].xy), ivec2(int(inColor.a + 0.5), 0), 0).rgb;
    outColor = vec4(inColor.rgb * (l.shade.x + l.shade.y * facing) + l.shade.z * 3.0, 1.0);
    outColor.rgb *= drawing;
}
