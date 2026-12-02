#pragma once

#include <glm/glm.hpp>
#include <vector>
#include <string>
#include <cstdint>

namespace Backrooms {

constexpr int GRID_W = 29;
constexpr int GRID_H = 29;
constexpr float CELL_SIZE = 3.6f;

enum class CellKind : uint8_t {
    Solid = 0,
    Flat,
    Ramp
};

enum class ZoneType : uint8_t {
    MainLobby = 0,
    YellowCorridor,
    RampDown,
    RampUp,
    LowerDamp,
    UpperMezzanine,
    DimPocket,
    AnomalousAlcove
};

enum class LightStyle : uint8_t {
    NormalWarm = 0,
    SubtleFlicker = 1,
    DeadFixture = 2,
    LowerCool = 3,
    AnomalousBeacon = 4
};

struct Cell {
    CellKind kind = CellKind::Solid;
    ZoneType zone = ZoneType::YellowCorridor;
    int level = 0;           // -1, 0, +1
    float floorY0 = 0.0f;    // Entry edge floor height (or constant for Flat)
    float floorY1 = 0.0f;    // Exit edge floor height along (rampDirX, rampDirZ)
    float ceilY0 = 3.25f;    // Entry edge ceiling height
    float ceilY1 = 3.25f;    // Exit edge ceiling height
    int rampDirX = 0;        // -1, 0, +1
    int rampDirZ = 0;        // -1, 0, +1

    bool hasPillar = false;
    bool hasLight = false;
    LightStyle lightStyle = LightStyle::NormalWarm;
    int lightIndex = -1;

    // Wall-mounted props: dir index 0:+X, 1:-X, 2:+Z, 3:-Z, -1:none
    int sealedDoorDir = -1;
    int breakerDir = -1;
    int ventSlitDir = -1;
    int signDir = -1;        // Overhead sign facing corridor
    int signType = 0;        // 0 = downward green/teal, 1 = upward amber
};

struct AABB2D {
    float minX;
    float maxX;
    float minZ;
    float maxZ;
};

struct LightFixture {
    glm::vec3 position;      // World position of light source (just below ceiling panel)
    glm::vec3 panelCenter;   // Center of ceiling diffuser panel
    glm::vec3 normal;        // Downward normal (tilted slightly on ramps)
    glm::vec3 baseColor;
    float baseIntensity;
    LightStyle style;
    float phase;             // Deterministic per-light flicker phase
    int gx, gz;
};

struct Viewpoint {
    std::string name;
    std::string filename;
    std::string description;
    glm::vec3 position;
    float yaw;
    float pitch;
    bool flashlightOn = false;
    bool vhsOn = true;
};

struct LayoutStats {
    uint32_t seed = 0;
    int walkableCells = 0;
    int flatCells = 0;
    int rampDownCells = 0;
    int rampUpCells = 0;
    int corridorCount = 0;
    int turnCount = 0;
    int branchCount = 0;
    int lightCount = 0;
    int activeLightCount = 0;
    int pillarCount = 0;
    bool fullyConnected = false;
    bool valid = false;
};

class MazeLayout {
public:
    Cell cells[GRID_H][GRID_W];
    std::vector<AABB2D> colliders;
    std::vector<LightFixture> lights;
    std::vector<Viewpoint> viewpoints;

    glm::vec3 spawnPos{0.0f};
    float spawnYaw = 0.0f;
    int spawnGx = 14;
    int spawnGz = 14;

    LayoutStats stats;

    bool inBounds(int gx, int gz) const {
        return gx >= 0 && gx < GRID_W && gz >= 0 && gz < GRID_H;
    }

    const Cell& at(int gx, int gz) const { return cells[gz][gx]; }
    Cell& at(int gx, int gz) { return cells[gz][gx]; }

    bool isWalkable(int gx, int gz) const {
        return inBounds(gx, gz) && cells[gz][gx].kind != CellKind::Solid;
    }

    // Exact floor/ceiling height at a given cell edge direction (dx, dz) in {-1,0,+1}
    float edgeFloorY(int gx, int gz, int dx, int dz) const;
    float edgeCeilY(int gx, int gz, int dx, int dz) const;

    // Exact floor/ceiling height at any continuous world (x, z) inside walkable cell
    float getFloorHeight(float worldX, float worldZ) const;
    float getCeilingHeight(float worldX, float worldZ) const;

    // Exact corner height of cell (gx, gz) at local corner u in {0,1} (X), v in {0,1} (Z)
    float cornerFloorY(int gx, int gz, int u, int v) const;
    float cornerCeilY(int gx, int gz, int u, int v) const;

    // Returns true iff movement between adjacent grid cells is open (no wall)
    bool canTraverseEdge(int x1, int z1, int x2, int z2) const;

    // World center of grid cell
    static glm::vec2 cellCenterXZ(int gx, int gz) {
        return glm::vec2((gx + 0.5f) * CELL_SIZE, (gz + 0.5f) * CELL_SIZE);
    }

    // Zone name string for HUD/title display
    const char* getZoneNameAt(float worldX, float worldZ) const;
};

class MazeGenerator {
public:
    // Generate a guaranteed valid, connected, multi-elevation Backrooms layout.
    // If seed == 0, uses random_device + clock to create a fresh seed each launch.
    static MazeLayout generate(uint32_t seed = 0);

    // Run full topological & geometric invariant verification on a layout.
    static LayoutStats verify(const MazeLayout& layout);
};

} // namespace Backrooms
