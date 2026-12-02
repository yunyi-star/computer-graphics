#include "Minimap.h"

#include <algorithm>
#include <cmath>

namespace Backrooms {

namespace {

void pushRect(std::vector<MinimapVertex>& out, float x0, float y0, float x1, float y1, const glm::vec4& col) {
    out.push_back({{x0, y0}, col});
    out.push_back({{x1, y0}, col});
    out.push_back({{x1, y1}, col});
    out.push_back({{x0, y0}, col});
    out.push_back({{x1, y1}, col});
    out.push_back({{x0, y1}, col});
}

void pushTri(std::vector<MinimapVertex>& out,
             const glm::vec2& a, const glm::vec2& b, const glm::vec2& c,
             const glm::vec4& col) {
    out.push_back({a, col});
    out.push_back({b, col});
    out.push_back({c, col});
}

} // namespace

void Minimap::init() {
    destroy();
    glGenVertexArrays(1, &staticVao);
    glGenBuffers(1, &staticVbo);
    glBindVertexArray(staticVao);
    glBindBuffer(GL_ARRAY_BUFFER, staticVbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(MinimapVertex), (void*)offsetof(MinimapVertex, pos));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(MinimapVertex), (void*)offsetof(MinimapVertex, color));
    glBindVertexArray(0);

    glGenVertexArrays(1, &dynamicVao);
    glGenBuffers(1, &dynamicVbo);
    glBindVertexArray(dynamicVao);
    glBindBuffer(GL_ARRAY_BUFFER, dynamicVbo);
    glBufferData(GL_ARRAY_BUFFER, 4096 * sizeof(MinimapVertex), nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(MinimapVertex), (void*)offsetof(MinimapVertex, pos));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(MinimapVertex), (void*)offsetof(MinimapVertex, color));
    glBindVertexArray(0);
}

