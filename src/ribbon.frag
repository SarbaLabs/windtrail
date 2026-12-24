// SPDX-License-Identifier: GPL-3.0-or-later
#version 140

in vec4 segment;
out vec4 fragColor;
uniform float inverseLength;
uniform vec3 radii;
uniform vec4 halo;
uniform vec4 body;
uniform vec4 core;

void main()
{
    // Distance to a finite segment gives round caps and a continuous join.
    float along = clamp(segment.x, 0.0, segment.z);
    float d = length(vec2(segment.x - along, segment.y));
    float progress = (segment.w + along) * inverseLength;
    float t = min(1.0, progress / 0.55);
    vec3 width = radii * (t * (2.0 - t));

    // The transition spans roughly one physical pixel at every output scale.
    vec3 edge = vec3(max(0.7, width.x * 0.25), 0.7, 0.7);
    vec3 coverage = (1.0 - smoothstep(width - edge, width + edge, vec3(d))) * min(vec3(1.0), width * 2.0);
    vec4 color = halo * coverage.x;
    vec4 band = body * coverage.y;
    vec4 line = core * coverage.z;
    color = band + color * (1.0 - band.a);
    color = line + color * (1.0 - line.a);
    fragColor = color * smoothstep(0.0, 0.42, progress);
}
