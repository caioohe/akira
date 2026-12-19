// SPDX-License-Identifier: GPL-3.0-or-later
#version 460

layout (location = 0) in vec2 vTexCoord;
layout (location = 0) out vec4 outColor;
layout (binding = 0) uniform sampler2D currentReal;
layout (binding = 1) uniform sampler2D previousReal;
layout (binding = 2) uniform sampler2D generatedFrame;
layout (binding = 0, std140) uniform ProtectionMode {
    vec4 mode; // camera center x (-1 disables), HUD enable, reserved, reserved
};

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

// Only repair a reciprocal color leak across a stable edge. A moving
// foreground object can disagree with both endpoints beside a crisp line.
float edgeConfidence(vec2 uv, vec3 center, vec3 delta)
{
    vec3 cn = textureLod(currentReal, uv, 0.0).rgb;
    vec3 pn = textureLod(previousReal, uv, 0.0).rgb;
    vec3 edge = (cn + pn) * 0.5 - center;
    float contrast = distanceCode(edge, vec3(0.0));
    float confidence = stable(distanceCode(cn, pn)) * smoothstep(32.0, 64.0, contrast);
    if (confidence <= 0.0) return 0.0;

    vec3 other = (cn + pn) * 0.5 - textureLod(generatedFrame, uv, 0.0).rgb;
    float energy = dot(edge, edge);
    float a = dot(delta, edge) / energy;
    float b = dot(other, edge) / energy;
    // Reject one-sided changes, shifted/inverted edges and unrelated hues.
    float low = min(a, b);
    float high = max(a, b);
    float leak = smoothstep(0.04, 0.15, low) * (1.0 - smoothstep(0.50, 0.68, high));
    float residual = max(distanceCode(delta, a * edge), distanceCode(other, b * edge));
    return confidence * leak * (1.0 - smoothstep(5.0, 16.0, residual));
}

void main()
{
    vec3 current = textureLod(currentReal, vTexCoord, 0.0).rgb;
    vec4 generated = textureLod(generatedFrame, vTexCoord, 0.0);
    // Opt-in third-person anchor. Keep the newest real silhouette in the
    // core even when both endpoints differ. Feather only the outer ring.
    vec2 offset = (vTexCoord - vec2(mode.x, 0.49)) / vec2(0.095, 0.215);
    float anchor = 1.0 - smoothstep(1.0, 2.25, dot(offset, offset));
    if (mode.y < 0.5 || anchor >= 1.0)
    {
        outColor = vec4(mix(generated.rgb, current, anchor), generated.a);
        return;
    }
    vec3 previous = textureLod(previousReal, vTexCoord, 0.0).rgb;
    float agreement = stable(distanceCode(current, previous));
    float difference = min(distanceCode(current, generated.rgb), distanceCode(previous, generated.rgb));
    float repair = agreement * smoothstep(5.0, 22.0, difference);
    // Avoid replacing legitimate motion across a uniform, stationary background.
    // Only search neighbors when the generated pixel actually disagrees.
    if (repair > 0.0)
    {
        vec3 center = (previous + current) * 0.5;
        vec3 delta = generated.rgb - center;
        vec2 pixel = 1.0 / vec2(textureSize(currentReal, 0));
        float edge = edgeConfidence(vTexCoord + vec2(pixel.x, 0.0), center, delta);
        if (edge < 1.0) edge = max(edge, edgeConfidence(vTexCoord - vec2(pixel.x, 0.0), center, delta));
        if (edge < 1.0) edge = max(edge, edgeConfidence(vTexCoord + vec2(0.0, pixel.y), center, delta));
        if (edge < 1.0) edge = max(edge, edgeConfidence(vTexCoord - vec2(0.0, pixel.y), center, delta));
        // Limit even a false positive to half the discrepancy and at most
        // 32 code values. Use the midpoint to avoid favoring the next frame.
        float strength = repair * edge * min(0.5, 32.0 / max(1.0, distanceCode(center, generated.rgb)));
        generated.rgb = mix(generated.rgb, center, strength);
    }
    outColor = vec4(mix(generated.rgb, current, anchor), generated.a);
}
