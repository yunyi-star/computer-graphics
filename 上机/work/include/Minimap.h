#pragma once

#include "MazeGenerator.h"
#include "Shader.h"
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <vector>

namespace Backrooms {

struct MinimapVertex {
    glm::vec2 pos;   // Normalized [0, 1] inside minimap quad
    glm::vec4 color; // RGBA
};

class Minimap {
public:
    void init();
    void rebuildStatic(const MazeLayout& layout);
    void markExplored(float worldX, float worldZ);
    void render(const Shader& shader,
                int fbWidth, int fbHeight,
                const glm::vec3& playerPos,
                float playerYawDeg,
                const MazeLayout& layout);
    void destroy();

private:
    GLuint staticVao = 0, staticVbo = 0;
    GLsizei staticCount = 0;

    GLuint dynamicVao = 0, dynamicVbo = 0;
    bool explored[GRID_H][GRID_W] = {};

    void uploadStatic(const std::vector<MinimapVertex>& verts);
};

} // namespace Backrooms
