#include "MazeGenerator.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <queue>
#include <random>
#include <utility>

namespace Backrooms {

namespace {

constexpr int DX[4] = { 1, -1, 0, 0 };
constexpr int DZ[4] = { 0, 0, 1, -1 };

constexpr float Y_LOWER = -1.80f;
constexpr float Y_MAIN  =  0.00f;
constexpr float Y_UPPER =  1.80f;

constexpr float CEIL_LOBBY = 3.55f;
constexpr float CEIL_MAIN  = 3.25f;
constexpr float CEIL_LOWER = 2.85f;
constexpr float CEIL_UPPER = 3.15f;

float rampParamAt(const Cell& c, int gx, int gz, float worldX, float worldZ) {
    float u = (worldX - gx * CELL_SIZE) / CELL_SIZE;
    float v = (worldZ - gz * CELL_SIZE) / CELL_SIZE;
    u = std::max(0.0f, std::min(1.0f, u));
    v = std::max(0.0f, std::min(1.0f, v));
    if (c.rampDirX ==  1) return u;
    if (c.rampDirX == -1) return 1.0f - u;
    if (c.rampDirZ ==  1) return v;
    if (c.rampDirZ == -1) return 1.0f - v;
    return 0.0f;
}

float dirToYawDeg(float dx, float dz) {
    // Camera Front = (cos(yaw), 0, sin(yaw))
    return std::atan2(dz, dx) * 180.0f / 3.1415926535f;
}

} // namespace

float MazeLayout::edgeFloorY(int gx, int gz, int dx, int dz) const {
    const Cell& c = cells[gz][gx];
    if (c.kind != CellKind::Ramp) return c.floorY0;
    int dot = dx * c.rampDirX + dz * c.rampDirZ;
    if (dot > 0) return c.floorY1;
    if (dot < 0) return c.floorY0;
    return 0.5f * (c.floorY0 + c.floorY1);
}

float MazeLayout::edgeCeilY(int gx, int gz, int dx, int dz) const {
    const Cell& c = cells[gz][gx];
    if (c.kind != CellKind::Ramp) return c.ceilY0;
    int dot = dx * c.rampDirX + dz * c.rampDirZ;
    if (dot > 0) return c.ceilY1;
    if (dot < 0) return c.ceilY0;
    return 0.5f * (c.ceilY0 + c.ceilY1);
}

float MazeLayout::cornerFloorY(int gx, int gz, int u, int v) const {
    const Cell& c = cells[gz][gx];
    if (c.kind != CellKind::Ramp) return c.floorY0;
    float t = 0.0f;
    if (c.rampDirX ==  1) t = float(u);
    if (c.rampDirX == -1) t = float(1 - u);
    if (c.rampDirZ ==  1) t = float(v);
    if (c.rampDirZ == -1) t = float(1 - v);
    return c.floorY0 + t * (c.floorY1 - c.floorY0);
}

float MazeLayout::cornerCeilY(int gx, int gz, int u, int v) const {
    const Cell& c = cells[gz][gx];
    if (c.kind != CellKind::Ramp) return c.ceilY0;
    float t = 0.0f;
    if (c.rampDirX ==  1) t = float(u);
    if (c.rampDirX == -1) t = float(1 - u);
    if (c.rampDirZ ==  1) t = float(v);
    if (c.rampDirZ == -1) t = float(1 - v);
    return c.ceilY0 + t * (c.ceilY1 - c.ceilY0);
}

float MazeLayout::getFloorHeight(float worldX, float worldZ) const {
    int gx = static_cast<int>(std::floor(worldX / CELL_SIZE));
    int gz = static_cast<int>(std::floor(worldZ / CELL_SIZE));
    if (!isWalkable(gx, gz)) return 0.0f;
    const Cell& c = cells[gz][gx];
    if (c.kind != CellKind::Ramp) return c.floorY0;
    float t = rampParamAt(c, gx, gz, worldX, worldZ);
    return c.floorY0 + t * (c.floorY1 - c.floorY0);
}

float MazeLayout::getCeilingHeight(float worldX, float worldZ) const {
    int gx = static_cast<int>(std::floor(worldX / CELL_SIZE));
    int gz = static_cast<int>(std::floor(worldZ / CELL_SIZE));
    if (!isWalkable(gx, gz)) return CEIL_MAIN;
    const Cell& c = cells[gz][gx];
    if (c.kind != CellKind::Ramp) return c.ceilY0;
    float t = rampParamAt(c, gx, gz, worldX, worldZ);
    return c.ceilY0 + t * (c.ceilY1 - c.ceilY0);
}

bool MazeLayout::canTraverseEdge(int x1, int z1, int x2, int z2) const {
    if (!isWalkable(x1, z1) || !isWalkable(x2, z2)) return false;
    int dx = x2 - x1;
    int dz = z2 - z1;
    if (std::abs(dx) + std::abs(dz) != 1) return false;

    const Cell& a = cells[z1][x1];
    const Cell& b = cells[z2][x2];

    // Never allow sideways entry/exit on a ramp cell
    if (a.kind == CellKind::Ramp && (dx * a.rampDirX + dz * a.rampDirZ) == 0) return false;
    if (b.kind == CellKind::Ramp && ((-dx) * b.rampDirX + (-dz) * b.rampDirZ) == 0) return false;

    float yA = edgeFloorY(x1, z1, dx, dz);
    float yB = edgeFloorY(x2, z2, -dx, -dz);
    return std::fabs(yA - yB) < 0.02f;
}

const char* MazeLayout::getZoneNameAt(float worldX, float worldZ) const {
    int gx = static_cast<int>(std::floor(worldX / CELL_SIZE));
    int gz = static_cast<int>(std::floor(worldZ / CELL_SIZE));
    if (!isWalkable(gx, gz)) return "UNKNOWN";
    switch (cells[gz][gx].zone) {
        case ZoneType::MainLobby:       return "LEVEL 0 - MAIN LOBBY";
        case ZoneType::YellowCorridor:  return "LEVEL 0 - CORRIDOR";
        case ZoneType::RampDown:        return "DESCENT RAMP (0 -> -1)";
        case ZoneType::RampUp:          return "ASCENT RAMP (0 -> +1)";
        case ZoneType::LowerDamp:       return "LEVEL -1 - DAMP SECTOR";
        case ZoneType::UpperMezzanine:  return "LEVEL +1 - MEZZANINE";
        case ZoneType::DimPocket:       return "LEVEL 0 - DIM POCKET";
        case ZoneType::AnomalousAlcove: return "ANOMALOUS ALCOVE";
    }
    return "LEVEL 0";
}

namespace {

void setFlatCell(MazeLayout& layout, int gx, int gz, int level, float floorY, float ceilH, ZoneType zone) {
    Cell& c = layout.at(gx, gz);
    c.kind = CellKind::Flat;
    c.zone = zone;
    c.level = level;
    c.floorY0 = floorY;
    c.floorY1 = floorY;
    c.ceilY0 = floorY + ceilH;
    c.ceilY1 = floorY + ceilH;
    c.rampDirX = 0;
    c.rampDirZ = 0;
}

void setRampCell(MazeLayout& layout, int gx, int gz, int dirX, int dirZ,
                 float fy0, float fy1, float cy0, float cy1, ZoneType zone) {
    Cell& c = layout.at(gx, gz);
    c.kind = CellKind::Ramp;
    c.zone = zone;
    c.level = 0;
    c.floorY0 = fy0;
    c.floorY1 = fy1;
    c.ceilY0 = cy0;
    c.ceilY1 = cy1;
    c.rampDirX = dirX;
    c.rampDirZ = dirZ;
}

bool withinCarveMargin(int gx, int gz, int margin = 2) {
    return gx >= margin && gx < GRID_W - margin && gz >= margin && gz < GRID_H - margin;
}

// Check if cell (gx,gz) has any walkable neighbor of a DIFFERENT level or a Ramp
// (or touches too many walkable cells of same level to keep corridors clean).
bool touchesOtherLevelOrRamp(const MazeLayout& layout, int gx, int gz, int myLevel) {
    for (int oz = -1; oz <= 1; ++oz) {
        for (int ox = -1; ox <= 1; ++ox) {
            if (ox == 0 && oz == 0) continue;
            int nx = gx + ox, nz = gz + oz;
            if (!layout.inBounds(nx, nz)) continue;
            const Cell& nb = layout.at(nx, nz);
            if (nb.kind == CellKind::Solid) continue;
            if (nb.kind == CellKind::Ramp || nb.level != myLevel) return true;
        }
    }
    return false;
}

// Check if carving (nx, nz) from (px, pz) would touch any other already-walkable cell besides (px, pz)
bool isCleanCorridorStep(const MazeLayout& layout, int px, int pz, int nx, int nz, int myLevel) {
    if (!withinCarveMargin(nx, nz, 1)) return false;
    if (layout.at(nx, nz).kind != CellKind::Solid) return false;
    if (touchesOtherLevelOrRamp(layout, nx, nz, myLevel)) return false;

    // Check 4 cardinal neighbors of (nx, nz): only (px, pz) may be walkable
    for (int d = 0; d < 4; ++d) {
        int ax = nx + DX[d];
        int az = nz + DZ[d];
        if (ax == px && az == pz) continue;
        if (layout.isWalkable(ax, az)) return false;
    }
    // Check diagonals of (nx, nz) away from (px, pz) to avoid thin corner pinches
    int stepX = nx - px;
    int stepZ = nz - pz;
    int perpX = -stepZ;
    int perpZ = stepX;
    int d1x = nx + stepX + perpX, d1z = nz + stepZ + perpZ;
    int d2x = nx + stepX - perpX, d2z = nz + stepZ - perpZ;
    if (layout.isWalkable(d1x, d1z) || layout.isWalkable(d2x, d2z)) return false;

    return true;
}

// Carve a straight corridor run of desired length (2..maxLen) from (sx, sz) in direction dir.
// Returns list of newly carved cells.
std::vector<std::pair<int, int>> carveCorridorRun(
    MazeLayout& layout, int sx, int sz, int dir, int maxLen,
    int level, float floorY, float ceilH, ZoneType zone,
    int minX, int maxX, int minZ, int maxZ)
{
    std::vector<std::pair<int, int>> carved;
    int cx = sx, cz = sz;
    for (int step = 0; step < maxLen; ++step) {
        int nx = cx + DX[dir];
        int nz = cz + DZ[dir];
        if (nx < minX || nx > maxX || nz < minZ || nz > maxZ) break;
        if (!isCleanCorridorStep(layout, cx, cz, nx, nz, level)) break;
        setFlatCell(layout, nx, nz, level, floorY, ceilH, zone);
        carved.push_back({nx, nz});
        cx = nx;
        cz = nz;
    }
    return carved;
}

// Carve an organic branching corridor network within a sector starting from a seed list of tips
void growSectorNetwork(
    MazeLayout& layout, std::mt19937& rng,
    std::vector<std::pair<int, int>> anchors,
    int level, float floorY, float ceilH, ZoneType zone,
    int targetExtraCells, int minX, int maxX, int minZ, int maxZ,
    bool addLoops)
{
    int added = 0;
    int attempts = 0;
    std::uniform_int_distribution<int> lenDist(3, 6);

    while (added < targetExtraCells && attempts < 280 && !anchors.empty()) {
        ++attempts;
        // Bias slightly toward recent anchors (gives deeper winding corridors) + random older anchors (gives branches!)
        size_t idx = (rng() % 3 == 0)
            ? (rng() % anchors.size())
            : (anchors.size() - 1 - (rng() % std::min<size_t>(anchors.size(), 4)));
        auto [ax, az] = anchors[idx];

        int dirs[4] = {0, 1, 2, 3};
        std::shuffle(dirs, dirs + 4, rng);

        bool carvedAny = false;
        for (int d : dirs) {
            int desiredLen = lenDist(rng);
            auto cellsAdded = carveCorridorRun(
                layout, ax, az, d, desiredLen,
                level, floorY, ceilH, zone,
                minX, maxX, minZ, maxZ);
            if (cellsAdded.size() >= 2) {
                for (auto& p : cellsAdded) {
                    anchors.push_back(p);
                }
                added += static_cast<int>(cellsAdded.size());
                carvedAny = true;
                break;
            }
        }
        if (!carvedAny && anchors.size() > 4) {
            anchors.erase(anchors.begin() + static_cast<std::ptrdiff_t>(idx));
        }
    }

    // Punch 1-2 clean loops on same elevation to create liminal looping hallways
    if (addLoops) {
        std::vector<std::pair<int, int>> loopCandidates;
        for (int z = minZ; z <= maxZ; ++z) {
            for (int x = minX; x <= maxX; ++x) {
                if (layout.at(x, z).kind != CellKind::Solid) continue;
                if (touchesOtherLevelOrRamp(layout, x, z, level)) continue;

                bool horizBridge = layout.isWalkable(x - 1, z) && layout.isWalkable(x + 1, z) &&
                                   layout.at(x - 1, z).kind == CellKind::Flat && layout.at(x + 1, z).kind == CellKind::Flat &&
                                   layout.at(x - 1, z).level == level && layout.at(x + 1, z).level == level &&
                                   !layout.isWalkable(x, z - 1) && !layout.isWalkable(x, z + 1);
                bool vertBridge = layout.isWalkable(x, z - 1) && layout.isWalkable(x, z + 1) &&
                                  layout.at(x, z - 1).kind == CellKind::Flat && layout.at(x, z + 1).kind == CellKind::Flat &&
                                  layout.at(x, z - 1).level == level && layout.at(x, z + 1).level == level &&
                                  !layout.isWalkable(x - 1, z) && !layout.isWalkable(x + 1, z);
                if (horizBridge || vertBridge) {
                    loopCandidates.push_back({x, z});
                }
            }
        }
        std::shuffle(loopCandidates.begin(), loopCandidates.end(), rng);
        int loopsCreated = 0;
        for (auto [lx, lz] : loopCandidates) {
            if (loopsCreated >= 2) break;
            // Re-verify it doesn't touch an earlier bridge
            int adjWalk = 0;
            for (int d = 0; d < 4; ++d) {
                if (layout.isWalkable(lx + DX[d], lz + DZ[d])) ++adjWalk;
            }
            if (adjWalk == 2) {
                setFlatCell(layout, lx, lz, level, floorY, ceilH, zone);
                ++loopsCreated;
            }
        }
    }
}

struct RampCandidate {
    int anchorX, anchorZ;
    int dir;
    int openScore;
};

// Count free cells available beyond a proposed 2-cell ramp without touching existing walkable cells
int measureAvailableSectorSpace(const MazeLayout& layout, int startX, int startZ, int ramp1X, int ramp1Z, int ramp2X, int ramp2Z) {
    if (!withinCarveMargin(startX, startZ, 2)) return 0;
    if (layout.at(startX, startZ).kind != CellKind::Solid) return 0;

    auto isBlocked = [&](int x, int z) {
        if (!withinCarveMargin(x, z, 1)) return true;
        if (layout.at(x, z).kind != CellKind::Solid) return true;
        for (int oz = -1; oz <= 1; ++oz) {
            for (int ox = -1; ox <= 1; ++ox) {
                int nx = x + ox, nz = z + oz;
                if (!layout.inBounds(nx, nz)) continue;
                if (nx == ramp2X && nz == ramp2Z) continue;
                if (nx == ramp1X && nz == ramp1Z) continue;
                if (layout.at(nx, nz).kind != CellKind::Solid) return true;
            }
        }
        return false;
    };

    if (isBlocked(startX, startZ)) return 0;

    bool visited[GRID_H][GRID_W] = {};
    std::queue<std::pair<int, int>> q;
    q.push({startX, startZ});
    visited[startZ][startX] = true;
    int count = 0;
    while (!q.empty() && count < 70) {
        auto [x, z] = q.front();
        q.pop();
        ++count;
        for (int d = 0; d < 4; ++d) {
            int nx = x + DX[d], nz = z + DZ[d];
            if (!withinCarveMargin(nx, nz, 1) || visited[nz][nx]) continue;
            if (!isBlocked(nx, nz)) {
                visited[nz][nx] = true;
                q.push({nx, nz});
            }
        }
    }
    return count;
}

// Place a 2-cell ramp off a Level 0 Flat cell and grow a multi-corridor sector at targetLevel
bool attachElevationSector(
    MazeLayout& layout, std::mt19937& rng,
    int targetLevel, float targetFloorY, float targetCeilH,
    ZoneType rampZone, ZoneType sectorZone,
    int avoidX, int avoidZ,
    int& outRampEntryX, int& outRampEntryZ, int& outRampDir,
    std::vector<std::pair<int, int>>& outSectorCells)
{
    std::vector<RampCandidate> cands;
    for (int z = 3; z < GRID_H - 3; ++z) {
        for (int x = 3; x < GRID_W - 3; ++x) {
            const Cell& c = layout.at(x, z);
            if (c.kind != CellKind::Flat || c.level != 0 || c.hasPillar) continue;
            // Avoid placing ramps directly inside the 3x3 lobby center
            if (c.zone == ZoneType::MainLobby) continue;

            for (int d = 0; d < 4; ++d) {
                int r1x = x + DX[d], r1z = z + DZ[d];
                int r2x = x + 2 * DX[d], r2z = z + 2 * DZ[d];
                int landX = x + 3 * DX[d], landZ = z + 3 * DZ[d];

                if (!withinCarveMargin(r1x, r1z, 2) ||
                    !withinCarveMargin(r2x, r2z, 2) ||
                    !withinCarveMargin(landX, landZ, 2)) continue;
                if (layout.at(r1x, r1z).kind != CellKind::Solid ||
                    layout.at(r2x, r2z).kind != CellKind::Solid ||
                    layout.at(landX, landZ).kind != CellKind::Solid) continue;

                // Ramp cells must have solid walls on BOTH lateral sides
                int px = -DZ[d], pz = DX[d];
                if (layout.isWalkable(r1x + px, r1z + pz) || layout.isWalkable(r1x - px, r1z - pz)) continue;
                if (layout.isWalkable(r2x + px, r2z + pz) || layout.isWalkable(r2x - px, r2z - pz)) continue;
                // Landing cell must not touch any existing walkable cell
                bool landClean = true;
                for (int oz = -1; oz <= 1; ++oz) {
                    for (int ox = -1; ox <= 1; ++ox) {
                        int tx = landX + ox, tz = landZ + oz;
                        if (layout.isWalkable(tx, tz)) { landClean = false; break; }
                    }
                }
                if (!landClean) continue;

                int openScore = measureAvailableSectorSpace(layout, landX, landZ, r1x, r1z, r2x, r2z);
                if (openScore >= 20) {
                    int sepBonus = (avoidX >= 0) ? (std::abs(x - avoidX) + std::abs(z - avoidZ)) : 0;
                    cands.push_back({x, z, d, openScore + sepBonus * 2});
                }
            }
        }
    }

    if (cands.empty()) return false;

    // Sort by score descending, pick randomly among top 6 candidates for variety
    std::sort(cands.begin(), cands.end(), [](const RampCandidate& a, const RampCandidate& b) {
        return a.openScore > b.openScore;
    });
    size_t topK = std::min<size_t>(cands.size(), 6);
    const RampCandidate& chosen = cands[rng() % topK];

    int x = chosen.anchorX, z = chosen.anchorZ, d = chosen.dir;
    int r1x = x + DX[d], r1z = z + DZ[d];
    int r2x = x + 2 * DX[d], r2z = z + 2 * DZ[d];
    int landX = x + 3 * DX[d], landZ = z + 3 * DZ[d];

    float startFY = Y_MAIN;
    float midFY   = 0.5f * (Y_MAIN + targetFloorY);
    float endFY   = targetFloorY;

    float startCY = layout.at(x, z).ceilY0; // Exact match with entry cell!
    float endCY   = targetFloorY + targetCeilH;
    float midCY   = 0.5f * (startCY + endCY);

    setRampCell(layout, r1x, r1z, DX[d], DZ[d], startFY, midFY, startCY, midCY, rampZone);
    setRampCell(layout, r2x, r2z, DX[d], DZ[d], midFY, endFY, midCY, endCY, rampZone);
    setFlatCell(layout, landX, landZ, targetLevel, targetFloorY, targetCeilH, sectorZone);

    // Overhead illuminated corridor sign above ramp entrance
    layout.at(x, z).signDir = d;
    layout.at(x, z).signType = (targetLevel < 0) ? 0 : 1;

    // Optional breaker box on one side of the ramp approach cell (if wall exists)
    int px = -DZ[d], pz = DX[d];
    for (int side = -1; side <= 1; side += 2) {
        int wx = x + side * px, wz = z + side * pz;
        if (!layout.isWalkable(wx, wz)) {
            int wallDir = -1;
            int sdx = side * px, sdz = side * pz;
            for (int k = 0; k < 4; ++k) if (DX[k] == sdx && DZ[k] == sdz) wallDir = k;
            layout.at(x, z).breakerDir = wallDir;
            break;
        }
    }

    // Try expanding landing into a small 2x2 sunken/elevated chamber if clean
    std::vector<std::pair<int, int>> anchors;
    anchors.push_back({landX, landZ});

    int fwdX = landX + DX[d], fwdZ = landZ + DZ[d];
    int sideX = landX + px, sideZ = landZ + pz;
    int diagX = fwdX + px, diagZ = fwdZ + pz;
    auto canRoomCell = [&](int rx, int rz) {
        if (!withinCarveMargin(rx, rz, 2)) return false;
        if (layout.at(rx, rz).kind != CellKind::Solid) return false;
        return !touchesOtherLevelOrRamp(layout, rx, rz, targetLevel);
    };
    if (canRoomCell(fwdX, fwdZ) && canRoomCell(sideX, sideZ) && canRoomCell(diagX, diagZ)) {
        setFlatCell(layout, fwdX, fwdZ, targetLevel, targetFloorY, targetCeilH, sectorZone);
        setFlatCell(layout, sideX, sideZ, targetLevel, targetFloorY, targetCeilH, sectorZone);
        setFlatCell(layout, diagX, diagZ, targetLevel, targetFloorY, targetCeilH, sectorZone);
        if (targetLevel < 0) {
            // Add a damp architectural pillar in the sunken 2x2 chamber corner
            layout.at(diagX, diagZ).hasPillar = true;
        }
        anchors.push_back({fwdX, fwdZ});
        anchors.push_back({sideX, sideZ});
        anchors.push_back({diagX, diagZ});
    } else if (canRoomCell(fwdX, fwdZ)) {
        setFlatCell(layout, fwdX, fwdZ, targetLevel, targetFloorY, targetCeilH, sectorZone);
        anchors.push_back({fwdX, fwdZ});
    }

    growSectorNetwork(
        layout, rng, anchors,
        targetLevel, targetFloorY, targetCeilH, sectorZone,
        24, 1, GRID_W - 2, 1, GRID_H - 2, true);

    outRampEntryX = x;
    outRampEntryZ = z;
    outRampDir = d;

    outSectorCells.clear();
    for (int gz = 1; gz < GRID_H - 1; ++gz) {
        for (int gx = 1; gx < GRID_W - 1; ++gx) {
            const Cell& cc = layout.at(gx, gz);
            if (cc.kind == CellKind::Flat && cc.level == targetLevel) {
                outSectorCells.push_back({gx, gz});
            }
        }
    }
    return outSectorCells.size() >= 10;
}

void buildCollidersAndPropsAndLights(MazeLayout& layout, std::mt19937& rng,
                                     int downEntryX, int downEntryZ, int downDir,
                                     int upEntryX, int upEntryZ, int upDir)
{
    layout.colliders.clear();
    layout.lights.clear();

    // 1. Register pillar colliders (exact match with SceneBuilder pillar half-width 0.36m)
    constexpr float PILLAR_HALF = 0.36f;
    for (int z = 0; z < GRID_H; ++z) {
        for (int x = 0; x < GRID_W; ++x) {
            if (layout.at(x, z).hasPillar) {
                glm::vec2 c = MazeLayout::cellCenterXZ(x, z);
                layout.colliders.push_back({c.x - PILLAR_HALF, c.x + PILLAR_HALF,
                                            c.y - PILLAR_HALF, c.y + PILLAR_HALF});
            }
        }
    }

    // 2. Find dead-end cells for low-horror anomalous alcoves & sealed doors
    std::vector<std::pair<int, int>> deadEndsMain;
    std::vector<std::pair<int, int>> deadEndsLower;
    std::vector<std::pair<int, int>> deadEndsUpper;

    for (int z = 1; z < GRID_H - 1; ++z) {
        for (int x = 1; x < GRID_W - 1; ++x) {
            const Cell& c = layout.at(x, z);
            if (c.kind != CellKind::Flat || c.hasPillar || c.zone == ZoneType::MainLobby) continue;
            int openN = 0;
            for (int d = 0; d < 4; ++d) {
                if (layout.canTraverseEdge(x, z, x + DX[d], z + DZ[d])) ++openN;
            }
            if (openN == 1) {
                if (c.level == 0) deadEndsMain.push_back({x, z});
                else if (c.level < 0) deadEndsLower.push_back({x, z});
                else deadEndsUpper.push_back({x, z});
            }
        }
    }
    std::shuffle(deadEndsMain.begin(), deadEndsMain.end(), rng);
    std::shuffle(deadEndsLower.begin(), deadEndsLower.end(), rng);
    std::shuffle(deadEndsUpper.begin(), deadEndsUpper.end(), rng);

    auto pickBackWallDir = [&](int x, int z) -> int {
        // Prefer wall directly opposite the single open entrance
        for (int d = 0; d < 4; ++d) {
            if (layout.canTraverseEdge(x, z, x + DX[d], z + DZ[d])) {
                int opp = (d ^ 1); // 0<->1, 2<->3
                if (!layout.canTraverseEdge(x, z, x + DX[opp], z + DZ[opp])) return opp;
            }
        }
        for (int d = 0; d < 4; ++d) {
            if (!layout.canTraverseEdge(x, z, x + DX[d], z + DZ[d])) return d;
        }
        return -1;
    };

    // Place Anomalous Beacon + Sealed Door in Lower Damp dead-end (or Main fallback)
    std::pair<int, int> beaconCell{-1, -1};
    if (!deadEndsLower.empty()) {
        beaconCell = deadEndsLower[0];
    } else if (!deadEndsMain.empty()) {
        beaconCell = deadEndsMain[0];
    }
    if (beaconCell.first >= 0) {
        Cell& c = layout.at(beaconCell.first, beaconCell.second);
        c.zone = ZoneType::AnomalousAlcove;
        c.sealedDoorDir = pickBackWallDir(beaconCell.first, beaconCell.second);
        c.hasLight = true;
        c.lightStyle = LightStyle::AnomalousBeacon;
    }

    // Place additional sealed doors in 1-2 other dead-ends
    int extraDoors = 0;
    for (auto& list : {deadEndsUpper, deadEndsMain}) {
        for (auto [x, z] : list) {
            if (extraDoors >= 2) break;
            if (x == beaconCell.first && z == beaconCell.second) continue;
            Cell& c = layout.at(x, z);
            if (c.sealedDoorDir < 0) {
                c.sealedDoorDir = pickBackWallDir(x, z);
                ++extraDoors;
            }
        }
    }

    // Place uncanny observation vent slits on 3 corridor side walls
    std::vector<std::pair<int, int>> corridorWallCells;
    for (int z = 2; z < GRID_H - 2; ++z) {
        for (int x = 2; x < GRID_W - 2; ++x) {
            const Cell& c = layout.at(x, z);
            if (c.kind != CellKind::Flat || c.hasPillar || c.sealedDoorDir >= 0 || c.breakerDir >= 0) continue;
            if (c.zone == ZoneType::MainLobby) continue;
            corridorWallCells.push_back({x, z});
        }
    }
    std::shuffle(corridorWallCells.begin(), corridorWallCells.end(), rng);
    int ventsPlaced = 0;
    for (auto [x, z] : corridorWallCells) {
        if (ventsPlaced >= 3) break;
        for (int d = 0; d < 4; ++d) {
            if (!layout.canTraverseEdge(x, z, x + DX[d], z + DZ[d])) {
                layout.at(x, z).ventSlitDir = d;
                ++ventsPlaced;
                break;
            }
        }
    }

    // 3. Place ceiling fluorescent lights cleanly across the entire scene
    std::uniform_real_distribution<float> phaseDist(0.0f, 62.8318f);

    // Pick a contiguous 2-3 cell corridor stretch for a genuine eerie Dim Pocket (dead fixtures cluster)
    std::pair<int, int> dimPocketCell{-1, -1};
    for (auto [x, z] : corridorWallCells) {
        const Cell& c = layout.at(x, z);
        if (c.level == 0 && c.zone == ZoneType::YellowCorridor) {
            int openN = 0;
            for (int d = 0; d < 4; ++d) if (layout.canTraverseEdge(x, z, x + DX[d], z + DZ[d])) ++openN;
            if (openN == 2) {
                dimPocketCell = {x, z};
                layout.at(x, z).zone = ZoneType::DimPocket;
                layout.at(x, z).hasLight = true;
                layout.at(x, z).lightStyle = LightStyle::DeadFixture;
                // Also darken immediate connected flat corridor neighbors so the dim pocket is genuinely dark!
                for (int d = 0; d < 4; ++d) {
                    int nx = x + DX[d], nz = z + DZ[d];
                    if (layout.canTraverseEdge(x, z, nx, nz)) {
                        Cell& nb = layout.at(nx, nz);
                        if (nb.kind == CellKind::Flat && nb.zone == ZoneType::YellowCorridor && !nb.hasPillar) {
                            nb.zone = ZoneType::DimPocket;
                            nb.hasLight = true;
                            nb.lightStyle = LightStyle::DeadFixture;
                        }
                    }
                }
                break;
            }
        }
    }

    for (int z = 1; z < GRID_H - 1; ++z) {
        for (int x = 1; x < GRID_W - 1; ++x) {
            Cell& c = layout.at(x, z);
            if (c.kind == CellKind::Solid || c.hasPillar) continue;
            if (c.hasLight) continue; // Already assigned (AnomalousBeacon or DimPocket)

            bool place = false;
            if (c.kind == CellKind::Ramp) {
                int prevX = x - c.rampDirX, prevZ = z - c.rampDirZ;
                place = (layout.inBounds(prevX, prevZ) && layout.at(prevX, prevZ).kind == CellKind::Flat);
            } else if (c.zone == ZoneType::MainLobby) {
                place = ((x == layout.spawnGx && z == layout.spawnGz) || ((x + z) % 2 == 0));
            } else {
                int openN = 0;
                for (int d = 0; d < 4; ++d) if (layout.canTraverseEdge(x, z, x + DX[d], z + DZ[d])) ++openN;
                if (openN >= 3) {
                    place = true;
                } else if (((x + z) % 3) == 0) {
                    place = true;
                }
            }

            if (!place) continue;
            c.hasLight = true;

            int roll = static_cast<int>(rng() % 100);
            if (c.zone == ZoneType::MainLobby) {
                c.lightStyle = LightStyle::NormalWarm;
            } else if (c.zone == ZoneType::LowerDamp || c.zone == ZoneType::RampDown) {
                if (roll < 24) c.lightStyle = LightStyle::SubtleFlicker;
                else if (roll < 34) c.lightStyle = LightStyle::DeadFixture;
                else c.lightStyle = LightStyle::LowerCool;
            } else if (c.zone == ZoneType::UpperMezzanine || c.zone == ZoneType::RampUp) {
                if (roll < 22) c.lightStyle = LightStyle::SubtleFlicker;
                else c.lightStyle = LightStyle::NormalWarm;
            } else {
                if (roll < 20) c.lightStyle = LightStyle::SubtleFlicker;
                else if (roll < 28) c.lightStyle = LightStyle::DeadFixture;
                else c.lightStyle = LightStyle::NormalWarm;
            }
        }
    }

    // Convert cell lights into LightFixture objects
    for (int z = 1; z < GRID_H - 1; ++z) {
        for (int x = 1; x < GRID_W - 1; ++x) {
            Cell& c = layout.at(x, z);
            if (!c.hasLight) continue;

            glm::vec2 centerXZ = MazeLayout::cellCenterXZ(x, z);
            float ceilY = layout.getCeilingHeight(centerXZ.x, centerXZ.y);

            glm::vec3 normal(0.0f, -1.0f, 0.0f);
            if (c.kind == CellKind::Ramp) {
                float dY = c.ceilY1 - c.ceilY0;
                glm::vec3 tangent(c.rampDirX * CELL_SIZE, dY, c.rampDirZ * CELL_SIZE);
                glm::vec3 side(float(-c.rampDirZ), 0.0f, float(c.rampDirX));
                normal = glm::normalize(glm::cross(tangent, side));
                if (normal.y > 0.0f) normal = -normal;
            }

            LightFixture lf;
            lf.panelCenter = glm::vec3(centerXZ.x, ceilY - 0.03f, centerXZ.y);
            lf.position    = lf.panelCenter + normal * 0.22f;
            lf.normal      = normal;
            lf.style       = c.lightStyle;
            lf.phase       = phaseDist(rng);
            lf.gx          = x;
            lf.gz          = z;

            switch (c.lightStyle) {
                case LightStyle::NormalWarm:
                    lf.baseColor = glm::vec3(1.00f, 0.94f, 0.78f);
                    lf.baseIntensity = 1.65f;
                    break;
                case LightStyle::SubtleFlicker:
                    lf.baseColor = (c.level < 0)
                        ? glm::vec3(0.82f, 0.96f, 0.80f)
                        : glm::vec3(0.98f, 0.90f, 0.68f);
                    lf.baseIntensity = 1.50f;
                    break;
                case LightStyle::DeadFixture:
                    lf.baseColor = glm::vec3(0.25f, 0.24f, 0.20f);
                    lf.baseIntensity = 0.0f;
                    break;
                case LightStyle::LowerCool:
                    lf.baseColor = glm::vec3(0.74f, 0.94f, 0.82f); // Sickly damp greenish fluorescent
                    lf.baseIntensity = 1.38f;
                    break;
                case LightStyle::AnomalousBeacon:
                    lf.baseColor = glm::vec3(0.20f, 1.00f, 0.72f); // Eerie cool exit-teal glow
                    lf.baseIntensity = 1.95f;
                    break;
            }

            c.lightIndex = static_cast<int>(layout.lights.size());
            layout.lights.push_back(lf);
        }
    }

    // 4. Compute 8 automated showcase viewpoints covering every region & lighting condition
    layout.viewpoints.clear();
    constexpr float EYE_H = 1.68f;

    auto makeView = [&](const std::string& name, const std::string& file, const std::string& desc,
                        float wx, float wz, float yaw, float pitch, bool flash = false, bool vhs = true) {
        Viewpoint vp;
        vp.name = name;
        vp.filename = file;
        vp.description = desc;
        vp.position = glm::vec3(wx, layout.getFloorHeight(wx, wz) + EYE_H, wz);
        vp.yaw = yaw;
        vp.pitch = pitch;
        vp.flashlightOn = flash;
        vp.vhsOn = vhs;
        layout.viewpoints.push_back(vp);
    };

    // Shot 1: Main Lobby Overview (rule-of-thirds composition showing pillars, recessed lights & diverging corridors)
    {
        int sx = layout.spawnGx, sz = layout.spawnGz;
        glm::vec2 c = MazeLayout::cellCenterXZ(sx, sz);
        bool placed = false;
        for (int z = sz - 1; z <= sz + 1 && !placed; ++z) {
            for (int x = sx - 1; x <= sx + 1 && !placed; ++x) {
                if (layout.at(x, z).hasPillar) {
                    glm::vec2 pc = MazeLayout::cellCenterXZ(x, z);
                    glm::vec2 dir = glm::normalize(pc - c);
                    glm::vec2 perp(-dir.y, dir.x);
                    glm::vec2 from = c - dir * 1.95f + perp * 1.05f;
                    if (layout.isWalkable(int(from.x / CELL_SIZE), int(from.y / CELL_SIZE))) {
                        glm::vec2 target = pc - perp * 1.35f;
                        float yaw = dirToYawDeg(target.x - from.x, target.y - from.y);
                        makeView("Main Lobby", "01_main_lobby.png",
                                 "主大厅与立柱结构（经典黄色后室与明亮荧光灯）",
                                 from.x, from.y, yaw, -2.5f, false, true);
                        placed = true;
                    }
                }
            }
        }
        if (!placed) {
            makeView("Main Lobby", "01_main_lobby.png",
                     "主大厅起始区域", c.x, c.y, layout.spawnYaw, -2.5f, false, true);
        }
    }

    // Shot 2: Longest Straight Corridor & Exponential Fog
    {
        int bestLen = 0, bx = layout.spawnGx, bz = layout.spawnGz, bDir = 0;
        for (int z = 1; z < GRID_H - 1; ++z) {
            for (int x = 1; x < GRID_W - 1; ++x) {
                if (layout.at(x, z).kind != CellKind::Flat || layout.at(x, z).level != 0 || layout.at(x, z).hasPillar) continue;
                for (int d = 0; d < 4; ++d) {
                    int len = 0, cx = x, cz = z;
                    while (layout.canTraverseEdge(cx, cz, cx + DX[d], cz + DZ[d]) &&
                           layout.at(cx + DX[d], cz + DZ[d]).kind == CellKind::Flat &&
                           !layout.at(cx + DX[d], cz + DZ[d]).hasPillar) {
                        cx += DX[d]; cz += DZ[d]; ++len;
                    }
                    if (len > bestLen) {
                        bestLen = len; bx = x; bz = z; bDir = d;
                    }
                }
            }
        }
        glm::vec2 c = MazeLayout::cellCenterXZ(bx, bz);
        makeView("Long Corridor Fog", "02_long_corridor_fog.png",
                 "长走廊纵深透视与指数雾衰减效果",
                 c.x, c.y, dirToYawDeg(float(DX[bDir]), float(DZ[bDir])), -2.5f, false, true);
    }

    // Shot 3: Downward Ramp Transition (下坡坡道与绿色顶置指示灯箱)
    if (downEntryX >= 0) {
        glm::vec2 c = MazeLayout::cellCenterXZ(downEntryX, downEntryZ);
        float wx = c.x - DX[downDir] * 1.15f;
        float wz = c.y - DZ[downDir] * 1.15f;
        makeView("Downward Ramp", "03_downward_ramp.png",
                 "下坡通道（0层至-1层）、绿光指示灯箱与倾斜荧光灯",
                 wx, wz, dirToYawDeg(float(DX[downDir]), float(DZ[downDir])), -6.0f, false, true);
    }

    // Shot 4: Lower Damp Sector (低层潮湿绿色冷光区域，排除异常死胡同格)
    {
        int bestLen = -1, bx = -1, bz = -1, bDir = 0;
        for (int z = 1; z < GRID_H - 1; ++z) {
            for (int x = 1; x < GRID_W - 1; ++x) {
                const Cell& cc = layout.at(x, z);
                if (cc.kind != CellKind::Flat || cc.zone != ZoneType::LowerDamp || cc.hasPillar) continue;
                for (int d = 0; d < 4; ++d) {
                    int len = 0, cx = x, cz = z;
                    while (layout.canTraverseEdge(cx, cz, cx + DX[d], cz + DZ[d]) &&
                           layout.at(cx + DX[d], cz + DZ[d]).kind == CellKind::Flat) {
                        cx += DX[d]; cz += DZ[d]; ++len;
                    }
                    if (len > bestLen) { bestLen = len; bx = x; bz = z; bDir = d; }
                }
            }
        }
        if (bx >= 0) {
            glm::vec2 c = MazeLayout::cellCenterXZ(bx, bz);
            makeView("Lower Damp Sector", "04_lower_damp_sector.png",
                     "低层潮湿区（-1层）：压抑低顶、霉变水渍与冷绿荧光灯",
                     c.x, c.y, dirToYawDeg(float(DX[bDir]), float(DZ[bDir])), -3.5f, false, true);
        }
    }

    // Shot 5: Upward Ramp Transition (上坡坡道与完整琥珀色指示灯箱)
    if (upEntryX >= 0) {
        glm::vec2 c = MazeLayout::cellCenterXZ(upEntryX, upEntryZ);
        float wx = c.x - DX[upDir] * 1.15f;
        float wz = c.y - DZ[upDir] * 1.15f;
        makeView("Upward Ramp", "05_upward_ramp.png",
                 "上坡通道（0层至+1层夹层）与琥珀色顶部指示灯箱",
                 wx, wz, dirToYawDeg(float(DX[upDir]), float(DZ[upDir])), +5.0f, false, true);
    }

    // Shot 6: Branching T/X Junction (多分支路口与右上角小地图)
    {
        int bx = -1, bz = -1, bDir = 0;
        for (int z = 2; z < GRID_H - 2; ++z) {
            for (int x = 2; x < GRID_W - 2; ++x) {
                const Cell& cc = layout.at(x, z);
                if (cc.kind != CellKind::Flat || cc.zone == ZoneType::MainLobby || cc.hasPillar) continue;
                int openN = 0;
                for (int d = 0; d < 4; ++d) if (layout.canTraverseEdge(x, z, x + DX[d], z + DZ[d])) ++openN;
                if (openN >= 3) {
                    // Find an approach cell 1 step away looking into the branch junction
                    for (int d = 0; d < 4; ++d) {
                        int ax = x + DX[d], az = z + DZ[d];
                        if (layout.canTraverseEdge(x, z, ax, az) &&
                            layout.at(ax, az).kind == CellKind::Flat &&
                            !layout.at(ax, az).hasPillar) {
                            bx = ax; bz = az; bDir = (d ^ 1);
                            break;
                        }
                    }
                    if (bx >= 0) break;
                }
            }
            if (bx >= 0) break;
        }
        if (bx >= 0) {
            glm::vec2 c = MazeLayout::cellCenterXZ(bx, bz);
            makeView("Branch Junction", "06_branch_junction.png",
                     "T型/十字分支路口与右上角实时俯视小地图",
                     c.x, c.y, dirToYawDeg(float(DX[bDir]), float(DZ[bDir])), -3.0f, false, true);
        }
    }

    // Shot 7: Anomalous Alcove (封死暗门 + 异色冷绿灯源)
    if (beaconCell.first >= 0) {
        int bx = beaconCell.first, bz = beaconCell.second;
        int lookDir = layout.at(bx, bz).sealedDoorDir;
        // Step 1 cell back down the hallway approaching the anomalous alcove
        int approachX = bx, approachZ = bz;
        for (int d = 0; d < 4; ++d) {
            if (layout.canTraverseEdge(bx, bz, bx + DX[d], bz + DZ[d]) &&
                layout.at(bx + DX[d], bz + DZ[d]).kind == CellKind::Flat) {
                approachX = bx + DX[d];
                approachZ = bz + DZ[d];
                lookDir = (d ^ 1);
                break;
            }
        }
        glm::vec2 c = MazeLayout::cellCenterXZ(approachX, approachZ);
        makeView("Anomalous Alcove", "07_anomalous_alcove.png",
                 "低恐异常死胡同：无把手封死暗门与冷绿色幽灵灯源",
                 c.x, c.y, dirToYawDeg(float(DX[lookDir]), float(DZ[lookDir])), -2.0f, false, true);
    }

    // Shot 8: Dim Pocket with Emergency Flashlight (故障暗区 + 应急手电筒局部照明对比)
    {
        int dxCell = dimPocketCell.first, dzCell = dimPocketCell.second;
        if (dxCell < 0) {
            // Fallback: pick any DeadFixture light
            for (const auto& lf : layout.lights) {
                if (lf.style == LightStyle::DeadFixture) {
                    dxCell = lf.gx; dzCell = lf.gz; break;
                }
            }
        }
        if (dxCell >= 0) {
            int lookDir = 0;
            for (int d = 0; d < 4; ++d) {
                if (layout.canTraverseEdge(dxCell, dzCell, dxCell + DX[d], dzCell + DZ[d])) {
                    lookDir = d; break;
                }
            }
            glm::vec2 c = MazeLayout::cellCenterXZ(dxCell, dzCell);
            makeView("Dim Pocket Flashlight", "08_dim_pocket_flashlight.png",
                     "熄灭荧光灯故障暗区与手持应急手电光锥对比",
                     c.x, c.y, dirToYawDeg(float(DX[lookDir]), float(DZ[lookDir])), -4.0f, true, true);
        }
    }
}

} // namespace

LayoutStats MazeGenerator::verify(const MazeLayout& layout) {
    LayoutStats st;
    st.seed = layout.stats.seed;

    int totalWalkable = 0;
    for (int z = 0; z < GRID_H; ++z) {
        for (int x = 0; x < GRID_W; ++x) {
            const Cell& c = layout.at(x, z);
            if (c.kind == CellKind::Solid) continue;
            ++totalWalkable;
            if (c.kind == CellKind::Flat) ++st.flatCells;
            else if (c.kind == CellKind::Ramp) {
                if (c.floorY1 < c.floorY0) ++st.rampDownCells;
                else ++st.rampUpCells;
            }
            if (c.hasPillar) ++st.pillarCount;
        }
    }
    st.walkableCells = totalWalkable;
    st.lightCount = static_cast<int>(layout.lights.size());
    for (const auto& lf : layout.lights) {
        if (lf.style != LightStyle::DeadFixture && lf.baseIntensity > 0.01f) {
            ++st.activeLightCount;
        }
    }

    // BFS reachability from spawn via strict canTraverseEdge
    bool visited[GRID_H][GRID_W] = {};
    int reached = 0;
    if (layout.isWalkable(layout.spawnGx, layout.spawnGz)) {
        std::queue<std::pair<int, int>> q;
        q.push({layout.spawnGx, layout.spawnGz});
        visited[layout.spawnGz][layout.spawnGx] = true;
        while (!q.empty()) {
            auto [x, z] = q.front();
            q.pop();
            ++reached;
            for (int d = 0; d < 4; ++d) {
                int nx = x + DX[d], nz = z + DZ[d];
                if (layout.inBounds(nx, nz) && !visited[nz][nx] &&
                    layout.canTraverseEdge(x, z, nx, nz)) {
                    visited[nz][nx] = true;
                    q.push({nx, nz});
                }
            }
        }
    }
    st.fullyConnected = (reached == totalWalkable && totalWalkable > 0);

    // Count distinct maximal straight corridor runs (length >= 3 cells)
    int corridors = 0;
    // Horizontal runs
    for (int z = 1; z < GRID_H - 1; ++z) {
        int run = 0;
        for (int x = 1; x < GRID_W - 1; ++x) {
            if (layout.isWalkable(x, z) && !layout.at(x, z).hasPillar) {
                if (run == 0 || layout.canTraverseEdge(x - 1, z, x, z)) {
                    ++run;
                } else {
                    if (run >= 3) ++corridors;
                    run = 1;
                }
            } else {
                if (run >= 3) ++corridors;
                run = 0;
            }
        }
        if (run >= 3) ++corridors;
    }
    // Vertical runs
    for (int x = 1; x < GRID_W - 1; ++x) {
        int run = 0;
        for (int z = 1; z < GRID_H - 1; ++z) {
            if (layout.isWalkable(x, z) && !layout.at(x, z).hasPillar) {
                if (run == 0 || layout.canTraverseEdge(x, z - 1, x, z)) {
                    ++run;
                } else {
                    if (run >= 3) ++corridors;
                    run = 1;
                }
            } else {
                if (run >= 3) ++corridors;
                run = 0;
            }
        }
        if (run >= 3) ++corridors;
    }
    st.corridorCount = corridors;

    // Count turns (L-corners) & branches (degree >= 3 outside 3x3 lobby interior)
    for (int z = 1; z < GRID_H - 1; ++z) {
        for (int x = 1; x < GRID_W - 1; ++x) {
            if (!layout.isWalkable(x, z) || layout.at(x, z).zone == ZoneType::MainLobby) continue;
            bool open[4];
            int deg = 0;
            for (int d = 0; d < 4; ++d) {
                open[d] = layout.canTraverseEdge(x, z, x + DX[d], z + DZ[d]);
                if (open[d]) ++deg;
            }
            if (deg >= 3) ++st.branchCount;
            if (deg == 2 && ((open[0] || open[1]) && (open[2] || open[3]))) {
                ++st.turnCount;
            }
        }
    }

    st.valid = st.fullyConnected &&
               st.flatCells >= 30 &&
               st.rampDownCells >= 2 &&
               st.rampUpCells >= 2 &&
               st.corridorCount >= 6 &&
               st.turnCount >= 4 &&
               st.branchCount >= 2 &&
               st.activeLightCount >= 6;
    return st;
}

MazeLayout MazeGenerator::generate(uint32_t seed) {
    if (seed == 0) {
        std::random_device rd;
        auto now = static_cast<uint64_t>(
            std::chrono::high_resolution_clock::now().time_since_epoch().count());
        seed = static_cast<uint32_t>(rd() ^ (now & 0xFFFFFFFFu) ^ ((now >> 32) * 2654435761u));
        if (seed == 0) seed = 1337u;
    }

    for (uint32_t attempt = 0; attempt < 64; ++attempt) {
        uint32_t curSeed = seed + attempt * 7919u;
        std::mt19937 rng(curSeed);

        MazeLayout layout;
        layout.stats.seed = curSeed;

        // 1. Place central 3x3 Main Lobby (Level 0)
        int cx = GRID_W / 2 + static_cast<int>(rng() % 3) - 1;
        int cz = GRID_H / 2 + static_cast<int>(rng() % 3) - 1;
        for (int dz = -1; dz <= 1; ++dz) {
            for (int dx = -1; dx <= 1; ++dx) {
                setFlatCell(layout, cx + dx, cz + dz, 0, Y_MAIN, CEIL_LOBBY, ZoneType::MainLobby);
            }
        }

        // Place 2 diagonal architectural pillars in lobby corners (never on center spawn)
        if (rng() % 2 == 0) {
            layout.at(cx - 1, cz - 1).hasPillar = true;
            layout.at(cx + 1, cz + 1).hasPillar = true;
        } else {
            layout.at(cx + 1, cz - 1).hasPillar = true;
            layout.at(cx - 1, cz + 1).hasPillar = true;
        }

        layout.spawnGx = cx;
        layout.spawnGz = cz;
        glm::vec2 sp = MazeLayout::cellCenterXZ(cx, cz);
        layout.spawnPos = glm::vec3(sp.x, Y_MAIN + 1.68f, sp.y);

        // 2. Carve 4 primary corridors radiating out of the lobby within central territory
        std::vector<std::pair<int, int>> mainAnchors;
        int dirs[4] = {0, 1, 2, 3};
        std::shuffle(dirs, dirs + 4, rng);
        layout.spawnYaw = dirToYawDeg(float(DX[dirs[0]]), float(DZ[dirs[0]]));

        int mainMinX = std::max(5, cx - 7);
        int mainMaxX = std::min(GRID_W - 6, cx + 7);
        int mainMinZ = std::max(5, cz - 7);
        int mainMaxZ = std::min(GRID_H - 6, cz + 7);

        for (int d : dirs) {
            int exitX = cx + DX[d];
            int exitZ = cz + DZ[d];
            int len = 3 + static_cast<int>(rng() % 3);
            auto cells = carveCorridorRun(
                layout, exitX, exitZ, d, len,
                0, Y_MAIN, CEIL_MAIN, ZoneType::YellowCorridor,
                mainMinX, mainMaxX, mainMinZ, mainMaxZ);
            for (auto& p : cells) mainAnchors.push_back(p);
        }

        // Grow Level 0 branching corridor network (staying in inner band so flanks remain open for ramps)
        growSectorNetwork(
            layout, rng, mainAnchors,
            0, Y_MAIN, CEIL_MAIN, ZoneType::YellowCorridor,
            42, mainMinX, mainMaxX, mainMinZ, mainMaxZ, true);

        // 3. Attach Downward Ramp (0 -> -1) + Lower Damp Sector
        int downEX = -1, downEZ = -1, downDir = 0;
        std::vector<std::pair<int, int>> lowerCells;
        bool okDown = attachElevationSector(
            layout, rng, -1, Y_LOWER, CEIL_LOWER,
            ZoneType::RampDown, ZoneType::LowerDamp,
            -1, -1, downEX, downEZ, downDir, lowerCells);
        if (!okDown) continue;

        // 4. Attach Upward Ramp (0 -> +1) + Upper Mezzanine Sector
        int upEX = -1, upEZ = -1, upDir = 0;
        std::vector<std::pair<int, int>> upperCells;
        bool okUp = attachElevationSector(
            layout, rng, +1, Y_UPPER, CEIL_UPPER,
            ZoneType::RampUp, ZoneType::UpperMezzanine,
            downEX, downEZ, upEX, upEZ, upDir, upperCells);
        if (!okUp) continue;

        // 5. Build colliders, low-horror props, ceiling fluorescent lights & showcase viewpoints
        buildCollidersAndPropsAndLights(layout, rng, downEX, downEZ, downDir, upEX, upEZ, upDir);

        // 6. Strict mathematical verification
        layout.stats = verify(layout);
        if (layout.stats.valid) {
            return layout;
        }
    }

    // Fallback (should never happen, but guarantees valid return)
    return generate(20261202u);
}

} // namespace Backrooms