void Minimap::rebuildStatic(const MazeLayout& layout) {
    for (int z = 0; z < GRID_H; ++z)
        for (int x = 0; x < GRID_W; ++x)
            explored[z][x] = false;

    std::vector<MinimapVertex> v;
    v.reserve(GRID_W * GRID_H * 12);

    // Dark translucent background panel + crisp border
    pushRect(v, 0.0f, 0.0f, 1.0f, 1.0f, {0.04f, 0.045f, 0.038f, 0.84f});

    // Subtle border frame
    float b = 0.012f;
    glm::vec4 borderCol(0.68f, 0.62f, 0.36f, 0.72f);
    pushRect(v, 0.0f, 0.0f, 1.0f, b, borderCol);
    pushRect(v, 0.0f, 1.0f - b, 1.0f, 1.0f, borderCol);
    pushRect(v, 0.0f, 0.0f, b, 1.0f, borderCol);
    pushRect(v, 1.0f - b, 0.0f, 1.0f, 1.0f, borderCol);

    // Inner map padding
    float pad = 0.045f;
    float span = 1.0f - 2.0f * pad;
    float cw = span / float(GRID_W);
    float ch = span / float(GRID_H);

    // Draw all walkable cells color-coded by elevation/zone
    for (int gz = 0; gz < GRID_H; ++gz) {
        for (int gx = 0; gx < GRID_W; ++gx) {
            const Cell& c = layout.at(gx, gz);
            if (c.kind == CellKind::Solid) continue;

            // Map world Z+ downward on screen (standard north=-Z up, east=+X right)
            float x0 = pad + gx * cw;
            float y0 = pad + (GRID_H - 1 - gz) * ch;
            float x1 = x0 + cw;
            float y1 = y0 + ch;

            glm::vec4 col(0.55f, 0.50f, 0.30f, 0.82f);
            if (c.zone == ZoneType::MainLobby) {
                col = {0.72f, 0.65f, 0.38f, 0.90f};
            } else if (c.zone == ZoneType::RampDown) {
                col = {0.32f, 0.64f, 0.58f, 0.95f}; // Teal-cyan ramp down
            } else if (c.zone == ZoneType::RampUp) {
                col = {0.86f, 0.62f, 0.28f, 0.95f}; // Warm amber ramp up
            } else if (c.zone == ZoneType::LowerDamp) {
                col = {0.26f, 0.44f, 0.40f, 0.88f}; // Sunken damp slate-green
            } else if (c.zone == ZoneType::UpperMezzanine) {
                col = {0.76f, 0.64f, 0.44f, 0.88f}; // Upper pale sand
            } else if (c.zone == ZoneType::AnomalousAlcove) {
                col = {0.18f, 0.72f, 0.54f, 0.95f}; // Eerie emerald alcove
            } else if (c.zone == ZoneType::DimPocket) {
                col = {0.34f, 0.31f, 0.20f, 0.85f}; // Dim dark pocket
            }

            float inset = cw * 0.06f;
            pushRect(v, x0 + inset, y0 + inset, x1 - inset, y1 - inset, col);

            // Pillar marker inside cell
            if (c.hasPillar) {
                float pInset = cw * 0.28f;
                pushRect(v, x0 + pInset, y0 + pInset, x1 - pInset, y1 - pInset, {0.10f, 0.09f, 0.07f, 0.95f});
            }

            // Ramp directional chevron stripe
            if (c.kind == CellKind::Ramp) {
                float cx = 0.5f * (x0 + x1);
                float cy = 0.5f * (y0 + y1);
                float rx = float(c.rampDirX);
                float ry = float(-c.rampDirZ); // Z+ is downward in minimap Y
                float px = -ry, py = rx;
                float r = cw * 0.30f;
                glm::vec2 tip(cx + rx * r, cy + ry * r);
                glm::vec2 bL(cx - rx * r * 0.55f + px * r * 0.65f, cy - ry * r * 0.55f + py * r * 0.65f);
                glm::vec2 bR(cx - rx * r * 0.55f - px * r * 0.65f, cy - ry * r * 0.55f - py * r * 0.65f);
                pushTri(v, tip, bL, bR, {0.98f, 0.98f, 0.92f, 0.90f});
            }
        }
    }

    // Tiny light dots for active fluorescent fixtures
    for (const auto& lf : layout.lights) {
        if (lf.style == LightStyle::DeadFixture) continue;
        float cx = pad + (lf.gx + 0.5f) * cw;
        float cy = pad + (GRID_H - 1 - lf.gz + 0.5f) * ch;
        float r = cw * 0.14f;
        glm::vec4 lcol = (lf.style == LightStyle::AnomalousBeacon)
            ? glm::vec4(0.25f, 1.0f, 0.78f, 0.95f)
            : glm::vec4(1.0f, 0.96f, 0.72f, 0.55f);
        pushRect(v, cx - r, cy - r, cx + r, cy + r, lcol);
    }

    // Compact legend color chips along bottom edge inside frame (L-1 teal | L0 yellow | L+1 amber)
    float ly0 = 0.018f, ly1 = 0.036f;
    pushRect(v, 0.06f, ly0, 0.14f, ly1, {0.26f, 0.44f, 0.40f, 0.95f}); // Lower -1
    pushRect(v, 0.18f, ly0, 0.26f, ly1, {0.32f, 0.64f, 0.58f, 0.95f}); // Ramp down
    pushRect(v, 0.30f, ly0, 0.38f, ly1, {0.62f, 0.56f, 0.34f, 0.95f}); // Main 0
    pushRect(v, 0.42f, ly0, 0.50f, ly1, {0.86f, 0.62f, 0.28f, 0.95f}); // Ramp up
    pushRect(v, 0.54f, ly0, 0.62f, ly1, {0.76f, 0.64f, 0.44f, 0.95f}); // Upper +1
    pushRect(v, 0.66f, ly0, 0.74f, ly1, {0.18f, 0.72f, 0.54f, 0.95f}); // Beacon

    uploadStatic(v);
}

