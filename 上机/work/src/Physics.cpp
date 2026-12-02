#include "Physics.h"

#include <algorithm>
#include <cmath>

namespace Backrooms {

namespace {

constexpr int DX[4] = { 1, -1, 0, 0 };
constexpr int DZ[4] = { 0, 0, 1, -1 };

void pushCircleOutOfAABB(float& px, float& pz, float r, const AABB2D& box) {
    float closestX = std::max(box.minX, std::min(px, box.maxX));
    float closestZ = std::max(box.minZ, std::min(pz, box.maxZ));

    float dx = px - closestX;
    float dz = pz - closestZ;
    float distSq = dx * dx + dz * dz;

    if (distSq < r * r) {
        if (distSq > 1e-8f) {
            float dist = std::sqrt(distSq);
            float overlap = r - dist;
            px += (dx / dist) * overlap;
            pz += (dz / dist) * overlap;
        } else {
            // Inside AABB: push out along shallowest axis
            float left   = px - box.minX;
            float right  = box.maxX - px;
            float bottom = pz - box.minZ;
            float top    = box.maxZ - pz;
            float minPen = std::min({left, right, bottom, top});
            if (minPen == left)        px = box.minX - r;
            else if (minPen == right)  px = box.maxX + r;
            else if (minPen == bottom) pz = box.minZ - r;
            else                       pz = box.maxZ + r;
        }
    }
}

bool resolveSubstep(float oldX, float oldZ, float& x, float& z, const MazeLayout& layout) {
    constexpr float R = Physics::PLAYER_RADIUS;

    int oldGx = static_cast<int>(std::floor(oldX / CELL_SIZE));
    int oldGz = static_cast<int>(std::floor(oldZ / CELL_SIZE));

    // Multiple relaxation passes prevent corner jitter when touching 2 walls + pillar
    for (int iter = 0; iter < 3; ++iter) {
        int gx = static_cast<int>(std::floor(x / CELL_SIZE));
        int gz = static_cast<int>(std::floor(z / CELL_SIZE));

        // 1. Push out of any solid cell in 3x3 neighborhood
        for (int nz = gz - 1; nz <= gz + 1; ++nz) {
            for (int nx = gx - 1; nx <= gx + 1; ++nx) {
                if (!layout.isWalkable(nx, nz)) {
                    AABB2D cellBox{
                        nx * CELL_SIZE, (nx + 1) * CELL_SIZE,
                        nz * CELL_SIZE, (nz + 1) * CELL_SIZE
                    };
                    pushCircleOutOfAABB(x, z, R, cellBox);
                }
            }
        }

        // 2. Enforce non-traversable edges of current cell (ramp sides & elevation steps)
        gx = static_cast<int>(std::floor(x / CELL_SIZE));
        gz = static_cast<int>(std::floor(z / CELL_SIZE));
        if (layout.isWalkable(gx, gz)) {
            float minX = gx * CELL_SIZE;
            float maxX = (gx + 1) * CELL_SIZE;
            float minZ = gz * CELL_SIZE;
            float maxZ = (gz + 1) * CELL_SIZE;

            if (!layout.canTraverseEdge(gx, gz, gx + 1, gz) && x > maxX - R) x = maxX - R;
            if (!layout.canTraverseEdge(gx, gz, gx - 1, gz) && x < minX + R) x = minX + R;
            if (!layout.canTraverseEdge(gx, gz, gx, gz + 1) && z > maxZ - R) z = maxZ - R;
            if (!layout.canTraverseEdge(gx, gz, gx, gz - 1) && z < minZ + R) z = minZ + R;
        }

        // 3. Push out of interior pillar/prop colliders
        for (const auto& box : layout.colliders) {
            pushCircleOutOfAABB(x, z, R, box);
        }
    }

    // 4. Final topological boundary safety check
    int newGx = static_cast<int>(std::floor(x / CELL_SIZE));
    int newGz = static_cast<int>(std::floor(z / CELL_SIZE));
    if (!layout.isWalkable(newGx, newGz)) return false;

    if (newGx != oldGx || newGz != oldGz) {
        int manhattan = std::abs(newGx - oldGx) + std::abs(newGz - oldGz);
        if (manhattan == 1) {
            if (!layout.canTraverseEdge(oldGx, oldGz, newGx, newGz)) return false;
        } else if (manhattan == 2) {
            // Diagonal cell crossing allowed ONLY if at least one L-path through shared corner is open
            bool pathA = layout.canTraverseEdge(oldGx, oldGz, newGx, oldGz) &&
                         layout.canTraverseEdge(newGx, oldGz, newGx, newGz);
            bool pathB = layout.canTraverseEdge(oldGx, oldGz, oldGx, newGz) &&
                         layout.canTraverseEdge(oldGx, newGz, newGx, newGz);
            if (!pathA && !pathB) return false;
        } else {
            return false;
        }
    }

    return true;
}

} // namespace

bool Physics::isPositionValid(float x, float z, const MazeLayout& layout) {
    int gx = static_cast<int>(std::floor(x / CELL_SIZE));
    int gz = static_cast<int>(std::floor(z / CELL_SIZE));
    if (!layout.isWalkable(gx, gz)) return false;

    const float R = PLAYER_RADIUS - 0.01f;
    float minX = gx * CELL_SIZE;
    float maxX = (gx + 1) * CELL_SIZE;
    float minZ = gz * CELL_SIZE;
    float maxZ = (gz + 1) * CELL_SIZE;

    if (!layout.canTraverseEdge(gx, gz, gx + 1, gz) && x > maxX - R) return false;
    if (!layout.canTraverseEdge(gx, gz, gx - 1, gz) && x < minX + R) return false;
    if (!layout.canTraverseEdge(gx, gz, gx, gz + 1) && z > maxZ - R) return false;
    if (!layout.canTraverseEdge(gx, gz, gx, gz - 1) && z < minZ + R) return false;

    for (const auto& box : layout.colliders) {
        float cx = std::max(box.minX, std::min(x, box.maxX));
        float cz = std::max(box.minZ, std::min(z, box.maxZ));
        float dx = x - cx, dz = z - cz;
        if (dx * dx + dz * dz < R * R) return false;
    }
    return true;
}

glm::vec3 Physics::movePlayer(const glm::vec3& currentPos,
                              const glm::vec2& desiredDeltaXZ,
                              const MazeLayout& layout)
{
    float x = currentPos.x;
    float z = currentPos.z;

    float totalDist = glm::length(desiredDeltaXZ);
    if (totalDist > 1e-6f) {
        int steps = std::max(1, static_cast<int>(std::ceil(totalDist / MAX_SUBSTEP)));
        steps = std::min(steps, 16);
        glm::vec2 step = desiredDeltaXZ / static_cast<float>(steps);

        for (int s = 0; s < steps; ++s) {
            float prevX = x, prevZ = z;
            float candX = x + step.x;
            float candZ = z + step.y;

            if (resolveSubstep(prevX, prevZ, candX, candZ, layout)) {
                x = candX;
                z = candZ;
            } else {
                // Graceful axis-separated slide fallback
                float tx = prevX + step.x, tz = prevZ;
                if (resolveSubstep(prevX, prevZ, tx, tz, layout)) {
                    x = tx; z = tz;
                }
                float ux = x, uz = z + step.y;
                if (resolveSubstep(x, z, ux, uz, layout)) {
                    x = ux; z = uz;
                }
            }
        }
    }

    float floorY = layout.getFloorHeight(x, z);
    float ceilY  = layout.getCeilingHeight(x, z);
    float eyeY   = std::min(floorY + EYE_HEIGHT, ceilY - 0.35f);
    return glm::vec3(x, eyeY, z);
}

} // namespace Backrooms
