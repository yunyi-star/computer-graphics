#version 330 core

layout (location = 0) in vec2 aPosPx;
layout (location = 1) in vec4 aColor;

uniform vec2 uScreenSize;

out vec4 vColor;

void main()
{
    vColor = aColor;
    vec2 ndc;
    ndc.x = (aPosPx.x / uScreenSize.x) * 2.0 - 1.0;
    ndc.y = 1.0 - (aPosPx.y / uScreenSize.y) * 2.0;
    gl_Position = vec4(ndc, 0.0, 1.0);
}