void Minimap::uploadStatic(const std::vector<MinimapVertex>& verts) {
    staticCount = static_cast<GLsizei>(verts.size());
    glBindBuffer(GL_ARRAY_BUFFER, staticVbo);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(verts.size() * sizeof(MinimapVertex)),
                 verts.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void Minimap::markExplored(float worldX, float worldZ) {
    int gx = static_cast<int>(std::floor(worldX / CELL_SIZE));
    int gz = static_cast<int>(std::floor(worldZ / CELL_SIZE));
    for (int dz = -1; dz <= 1; ++dz) {
        for (int dx = -1; dx <= 1; ++dx) {
            int nx = gx + dx, nz = gz + dz;
            if (nx >= 0 && nx < GRID_W && nz >= 0 && nz < GRID_H) {
                explored[nz][nx] = true;
            }
        }
    }
}

void Minimap::render(const Shader& shader,
                     int fbWidth, int fbHeight,
                     const glm::vec3& playerPos,
                     float playerYawDeg,
                     const MazeLayout& layout)
{
    if (fbWidth <= 0 || fbHeight <= 0) return;

    int mapSize = std::max(170, std::min(248, std::min(fbWidth, fbHeight) / 3));
    int margin = 18;
    int vx = fbWidth - mapSize - margin;
    int vy = fbHeight - mapSize - margin;

    glViewport(vx, vy, mapSize, mapSize);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    shader.use();

    // 1. Draw static architectural floorplan
    glBindVertexArray(staticVao);
    glDrawArrays(GL_TRIANGLES, 0, staticCount);

    // 2. Build dynamic overlay: explored breadcrumb highlight + player FOV cone + directional arrow
    std::vector<MinimapVertex> dyn;
    dyn.reserve(1024);

    float pad = 0.045f;
    float span = 1.0f - 2.0f * pad;
    float cw = span / float(GRID_W);
    float ch = span / float(GRID_H);

    // Highlight visited cells gently
    for (int gz = 0; gz < GRID_H; ++gz) {
        for (int gx = 0; gx < GRID_W; ++gx) {
            if (!explored[gz][gx] || !layout.isWalkable(gx, gz)) continue;
            float x0 = pad + gx * cw;
            float y0 = pad + (GRID_H - 1 - gz) * ch;
            pushRect(dyn, x0 + cw * 0.12f, y0 + ch * 0.12f,
                     x0 + cw * 0.88f, y0 + ch * 0.88f,
                     {1.0f, 0.96f, 0.72f, 0.16f});
        }
    }

    // Continuous player position on minimap
    float px = pad + (playerPos.x / (GRID_W * CELL_SIZE)) * span;
    float py = pad + (1.0f - playerPos.z / (GRID_H * CELL_SIZE)) * span;

    // Facing vector on minimap (world Front = (cos(yaw), sin(yaw)); minimap Y flips world Z!)
    float yawRad = playerYawDeg * 3.1415926535f / 180.0f;
    float fx = std::cos(yawRad);
    float fy = -std::sin(yawRad);
    float rx = -fy;
    float ry = fx;

    // Translucent view-direction FOV cone
    float coneLen = cw * 2.5f;
    float coneHalfW = cw * 1.45f;
    glm::vec2 pCenter(px, py);
    glm::vec2 coneL(px + fx * coneLen + rx * coneHalfW, py + fy * coneLen + ry * coneHalfW);
    glm::vec2 coneR(px + fx * coneLen - rx * coneHalfW, py + fy * coneLen - ry * coneHalfW);
    pushTri(dyn, pCenter, coneL, coneR, {1.0f, 0.95f, 0.65f, 0.30f});

    // Crisp red-amber directional player pointer chevron
    float ar = cw * 0.72f;
    glm::vec2 tip(px + fx * ar * 1.35f, py + fy * ar * 1.35f);
    glm::vec2 tailL(px - fx * ar * 0.75f + rx * ar * 0.80f, py - fy * ar * 0.75f + ry * ar * 0.80f);
    glm::vec2 tailR(px - fx * ar * 0.75f - rx * ar * 0.80f, py - fy * ar * 0.75f - ry * ar * 0.80f);

    // Dark outline behind marker for readability
    float arO = ar * 1.28f;
    glm::vec2 oTip(px + fx * arO * 1.35f, py + fy * arO * 1.35f);
    glm::vec2 oL(px - fx * arO * 0.75f + rx * arO * 0.80f, py - fy * arO * 0.75f + ry * arO * 0.80f);
    glm::vec2 oR(px - fx * arO * 0.75f - rx * arO * 0.80f, py - fy * arO * 0.75f - ry * arO * 0.80f);
    pushTri(dyn, oTip, oL, oR, {0.06f, 0.04f, 0.02f, 0.95f});
    pushTri(dyn, tip, tailL, tailR, {1.0f, 0.36f, 0.24f, 1.0f});

    // Upload & draw dynamic minimap primitives
    glBindVertexArray(dynamicVao);
    glBindBuffer(GL_ARRAY_BUFFER, dynamicVbo);
    if (dyn.size() > 4096) {
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(dyn.size() * sizeof(MinimapVertex)), dyn.data(), GL_DYNAMIC_DRAW);
    } else {
        glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(dyn.size() * sizeof(MinimapVertex)), dyn.data());
    }
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(dyn.size()));

    glBindVertexArray(0);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glViewport(0, 0, fbWidth, fbHeight);
}

void Minimap::destroy() {
    if (staticVbo)  { glDeleteBuffers(1, &staticVbo); staticVbo = 0; }
    if (staticVao)  { glDeleteVertexArrays(1, &staticVao); staticVao = 0; }
    if (dynamicVbo) { glDeleteBuffers(1, &dynamicVbo); dynamicVbo = 0; }
    if (dynamicVao) { glDeleteVertexArrays(1, &dynamicVao); dynamicVao = 0; }
    staticCount = 0;
}

} // namespace Backrooms
