#include "ProceduralTextures.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace Backrooms {

namespace {

inline float clamp01(float x) {
    return std::max(0.0f, std::min(1.0f, x));
}

inline uint8_t toByte(float x) {
    return static_cast<uint8_t>(clamp01(x) * 255.0f + 0.5f);
}

// Fast integer hash in [0, 1]
float hash2i(int x, int y, uint32_t seed) {
    uint32_t h = static_cast<uint32_t>(x) * 374761393u +
                 static_cast<uint32_t>(y) * 668265263u +
                 seed * 1442695041u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= (h >> 16);
    return static_cast<float>(h & 0x00FFFFFFu) / 16777215.0f;
}

// Seamless periodic value noise on a [0, period) torus
float tileValueNoise(float x, float y, int period, uint32_t seed) {
    float px = std::fmod(x, float(period));
    if (px < 0.0f) px += float(period);
    float py = std::fmod(y, float(period));
    if (py < 0.0f) py += float(period);

    int ix = static_cast<int>(std::floor(px));
    int iy = static_cast<int>(std::floor(py));
    float fx = px - float(ix);
    float fy = py - float(iy);

    // Quintic smoothstep for artifact-free derivatives
    float ux = fx * fx * fx * (fx * (fx * 6.0f - 15.0f) + 10.0f);
    float uy = fy * fy * fy * (fy * (fy * 6.0f - 15.0f) + 10.0f);

    int ix1 = (ix + 1) % period;
    int iy1 = (iy + 1) % period;

    float v00 = hash2i(ix,  iy,  seed);
    float v10 = hash2i(ix1, iy,  seed);
    float v01 = hash2i(ix,  iy1, seed);
    float v11 = hash2i(ix1, iy1, seed);

    float a = v00 + (v10 - v00) * ux;
    float b = v01 + (v11 - v01) * ux;
    return a + (b - a) * uy;
}

// Seamless periodic multi-octave fBM in [0, 1]
float tileFbm(float u, float v, int basePeriod, int octaves, uint32_t seed) {
    float sum = 0.0f;
    float amp = 0.5f;
    float norm = 0.0f;
    int period = basePeriod;
    for (int i = 0; i < octaves; ++i) {
        sum += amp * tileValueNoise(u * float(period), v * float(period), period, seed + i * 97u);
        norm += amp;
        amp *= 0.5f;
        period *= 2;
    }
    return sum / norm;
}

GLuint uploadRGBATexture(int w, int h, const std::vector<uint8_t>& data) {
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, 0);
    return tex;
}

