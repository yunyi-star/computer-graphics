#version 330 core

out vec4 FragColor;
in vec2 vUV;

uniform sampler2D uSceneTex;
uniform float uTime;
uniform int uVhsEnabled;
uniform vec2 uResolution;

float hash12(vec2 p)
{
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

// Smooth ACES-inspired filmic tonemapping for soft fluorescent highlight roll-off
vec3 acesToneMap(vec3 x)
{
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main()
{
    vec2 uv = vUV;
    vec3 hdrColor;

    if (uVhsEnabled != 0) {
        // Ultra-subtle edge-only camcorder chromatic aberration (low-horror found-footage aesthetic)
        vec2 centered = uv - 0.5;
        float r2 = dot(centered, centered);
        vec2 caOffset = centered * r2 * 0.0055;

        // Very faint micro-tracking ripple (gentle, never jarring)
        float trackLine = sin(uv.y * 42.0 + uTime * 1.6) * sin(uv.y * 7.0 - uTime * 0.45);
        float microShift = smoothstep(0.92, 1.0, trackLine) * 0.0009;
        vec2 uvSample = vec2(clamp(uv.x + microShift, 0.001, 0.999), uv.y);

        float r = texture(uSceneTex, clamp(uvSample + caOffset, 0.001, 0.999)).r;
        float g = texture(uSceneTex, uvSample).g;
        float b = texture(uSceneTex, clamp(uvSample - caOffset, 0.001, 0.999)).b;
        hdrColor = vec3(r, g, b);
    } else {
        hdrColor = texture(uSceneTex, uv).rgb;
    }

    // Exposure + filmic tone mapping + sRGB gamma
    vec3 col = acesToneMap(hdrColor * 1.15);
    col = pow(col, vec3(1.0 / 2.2));

    if (uVhsEnabled != 0) {
        // Subtle vintage VHS color grading (very mild shadow lift & slight desaturated eerie tone)
        float luma = dot(col, vec3(0.299, 0.587, 0.114));
        col = mix(vec3(luma), col, 0.90);

        // Gentle CRT/VHS horizontal scanlines
        float scan = 0.972 + 0.028 * sin(uv.y * uResolution.y * 1.5707);
        col *= scan;

        // Fine low-light sensor grain (stronger in shadows, subtle in highlights)
        float grain = hash12(gl_FragCoord.xy + vec2(fract(uTime * 13.7) * 512.0, fract(uTime * 7.3) * 512.0)) - 0.5;
        float grainAmp = mix(0.036, 0.014, luma);
        col += grain * grainAmp;

        // Soft peripheral camcorder vignette (creates subtle low-horror tunnel focus)
        vec2 d = (uv - 0.5) * vec2(1.18, 1.05);
        float vig = smoothstep(0.95, 0.28, length(d));
        col *= mix(0.56, 1.0, vig);
    }

    FragColor = vec4(clamp(col, 0.0, 1.0), 1.0);
}
