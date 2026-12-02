#pragma once

#include "MazeGenerator.h"
#include <glm/glm.hpp>

namespace Backrooms {

class Physics {
public:
    static constexpr float PLAYER_RADIUS = 0.45f;
    static constexpr float EYE_HEIGHT    = 1.68f;
    static constexpr float MAX_SUBSTEP   = 0.08f;

    // Resolve horizontal movement with wall/ramp/pillar sliding collision,
    // strict boundary safety, and continuous ramp floor grounding.
    static glm::vec3 movePlayer(const glm::vec3& currentPos,
                                const glm::vec2& desiredDeltaXZ,
                                const MazeLayout& layout);

    // Check if a point (x, z) with PLAYER_RADIUS is strictly valid and collision-free.
    static bool isPositionValid(float x, float z, const MazeLayout& layout);
};

} // namespace Backrooms