// 1. Iconic Level 0 Backrooms yellow wallpaper:
//    Vertical pale ochre stripes + classic repeating arrow/diamond motif + subtle paper grain & seam.
GLuint createWallpaperTexture() {
    constexpr int W = 512, H = 512;
    std::vector<uint8_t> buf(W * H * 4);
    constexpr float PI = 3.1415926535f;

    for (int y = 0; y < H; ++y) {
        float v = float(y) / float(H);
        for (int x = 0; x < W; ++x) {
            float u = float(x) / float(W);

            // Base vintage yellow-ochre wallpaper tone
            float r = 0.78f, g = 0.71f, b = 0.42f;

            // Periodic vertical bands (6 stripes per tile)
            float stripePhase = u * 6.0f;
            float stripeFrac = stripePhase - std::floor(stripePhase);
            float broadStripe = 0.5f + 0.5f * std::cos(stripePhase * 2.0f * PI);
            // Thin pinstripe accent between broad bands
            float thinLine = std::exp(-std::pow((stripeFrac - 0.5f) * 28.0f, 2.0f));
            float edgeLine = std::exp(-std::pow((stripeFrac - 0.08f) * 40.0f, 2.0f))
                           + std::exp(-std::pow((stripeFrac - 0.92f) * 40.0f, 2.0f));

            // Iconic Backrooms chevron/arrow diamond motif centered in every other column
            int colIdx = static_cast<int>(std::floor(stripePhase));
            float motif = 0.0f;
            if (colIdx % 2 == 0) {
                float mx = (stripeFrac - 0.5f) * 2.0f; // [-1, 1]
                float rowPhase = v * 8.0f;
                float my = (rowPhase - std::floor(rowPhase)) * 2.0f - 1.0f; // [-1, 1]

                // Nested diamond + vertical stem arrow silhouette
                float dOuter = std::fabs(mx) * 1.35f + std::fabs(my) * 0.95f;
                float diamondRing = std::exp(-std::pow((dOuter - 0.58f) * 16.0f, 2.0f));
                float innerDot    = std::exp(-std::pow(dOuter * 5.0f, 2.0f));
                float stem        = std::exp(-std::pow(mx * 18.0f, 2.0f)) *
                                    (std::fabs(my) < 0.72f ? 1.0f : 0.0f);
                motif = clamp01(diamondRing * 0.85f + innerDot * 0.55f + stem * 0.40f);
            } else {
                // Alternate column subtle dotted vertical rib
                float mx = (stripeFrac - 0.5f) * 2.0f;
                float rowPhase = v * 16.0f;
                float my = (rowPhase - std::floor(rowPhase)) * 2.0f - 1.0f;
                float dot = std::exp(-(mx * mx * 45.0f + my * my * 18.0f));
                motif = dot * 0.45f;
            }

            // Paper fiber & aged yellowing noise
            float grain = tileFbm(u, v, 16, 4, 101u);
            float fine  = hash2i(x, y, 202u);
            float aging = tileFbm(u, v, 4, 3, 303u);

            // Subtle vertical wallpaper sheet seam at u ≈ 0
            float seamDist = std::min(u, 1.0f - u);
            float seam = std::exp(-std::pow(seamDist * 190.0f, 2.0f));

            // Combine tonal layers
            float shade = 1.0f
                + (broadStripe - 0.5f) * 0.06f
                - thinLine * 0.055f
                - edgeLine * 0.040f
                - motif * 0.13f
                + (grain - 0.5f) * 0.07f
                + (fine - 0.5f) * 0.03f
                - (aging - 0.5f) * 0.06f
                - seam * 0.16f;

            // Slight warmer brownish tint on motif and aging
            r = r * shade - motif * 0.025f;
            g = g * shade - motif * 0.040f - aging * 0.02f;
            b = b * shade - motif * 0.045f - aging * 0.03f;

            // Alpha stores micro-roughness/bump height for specular variation
            float roughness = clamp01(0.75f + (grain - 0.5f) * 0.25f - motif * 0.1f);

            size_t idx = (static_cast<size_t>(y) * W + x) * 4;
            buf[idx + 0] = toByte(r);
            buf[idx + 1] = toByte(g);
            buf[idx + 2] = toByte(b);
            buf[idx + 3] = toByte(roughness);
        }
    }
    return uploadRGBATexture(W, H, buf);
}

// 2. Damp office carpet texture:
//    Tightly woven looped fibers + directional tufting + subtle damp mottled patches.
GLuint createCarpetTexture() {
    constexpr int W = 512, H = 512;
    std::vector<uint8_t> buf(W * H * 4);
    constexpr float PI = 3.1415926535f;

    for (int y = 0; y < H; ++y) {
        float v = float(y) / float(H);
        for (int x = 0; x < W; ++x) {
            float u = float(x) / float(W);

            // Base dingy khaki-ochre carpet
            float r = 0.56f, g = 0.50f, b = 0.30f;

            // Fine carpet loop ribs (high-frequency periodic weave)
            float ribX = 0.5f + 0.5f * std::sin(u * 96.0f * 2.0f * PI);
            float ribY = 0.5f + 0.5f * std::sin(v * 64.0f * 2.0f * PI + ribX * 1.4f);
            float loop = 0.55f * ribX + 0.45f * ribY;

            // Multi-scale mottled fibers & foot-traffic wear
            float coarse = tileFbm(u, v, 4, 4, 401u);
            float med    = tileFbm(u, v, 16, 3, 502u);
            float micro  = hash2i(x, y, 603u);

            // Faint commercial carpet tile grid seam (2x2 tiles per texture)
            float gx = std::fmod(u * 2.0f, 1.0f);
            float gy = std::fmod(v * 2.0f, 1.0f);
            float tileSeam = std::exp(-std::pow(std::min(gx, 1.0f - gx) * 140.0f, 2.0f))
                           + std::exp(-std::pow(std::min(gy, 1.0f - gy) * 140.0f, 2.0f));

            float val = 0.90f
                + (loop - 0.5f) * 0.14f
                + (coarse - 0.5f) * 0.22f
                + (med - 0.5f) * 0.15f
                + (micro - 0.5f) * 0.11f
                - clamp01(tileSeam) * 0.12f;

            r = r * val;
            g = g * val * (0.98f + 0.03f * coarse);
            b = b * val * (0.95f + 0.05f * (1.0f - coarse));

            // Alpha stores loop micro-height (used for damp wetness contrast)
            float hVal = clamp01(0.5f + (loop - 0.5f) * 0.5f + (micro - 0.5f) * 0.3f);

            size_t idx = (static_cast<size_t>(y) * W + x) * 4;
            buf[idx + 0] = toByte(r);
            buf[idx + 1] = toByte(g);
            buf[idx + 2] = toByte(b);
            buf[idx + 3] = toByte(hVal);
        }
    }
    return uploadRGBATexture(W, H, buf);
}

