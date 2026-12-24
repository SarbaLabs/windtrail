// SPDX-License-Identifier: GPL-3.0-or-later
#version 140

// xy: global device position, zw: segment length and distance from the tail.
in vec4 position;
in vec2 texcoord;
out vec4 segment;
uniform vec2 origin;
uniform float pixelToClip;

void main()
{
    segment = vec4(texcoord, position.zw);
    gl_Position = vec4((position.xy - origin) * pixelToClip - 1.0, 0.0, 1.0);
}
