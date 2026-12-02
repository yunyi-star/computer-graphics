#pragma once

#include "Shader.h"
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <string>
#include <vector>

namespace Backrooms {

struct HudVertex {
    glm::vec2 posPx; // Screen pixels (origin top-left)
    glm::vec4 color;
};

// Pure procedural 5x7 bitmap HUD renderer (zero external font files!)
class HudRenderer {
public:
    void init();
    void begin(int fbWidth, int fbHeight);
    void drawRect(float x, float y, float w, float h, const glm::vec4& color);
    void drawText(float x, float y, float scale, const std::string& text, const glm::vec4& color);
    void flush(const Shader& shader);
    void destroy();

private:
    GLuint vao = 0;
    GLuint vbo = 0;
    size_t vboCapacity = 0;
    int width = 1280;
    int height = 720;
    std::vector<HudVertex> verts;
};

} // namespace Backrooms
