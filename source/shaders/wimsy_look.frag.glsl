// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

// wimsy_lit.frag's light, times the texel of the model's drawing in a texture bound at each draw:
// the game level's material. The model's colour carries which drawing it is in its last word
// (wimsyref.h, WimsyInstance), and the texel of that drawing's texture there is white, so a model
// drawn with its own texture keeps its colour and one drawn with another texture does not.

#version 460

layout (location = 0) in vec3 inNormal;
layout (location = 1) flat in vec4 inColor;

layout (location = 0) out vec4 outColor;

layout (std140, binding = 0) uniform Light
{
    vec4 light;
    vec4 shade;
} l;

layout (binding = 0) uniform sampler2D look;

void main()
{
    float facing = max(dot(normalize(inNormal), l.light.xyz), 0.0);
    vec3 drawing = texelFetch(look, ivec2(int(inColor.a + 0.5), 0), 0).rgb;
    outColor = vec4(inColor.rgb * (l.shade.x + l.shade.y * facing), 1.0);
    outColor.rgb *= drawing;
}
