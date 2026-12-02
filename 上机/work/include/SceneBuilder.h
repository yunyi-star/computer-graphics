#pragma once

#include "MazeGenerator.h"
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <vector>

namespace Backrooms {

struct SceneVertex {
    glm::vec3 pos;
    glm::vec3 normal;
    glm::vec2 uv;
    float materialId;
    float ao;
    float dampness;
    float extra;
};

struct SceneMesh {
    GLuint vao = 0;
    GLuint vbo = 0;
    GLsizei vertexCount = 0;

    void destroy() {
        if (vbo) { glDeleteBuffers(1, &vbo); vbo = 0; }
        if (vao) { glDeleteVertexArrays(1, &vao); vao = 0; }
        vertexCount = 0;
    }
};

class SceneBuilder {
public:
    // Shared deterministic low-horror gentle ballast flicker (matches scene.frag)
    static float computeFlicker(float timeSec, float phase);

    // Build complete procedural 3D vertex buffer from a MazeLayout
    static std::vector<SceneVertex> buildVertices(const MazeLayout& layout);

    // Upload vertices to GPU VAO/VBO
    static SceneMesh uploadMesh(const std::vector<SceneVertex>& verts);
};

} // namespace Backrooms
