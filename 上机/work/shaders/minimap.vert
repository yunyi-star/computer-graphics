#version 330 core

layout (location = 0) in vec2 aPos;   // [0, 1] normalized inside minimap viewport
layout (location = 1) in vec4 aColor;

out vec4 vColor;

void main()
{
    vColor = aColor;
    vec2 ndc = aPos * 2.0 - 1.0;
    gl_Position = vec4(ndc, 0.0, 1.0);
}
