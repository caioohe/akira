// SPDX-License-Identifier: GPL-3.0-or-later
#version 460

layout (location = 0) in vec2 vTexCoord;
layout (location = 0) out vec4 outColor;
layout (binding = 0) uniform sampler2D currentReal;
layout (binding = 1) uniform sampler2D previousReal;
layout (binding = 2) uniform sampler2D generatedFrame;

// All thresholds are in 8-bit RGB code values, in the decoded history images.
// Max channel distance also protects colored glyphs with similar luminance.
float distanceCode(vec3 a, vec3 b)
{
    vec3 d = abs(a - b);
    return 255.0 * max(d.r, max(d.g, d.b));
}

float stable(float change)
{
    return 1.0 - smoothstep(3.0, 10.0, change);
}

float edgeConfidence(vec2 uv, vec3 current, vec3 previous)
{
    vec3 cn = textureLod(currentReal, uv, 0.0).rgb;
    vec3 pn = textureLod(previousReal, uv, 0.0).rgb;
    float contrast = min(distanceCode(current, cn), distanceCode(previous, pn));
    // Require contrast at the same screen-space location in BOTH originals.
    return stable(distanceCode(cn, pn)) * smoothstep(16.0, 40.0, contrast);
}

void main()
{
    vec3 current = textureLod(currentReal, vTexCoord, 0.0).rgb;
    vec3 previous = textureLod(previousReal, vTexCoord, 0.0).rgb;
    vec4 generated = textureLod(generatedFrame, vTexCoord, 0.0);
    float agreement = stable(distanceCode(current, previous));
    float difference = min(distanceCode(current, generated.rgb), distanceCode(previous, generated.rgb));
    float repair = agreement * smoothstep(5.0, 22.0, difference);
    // Avoid replacing legitimate motion across a uniform, stationary background.
    // Only search neighbors when the generated pixel actually disagrees.
    if (repair > 0.0)
    {
        vec2 pixel = 1.0 / vec2(textureSize(currentReal, 0));
        float edge = edgeConfidence(vTexCoord + vec2(pixel.x, 0.0), current, previous);
        if (edge < 1.0) edge = max(edge, edgeConfidence(vTexCoord - vec2(pixel.x, 0.0), current, previous));
        if (edge < 1.0) edge = max(edge, edgeConfidence(vTexCoord + vec2(0.0, pixel.y), current, previous));
        if (edge < 1.0) edge = max(edge, edgeConfidence(vTexCoord - vec2(0.0, pixel.y), current, previous));
        repair *= edge;
    }
    outColor = vec4(mix(generated.rgb, current, repair), generated.a);
}
