#version 330 core

out vec4 FragColor;

in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;
in float vMatId;
in float vAO;
in float vDamp;
in float vExtra;

#define MAX_LIGHTS 16

uniform sampler2D uWallpaperTex;
uniform sampler2D uCarpetTex;
uniform sampler2D uCeilingTex;
uniform sampler2D uNoiseTex;

uniform vec3 uViewPos;
uniform vec3 uCamFront;
uniform vec3 uCamRight;
uniform float uTime;

uniform int  uLightCount;
uniform vec3 uLightPos[MAX_LIGHTS];
uniform vec3 uLightColor[MAX_LIGHTS];
uniform vec3 uLightNormal[MAX_LIGHTS];

uniform int   uFlashlightOn;
uniform vec3  uFogColor;
uniform float uFogDensity;

// Shared gentle low-horror ballast flicker (matches SceneBuilder::computeFlicker)
// Strictly bounded [0.42, 1.05] — no harsh strobing or full-screen flashes.
float computeFlicker(float t, float phase)
{
    float slow = 0.88 + 0.10 * sin(t * 2.3 + phase);
    float hum  = 0.04 * sin(t * 17.0 + phase * 3.1);
    float dipWave = sin(t * 0.73 + phase * 1.7) * sin(t * 1.91 + phase * 0.5);
    float dip = smoothstep(0.68, 0.96, dipWave) * 0.42;
    return clamp(slow + hum - dip, 0.42, 1.05);
}