// 3. Suspended acoustic drop-ceiling tile texture (1 tile per [0,1] UV):
//    Metal T-bar grid rails on edges + recessed shadow lip + porous acoustic pinhole speckles.
GLuint createCeilingTexture() {
    constexpr int W = 512, H = 512;
    std::vector<uint8_t> buf(W * H * 4);

    for (int y = 0; y < H; ++y) {
        float v = float(y) / float(H);
        for (int x = 0; x < W; ++x) {
            float u = float(x) / float(W);

            float dx = std::min(u, 1.0f - u);
            float dy = std::min(v, 1.0f - v);
            float edgeDist = std::min(dx, dy);

            float r, g, b, rough;
            if (edgeDist < 0.032f) {
                // T-bar suspended grid metal rail (off-white/grey painted aluminum)
                float bevel = clamp01(edgeDist / 0.032f);
                float c = 0.56f + 0.14f * bevel;
                r = c * 0.98f;
                g = c * 0.96f;
                b = c * 0.88f;
                rough = 0.42f;
            } else {
                // Acoustic mineral fiber tile
                float lipShadow = clamp01((edgeDist - 0.032f) / 0.028f);
                float baseNoise = tileFbm(u, v, 8, 4, 701u);
                float fineNoise = hash2i(x, y, 702u);

                // Hashed acoustic pinholes & fissures
                int cellX = x / 4;
                int cellY = y / 4;
                float pinholeHash = hash2i(cellX, cellY, 709u);
                float pinhole = 0.0f;
                if (pinholeHash > 0.84f) {
                    float lx = (x % 4) / 3.0f - 0.5f;
                    float ly = (y % 4) / 3.0f - 0.5f;
                    float d2 = lx * lx + ly * ly;
                    pinhole = std::exp(-d2 * 14.0f) * (pinholeHash > 0.93f ? 0.52f : 0.28f);
                }

                float tone = (0.76f + 0.14f * lipShadow)
                           + (baseNoise - 0.5f) * 0.09f
                           + (fineNoise - 0.5f) * 0.05f
                           - pinhole;

                r = tone * 0.96f;
                g = tone * 0.93f;
                b = tone * 0.78f; // Slightly nicotine-yellowed office acoustic tile
                rough = 0.88f;
            }

            size_t idx = (static_cast<size_t>(y) * W + x) * 4;
            buf[idx + 0] = toByte(r);
            buf[idx + 1] = toByte(g);
            buf[idx + 2] = toByte(b);
            buf[idx + 3] = toByte(rough);
        }
    }
    return uploadRGBATexture(W, H, buf);
}

// 4. Seamless multi-channel world-space fBM / stain / grain noise LUT
GLuint createNoiseTexture() {
    constexpr int W = 256, H = 256;
    std::vector<uint8_t> buf(W * H * 4);

    for (int y = 0; y < H; ++y) {
        float v = float(y) / float(H);
        for (int x = 0; x < W; ++x) {
            float u = float(x) / float(W);
            float nCoarse = tileFbm(u, v, 4, 4, 901u);   // R: large damp stain clouds
            float nMed    = tileFbm(u, v, 10, 4, 919u);  // G: mid-scale mold/streaks
            float nFine   = tileFbm(u, v, 24, 3, 937u);  // B: fine grime detail
            float nWhite  = hash2i(x, y, 971u);          // A: crisp white noise

            size_t idx = (static_cast<size_t>(y) * W + x) * 4;
            buf[idx + 0] = toByte(nCoarse);
            buf[idx + 1] = toByte(nMed);
            buf[idx + 2] = toByte(nFine);
            buf[idx + 3] = toByte(nWhite);
        }
    }
    return uploadRGBATexture(W, H, buf);
}

} // namespace

void ProceduralTextureSet::generateAll() {
    destroyAll();
    wallpaperTex = createWallpaperTexture();
    carpetTex    = createCarpetTexture();
    ceilingTex   = createCeilingTexture();
    noiseTex     = createNoiseTexture();
}

void ProceduralTextureSet::destroyAll() {
    if (wallpaperTex) { glDeleteTextures(1, &wallpaperTex); wallpaperTex = 0; }
    if (carpetTex)    { glDeleteTextures(1, &carpetTex);    carpetTex = 0; }
    if (ceilingTex)   { glDeleteTextures(1, &ceilingTex);   ceilingTex = 0; }
    if (noiseTex)     { glDeleteTextures(1, &noiseTex);     noiseTex = 0; }
}

} // namespace Backrooms
