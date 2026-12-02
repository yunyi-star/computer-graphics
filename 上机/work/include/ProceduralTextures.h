#pragma once

#include <glad/glad.h>

namespace Backrooms {

struct ProceduralTextureSet {
    GLuint wallpaperTex = 0;  // 512x512 Level 0 yellow patterned wallpaper
    GLuint carpetTex    = 0;  // 512x512 damp looped office carpet
    GLuint ceilingTex   = 0;  // 512x512 acoustic drop-ceiling tile grid
    GLuint noiseTex     = 0;  // 256x256 seamless multi-scale fBM / grime / grain LUT

    void generateAll();
    void destroyAll();
};

} // namespace Backrooms