float hash21(vec2 p)
{
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

void main()
{
    vec3 N = normalize(vNormal);
    vec3 V = normalize(uViewPos - vWorldPos);
    float viewDist = length(uViewPos - vWorldPos);

    // World-space multi-scale procedural grime & stain samples (no tiling artifacts)
    vec2 wCoordXZ = vWorldPos.xz * 0.11;
    vec2 wCoordWall = vec2(vWorldPos.x + vWorldPos.z, vWorldPos.y * 0.85) * 0.16;
    vec4 stainXZ   = texture(uNoiseTex, wCoordXZ);
    vec4 stainWall = texture(uNoiseTex, wCoordWall);
    vec4 fineNoise = texture(uNoiseTex, (vWorldPos.xz + vec2(vWorldPos.y)) * 0.55);

    vec3 albedo = vec3(0.7);
    vec3 emissive = vec3(0.0);
    float specStrength = 0.08;
    float shininess = 24.0;

    int matGroup = int(floor(vMatId + 0.05));

    if (matGroup == 0) {
        // 0: Classic Backrooms Yellow Wallpaper + creeping damp/mold stain gradients
        vec4 wp = texture(uWallpaperTex, vUV);
        albedo = wp.rgb;

        // Creeping moisture & subtle mold discoloration driven by vDamp + world noise
        float moldNoise = stainWall.r * 0.65 + stainWall.g * 0.35;
        float stainMask = smoothstep(0.32, 0.78, moldNoise * vDamp * 1.35);
        vec3 dampTint = mix(vec3(0.56, 0.54, 0.34), vec3(0.34, 0.38, 0.28), stainWall.g);
        albedo = mix(albedo, albedo * dampTint * 1.15, stainMask * 0.62);

        // Subtle vertical water trickle streaks in damp sectors
        float streak = smoothstep(0.68, 0.88, texture(uNoiseTex, vec2((vWorldPos.x + vWorldPos.z) * 0.9, vWorldPos.y * 0.12)).g);
        albedo *= (1.0 - streak * vDamp * 0.18);

        specStrength = mix(0.05, 0.16, stainMask);
        shininess = mix(18.0, 42.0, stainMask);
    }
    else if (matGroup == 1) {
        // 1: Damp Looped Office Carpet + wet dark patches with glossy sheen
        vec4 cp = texture(uCarpetTex, vUV);
        albedo = cp.rgb;

        // Large damp water-soaked carpet patches (stronger in Lower Damp sector)
        float puddleField = stainXZ.r * 0.70 + stainXZ.g * 0.30;
        float wetMask = smoothstep(0.46, 0.76, puddleField + vDamp * 0.32);

        // Wet carpet turns noticeably darker & slightly olive-brown, with subtle specular sheen
        albedo = mix(albedo, albedo * vec3(0.50, 0.52, 0.44), wetMask * 0.68);
        albedo *= (0.92 + 0.16 * fineNoise.b);

        specStrength = mix(0.04, 0.36, wetMask);
        shininess = mix(12.0, 56.0, wetMask);
    }
    else if (matGroup == 2) {
        // 2: Suspended Acoustic Drop-Ceiling Tiles + yellowed water-ring stains
        vec4 ct = texture(uCeilingTex, vUV);
        albedo = ct.rgb;

        // Irregular water-leakage rings on acoustic tiles
        float leak = smoothstep(0.55, 0.80, stainXZ.r + vDamp * 0.25);
        float ringEdge = smoothstep(0.52, 0.60, stainXZ.r + vDamp * 0.25) - smoothstep(0.60, 0.72, stainXZ.r + vDamp * 0.25);
        albedo = mix(albedo, albedo * vec3(0.74, 0.66, 0.44), leak * 0.55);
        albedo *= (1.0 - ringEdge * 0.22);

        specStrength = 0.05;
        shininess = 16.0;
    }
    else if (matGroup == 3) {
        // 3: Vinyl/Wood Baseboard & Crown Trim (dark aged brown-olive)
        float scuff = fineNoise.g;
        albedo = vec3(0.24, 0.20, 0.13) * (0.85 + 0.25 * scuff);
        albedo = mix(albedo, vec3(0.16, 0.17, 0.13), vDamp * 0.45);
        specStrength = 0.22;
        shininess = 36.0;
    }
    else if (matGroup == 4) {
        // 4.x: Recessed Ceiling Fluorescent Acrylic Diffuser Panel
        // Twin internal fluorescent tubes along X (at vUV.y = 0.28 and 0.72)
        float tube1 = exp(-pow((vUV.y - 0.28) * 6.0, 2.0));
        float tube2 = exp(-pow((vUV.y - 0.72) * 6.0, 2.0));
        float endFade = smoothstep(0.0, 0.14, vUV.x) * smoothstep(1.0, 0.86, vUV.x);
        float edgeVignette = smoothstep(0.0, 0.10, vUV.y) * smoothstep(1.0, 0.90, vUV.y);
        float hotSpot = (0.48 + 0.52 * clamp(tube1 + tube2, 0.0, 1.0)) * (0.65 + 0.35 * endFade) * (0.75 + 0.25 * edgeVignette);

        // Subtle procedural acrylic prism ribs + dust specks trapped inside cover
        float prism = 0.96 + 0.04 * sin(vUV.x * 160.0) * sin(vUV.y * 80.0);
        float dust = smoothstep(0.72, 0.92, texture(uNoiseTex, vUV * 3.5 + vec2(vExtra * 0.17)).b) * 0.18;

        int sub = int(floor((vMatId - 4.0) * 5.0 + 0.5)); // 0:Warm, 1:Flicker, 2:Dead, 3:LowerCool, 4:Beacon
        if (sub == 2) {
            // Dead dark fixture
            albedo = vec3(0.32, 0.31, 0.26) * (0.85 - dust);
            emissive = vec3(0.0);
            specStrength = 0.32;
            shininess = 48.0;
        } else {
            vec3 panelColor = vec3(1.00, 0.96, 0.82);
            float power = 2.05;
            if (sub == 1) {
                float fl = computeFlicker(uTime, vExtra);
                panelColor = mix(vec3(0.96, 0.89, 0.66), vec3(1.00, 0.95, 0.78), fl);
                power = 1.95 * fl;
            } else if (sub == 3) {
                panelColor = vec3(0.82, 0.98, 0.86);
                power = 1.85;
            } else if (sub == 4) {
                float pulse = 0.86 + 0.14 * sin(uTime * 1.4 + vExtra);
                panelColor = vec3(0.24, 1.00, 0.74);
                power = 2.35 * pulse;
            }
            albedo = panelColor * 0.5;
            emissive = panelColor * power * hotSpot * prism * (1.0 - dust);
            specStrength = 0.25;
            shininess = 48.0;
        }
    }
    else if (matGroup == 5) {
        // 5: Brushed/Oxidized Aluminum (troffer frame, breaker box, conduit pipes)
        float brush = texture(uNoiseTex, vUV * vec2(2.0, 12.0)).b;
        albedo = vec3(0.46, 0.47, 0.44) * (0.82 + 0.26 * brush);
        albedo = mix(albedo, vec3(0.34, 0.32, 0.26), vDamp * 0.35);
        specStrength = 0.48;
        shininess = 64.0;
    }
    else if (matGroup == 6) {
        // 6: Sealed False Dark Door (aged matte wood/painted steel with subtle vertical grain)
        float grain = texture(uNoiseTex, vec2(vUV.x * 6.0, vUV.y * 0.8)).g;
        albedo = vec3(0.18, 0.15, 0.11) * (0.82 + 0.30 * grain);
        specStrength = 0.16;
        shininess = 28.0;
    }
    else if (matGroup == 7) {
        // 7: Dark Painted Metallic Observation Vent Louvers
        albedo = vec3(0.16, 0.17, 0.16) * (0.88 + 0.20 * fineNoise.b);
        specStrength = 0.34;
        shininess = 44.0;
    }
    else if (matGroup == 8) {
        // 8: Backlit Overhead Corridor Ramp Indicator Sign (procedural directional chevron + border!)
        bool isUp = (vExtra > 0.5);
        vec3 bgCol   = isUp ? vec3(0.16, 0.10, 0.03) : vec3(0.03, 0.14, 0.11);
        vec3 glowCol = isUp ? vec3(1.00, 0.72, 0.22) : vec3(0.22, 0.96, 0.68);

        // Border frame
        float bx = min(vUV.x, 1.0 - vUV.x);
        float by = min(vUV.y, 1.0 - vUV.y);
        float border = 1.0 - smoothstep(0.04, 0.08, min(bx, by));

        // 3 repeating directional chevron bars across the sign
        float cx = fract(vUV.x * 3.0) - 0.5;
        float cy = (vUV.y - 0.5) * 2.0; // [-1, 1]
        float dirSign = isUp ? 1.0 : -1.0;
        float chevronDist = abs((cy * dirSign) + abs(cx) * 1.45 - 0.18);
        float chevron = 1.0 - smoothstep(0.10, 0.18, chevronDist);
        chevron *= step(0.10, vUV.x) * step(vUV.x, 0.90);

        float scan = 0.92 + 0.08 * sin(vUV.y * 70.0);
        float pattern = clamp(border * 0.75 + chevron, 0.0, 1.0);
        albedo = bgCol;
        emissive = mix(bgCol * 0.8, glowCol * 1.85, pattern) * scan;
    }
    else if (matGroup == 9) {
        // 9: Unreachable Dark Parallel Shaft behind Observation Vent Louvers
        // Subtle parallax shift based on viewing direction evokes depth beyond the wall!
        float parallax = dot(V, normalize(cross(N, vec3(0.0, 1.0, 0.0)))) * 0.22;
        vec2 uvShift = vUV + vec2(parallax, 0.0);
        float slitGlow = exp(-pow((uvShift.x - 0.52) * 7.0, 2.0)) * smoothstep(0.15, 0.85, uvShift.y);
        float flicker = 0.75 + 0.25 * sin(uTime * 1.7 + vExtra);
        albedo = vec3(0.015, 0.018, 0.016);
        emissive = vec3(0.14, 0.28, 0.24) * slitGlow * flicker * 0.85;
    }

    // --- LIGHTING ACCUMULATION ---
    // Low baseline ambient (softly tinted by zone elevation so shadows between fluorescents feel eerie)
    float lowerBlend = smoothstep(-0.2, -1.6, vWorldPos.y);
    vec3 ambientTint = mix(vec3(0.068, 0.062, 0.038), vec3(0.034, 0.052, 0.044), lowerBlend);
    vec3 lighting = albedo * ambientTint * vAO;

    // Accumulate closest ceiling fluorescent point/area-shaped lights with inverse-quadratic attenuation
    for (int i = 0; i < uLightCount && i < MAX_LIGHTS; ++i) {
        vec3 toLight = uLightPos[i] - vWorldPos;
        float dist = length(toLight);
        if (dist > 20.0) continue;

        vec3 L = toLight / max(dist, 0.001);

        // Pronounced inverse-quadratic distance attenuation for clear light pools & shadowy gaps
        float atten = 1.0 / (1.0 + 0.22 * dist + 0.115 * dist * dist);

        // Recessed ceiling troffer emission lobe (stronger downward into corridor)
        float emitCos = dot(-L, normalize(uLightNormal[i]));
        float emitWeight = mix(0.20, 1.0, smoothstep(-0.10, 0.58, emitCos));

        // Direct Lambertian + soft enclosed-corridor interreflection wrap
        float ndotl = max(dot(N, L), 0.0);
        float wrapBounce = (dot(N, L) * 0.5 + 0.5) * 0.11;

        // Blinn-Phong specular
        vec3 H = normalize(L + V);
        float spec = pow(max(dot(N, H), 0.0), shininess) * specStrength * step(0.001, ndotl);

        // Subtle contact AO modulates indirect bounce more strongly than direct light
        float aoDirect = mix(0.58, 1.0, vAO);
        vec3 contrib = (albedo * (ndotl * aoDirect + wrapBounce * vAO) + vec3(spec))
                     * uLightColor[i] * atten * emitWeight;
        lighting += contrib;
    }

    // Optional handheld emergency flashlight (toggled by F key)
    if (uFlashlightOn != 0) {
        vec3 flashPos = uViewPos + uCamRight * 0.14 - vec3(0.0, 0.12, 0.0);
        vec3 toFlash = flashPos - vWorldPos;
        float fDist = length(toFlash);
        vec3 fL = toFlash / max(fDist, 0.001);

        float theta = dot(-fL, normalize(uCamFront));
        float innerCut = 0.962; // ~15.8 deg
        float outerCut = 0.865; // ~30.1 deg
        float cone = clamp((theta - outerCut) / (innerCut - outerCut), 0.0, 1.0);
        cone = cone * cone * (3.0 - 2.0 * cone);

        float fAtten = 1.0 / (1.0 + 0.09 * fDist + 0.032 * fDist * fDist);
        float fNdotL = max(dot(N, fL), 0.0);
        vec3 fH = normalize(fL + V);
        float fSpec = pow(max(dot(N, fH), 0.0), shininess) * specStrength * 1.6;

        vec3 flashColor = vec3(1.00, 0.94, 0.78) * 2.45;
        lighting += (albedo * fNdotL + vec3(fSpec)) * flashColor * cone * fAtten * mix(0.68, 1.0, vAO);
    }

    vec3 color = lighting + emissive;

    // --- EXPONENTIAL-SQUARED ATMOSPHERIC FOG ---
    float fogArg = viewDist * uFogDensity;
    float fogFactor = clamp(1.0 - exp(-(fogArg * fogArg)), 0.0, 0.965);

    // Distant emissive fluorescent lights faintly bleed through thick haze for depth!
    float emissivePunch = clamp(length(emissive) * 0.20, 0.0, 0.35);
    color = mix(color, uFogColor, fogFactor * (1.0 - emissivePunch));

    FragColor = vec4(color, 1.0);
}
