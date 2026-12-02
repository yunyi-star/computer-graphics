#include "SceneBuilder.h"

#include <algorithm>
#include <cmath>

namespace Backrooms {

float SceneBuilder::computeFlicker(float t, float phase) {
    float slow = 0.88f + 0.10f * std::sin(t * 2.3f + phase);
    float hum  = 0.04f * std::sin(t * 17.0f + phase * 3.1f);
    float dipWave = std::sin(t * 0.73f + phase * 1.7f) * std::sin(t * 1.91f + phase * 0.5f);
    // smoothstep(0.68, 0.96, dipWave)
    float x = std::max(0.0f, std::min(1.0f, (dipWave - 0.68f) / (0.96f - 0.68f)));
    float dip = (x * x * (3.0f - 2.0f * x)) * 0.42f;
    return std::max(0.42f, std::min(1.05f, slow + hum - dip));
}

namespace {

constexpr int DX[4] = { 1, -1, 0, 0 };
constexpr int DZ[4] = { 0, 0, 1, -1 };

float zoneBaseDampness(ZoneType z) {
    switch (z) {
        case ZoneType::LowerDamp:       return 0.85f;
        case ZoneType::AnomalousAlcove: return 0.78f;
        case ZoneType::RampDown:        return 0.55f;
        case ZoneType::DimPocket:       return 0.48f;
        case ZoneType::YellowCorridor:  return 0.25f;
        case ZoneType::MainLobby:       return 0.16f;
        case ZoneType::RampUp:          return 0.14f;
        case ZoneType::UpperMezzanine:  return 0.10f;
    }
    return 0.2f;
}

float lightStyleToMatId(LightStyle style) {
    switch (style) {
        case LightStyle::NormalWarm:      return 4.0f;
        case LightStyle::SubtleFlicker:   return 4.2f;
        case LightStyle::DeadFixture:     return 4.4f;
        case LightStyle::LowerCool:       return 4.6f;
        case LightStyle::AnomalousBeacon: return 4.8f;
    }
    return 4.0f;
}

class MeshEmitter {
public:
    std::vector<SceneVertex> verts;

    void addQuad(
        const glm::vec3& p0, const glm::vec3& p1, const glm::vec3& p2, const glm::vec3& p3,
        const glm::vec3& expectedNormal,
        const glm::vec2& uv0, const glm::vec2& uv1, const glm::vec2& uv2, const glm::vec2& uv3,
        float matId,
        float ao0, float ao1, float ao2, float ao3,
        float d0, float d1, float d2, float d3,
        float extra = 0.0f)
    {
        glm::vec3 e1 = p1 - p0;
        glm::vec3 e2 = p2 - p0;
        glm::vec3 n = glm::cross(e1, e2);
        float len = glm::length(n);
        if (len < 1e-6f) {
            n = glm::cross(p3 - p0, p2 - p0);
            len = glm::length(n);
            if (len < 1e-6f) return;
        }
        n /= len;

        bool flip = (glm::dot(n, expectedNormal) < 0.0f);
        if (flip) n = -n;

        SceneVertex v0{p0, n, uv0, matId, ao0, d0, extra};
        SceneVertex v1{p1, n, uv1, matId, ao1, d1, extra};
        SceneVertex v2{p2, n, uv2, matId, ao2, d2, extra};
        SceneVertex v3{p3, n, uv3, matId, ao3, d3, extra};

        if (!flip) {
            verts.push_back(v0); verts.push_back(v1); verts.push_back(v2);
            verts.push_back(v0); verts.push_back(v2); verts.push_back(v3);
        } else {
            verts.push_back(v0); verts.push_back(v2); verts.push_back(v1);
            verts.push_back(v0); verts.push_back(v3); verts.push_back(v2);
        }
    }

    void addQuadUniform(
        const glm::vec3& p0, const glm::vec3& p1, const glm::vec3& p2, const glm::vec3& p3,
        const glm::vec3& expectedNormal,
        const glm::vec2& uvMin, const glm::vec2& uvMax,
        float matId, float ao, float damp, float extra = 0.0f)
    {
        addQuad(p0, p1, p2, p3, expectedNormal,
                {uvMin.x, uvMin.y}, {uvMax.x, uvMin.y}, {uvMax.x, uvMax.y}, {uvMin.x, uvMax.y},
                matId, ao, ao, ao, ao, damp, damp, damp, damp, extra);
    }

    // Axis-aligned or oriented box from origin + 3 basis vectors (right, up, fwd)
    void addOrientedBox(
        const glm::vec3& center,
        const glm::vec3& axisX, float halfX,
        const glm::vec3& axisY, float halfY,
        const glm::vec3& axisZ, float halfZ,
        float matId, float ao, float damp, float extra = 0.0f,
        bool skipBackZ = false)
    {
        glm::vec3 x = axisX * halfX;
        glm::vec3 y = axisY * halfY;
        glm::vec3 z = axisZ * halfZ;

        glm::vec3 c000 = center - x - y - z;
        glm::vec3 c100 = center + x - y - z;
        glm::vec3 c110 = center + x + y - z;
        glm::vec3 c010 = center - x + y - z;

        glm::vec3 c001 = center - x - y + z;
        glm::vec3 c101 = center + x - y + z;
        glm::vec3 c111 = center + x + y + z;
        glm::vec3 c011 = center - x + y + z;

        // +Z front face
        addQuadUniform(c001, c101, c111, c011, axisZ, {0,0}, {halfX*2, halfY*2}, matId, ao, damp, extra);
        // -Z back face
        if (!skipBackZ) {
            addQuadUniform(c100, c000, c010, c110, -axisZ, {0,0}, {halfX*2, halfY*2}, matId, ao * 0.85f, damp, extra);
        }
        // +X right face
        addQuadUniform(c101, c100, c110, c111, axisX, {0,0}, {halfZ*2, halfY*2}, matId, ao * 0.92f, damp, extra);
        // -X left face
        addQuadUniform(c000, c001, c011, c010, -axisX, {0,0}, {halfZ*2, halfY*2}, matId, ao * 0.92f, damp, extra);
        // +Y top face
        addQuadUniform(c011, c111, c110, c010, axisY, {0,0}, {halfX*2, halfZ*2}, matId, ao, damp, extra);
        // -Y bottom face
        addQuadUniform(c000, c100, c101, c001, -axisY, {0,0}, {halfX*2, halfZ*2}, matId, ao * 0.80f, damp, extra);
    }
};

// Emit a wall along edge (pBotA -> pBotB) rising to (pTopA -> pTopB), facing inwardNormal,
// subdivided vertically into 3 bands for smooth bottom-up damp creep and contact AO!
void emitDetailedWall(
    MeshEmitter& mesh,
    const glm::vec3& botA, const glm::vec3& botB,
    const glm::vec3& topA, const glm::vec3& topB,
    const glm::vec3& inwardNormal,
    float baseDamp, bool cornerLeftAO, bool cornerRightAO,
    bool emitTrim)
{
    float segLen = glm::length(glm::vec2(botB.x - botA.x, botB.z - botA.z));
    float hA = topA.y - botA.y;
    float hB = topB.y - botB.y;
    float avgH = 0.5f * (hA + hB);

    // 3 vertical bands: [0, 0.22], [0.22, 0.82], [0.82, 1.0]
    float tFrac[4] = {0.0f, 0.22f, 0.82f, 1.0f};
    float aoBand[4] = {0.60f, 0.98f, 1.00f, 0.64f};
    float dampMult[4] = {1.35f, 0.85f, 0.50f, 0.65f};

    float aoL = cornerLeftAO  ? 0.78f : 1.0f;
    float aoR = cornerRightAO ? 0.78f : 1.0f;

    for (int i = 0; i < 3; ++i) {
        float t0 = tFrac[i];
        float t1 = tFrac[i + 1];

        glm::vec3 p0 = glm::mix(botA, topA, t0);
        glm::vec3 p1 = glm::mix(botB, topB, t0);
        glm::vec3 p2 = glm::mix(botB, topB, t1);
        glm::vec3 p3 = glm::mix(botA, topA, t1);

        // Wallpaper UV: repeat nicely horizontally (~1 tile per 1.8m) and vertically (~1 per 1.8m)
        float uMax = segLen / 1.8f;
        float v0 = t0 * (avgH / 1.8f);
        float v1 = t1 * (avgH / 1.8f);

        float d0 = std::min(1.0f, baseDamp * dampMult[i]);
        float d1 = std::min(1.0f, baseDamp * dampMult[i + 1]);

        mesh.addQuad(
            p0, p1, p2, p3, inwardNormal,
            {0.0f, v0}, {uMax, v0}, {uMax, v1}, {0.0f, v1},
            0.0f, // Material 0: Yellow Backrooms Wallpaper
            aoBand[i] * aoL, aoBand[i] * aoR, aoBand[i + 1] * aoR, aoBand[i + 1] * aoL,
            d0, d0, d1, d1, 0.0f
        );
    }

    if (!emitTrim) return;

    // 3D Protruding Baseboard (踢脚线, height 0.14m, depth 0.038m)
    constexpr float BASE_H = 0.14f;
    constexpr float BASE_D = 0.038f;
    glm::vec3 off = inwardNormal * BASE_D;
    glm::vec3 bb0 = botA + off;
    glm::vec3 bb1 = botB + off;
    glm::vec3 bt0 = botA + glm::vec3(0.0f, BASE_H, 0.0f) + off;
    glm::vec3 bt1 = botB + glm::vec3(0.0f, BASE_H, 0.0f) + off;
    glm::vec3 wt0 = botA + glm::vec3(0.0f, BASE_H, 0.0f);
    glm::vec3 wt1 = botB + glm::vec3(0.0f, BASE_H, 0.0f);

    // Front face of baseboard
    mesh.addQuad(
        bb0, bb1, bt1, bt0, inwardNormal,
        {0, 0}, {segLen, 0}, {segLen, BASE_H}, {0, BASE_H},
        3.0f, 0.55f, 0.55f, 0.85f, 0.85f, baseDamp, baseDamp, baseDamp, baseDamp);
    // Top bevel of baseboard
    mesh.addQuad(
        bt0, bt1, wt1, wt0, glm::vec3(0.0f, 1.0f, 0.0f),
        {0, 0}, {segLen, 0}, {segLen, BASE_D}, {0, BASE_D},
        3.0f, 0.90f, 0.90f, 0.65f, 0.65f, baseDamp, baseDamp, baseDamp, baseDamp);

    // Subtle Ceiling Cornice Molding (0.055m tall, 0.030m deep)
    constexpr float CROWN_H = 0.055f;
    constexpr float CROWN_D = 0.030f;
    glm::vec3 coff = inwardNormal * CROWN_D;
    glm::vec3 cb0 = topA - glm::vec3(0.0f, CROWN_H, 0.0f) + coff;
    glm::vec3 cb1 = topB - glm::vec3(0.0f, CROWN_H, 0.0f) + coff;
    glm::vec3 ct0 = topA + coff;
    glm::vec3 ct1 = topB + coff;
    glm::vec3 wcb0 = topA - glm::vec3(0.0f, CROWN_H, 0.0f);
    glm::vec3 wcb1 = topB - glm::vec3(0.0f, CROWN_H, 0.0f);

    mesh.addQuad(
        cb0, cb1, ct1, ct0, inwardNormal,
        {0, 0}, {segLen, 0}, {segLen, CROWN_H}, {0, CROWN_H},
        3.0f, 0.80f, 0.80f, 0.58f, 0.58f, baseDamp * 0.5f, baseDamp * 0.5f, baseDamp * 0.5f, baseDamp * 0.5f);
    mesh.addQuad(
        wcb0, wcb1, cb1, cb0, glm::vec3(0.0f, -1.0f, 0.0f),
        {0, 0}, {segLen, 0}, {segLen, CROWN_D}, {0, CROWN_D},
        3.0f, 0.62f, 0.62f, 0.82f, 0.82f, baseDamp * 0.5f, baseDamp * 0.5f, baseDamp * 0.5f, baseDamp * 0.5f);
}

// Emit a recessed ceiling fluorescent light troffer aligned with cell ceiling slope
void emitFluorescentTroffer(MeshEmitter& mesh, const MazeLayout& layout, const LightFixture& lf) {
    const Cell& c = layout.at(lf.gx, lf.gz);
    float damp = zoneBaseDampness(c.zone);

    glm::vec3 axisX(1.0f, 0.0f, 0.0f);
    glm::vec3 axisZ(0.0f, 0.0f, 1.0f);
    glm::vec3 axisY = -lf.normal; // Points upward into ceiling

    if (c.kind == CellKind::Ramp) {
        float dY = c.ceilY1 - c.ceilY0;
        axisX = glm::normalize(glm::vec3(c.rampDirX * CELL_SIZE, dY, c.rampDirZ * CELL_SIZE));
        axisZ = glm::normalize(glm::cross(axisY, axisX));
    } else {
        // Align long side of fluorescent troffer along corridor direction
        bool openX = layout.canTraverseEdge(lf.gx, lf.gz, lf.gx + 1, lf.gz) ||
                     layout.canTraverseEdge(lf.gx, lf.gz, lf.gx - 1, lf.gz);
        bool openZ = layout.canTraverseEdge(lf.gx, lf.gz, lf.gx, lf.gz + 1) ||
                     layout.canTraverseEdge(lf.gx, lf.gz, lf.gx, lf.gz - 1);
        if (openZ && !openX) {
            axisX = glm::vec3(0.0f, 0.0f, 1.0f);
            axisZ = glm::vec3(-1.0f, 0.0f, 0.0f);
        }
    }

    constexpr float LEN_H = 0.68f;   // 1.36m long fluorescent box
    constexpr float WID_H = 0.28f;   // 0.56m wide
    constexpr float FRAME_T = 0.045f;
    constexpr float DROP = 0.032f;

    glm::vec3 center = lf.panelCenter;

    // 4 metal perimeter frame bars
    // Long bars (+Z and -Z)
    mesh.addOrientedBox(center + axisZ * (WID_H + FRAME_T * 0.5f),
                        axisX, LEN_H + FRAME_T, axisY, DROP * 0.5f, axisZ, FRAME_T * 0.5f,
                        5.0f, 0.90f, damp);
    mesh.addOrientedBox(center - axisZ * (WID_H + FRAME_T * 0.5f),
                        axisX, LEN_H + FRAME_T, axisY, DROP * 0.5f, axisZ, FRAME_T * 0.5f,
                        5.0f, 0.90f, damp);
    // Short end bars (+X and -X)
    mesh.addOrientedBox(center + axisX * (LEN_H + FRAME_T * 0.5f),
                        axisX, FRAME_T * 0.5f, axisY, DROP * 0.5f, axisZ, WID_H,
                        5.0f, 0.90f, damp);
    mesh.addOrientedBox(center - axisX * (LEN_H + FRAME_T * 0.5f),
                        axisX, FRAME_T * 0.5f, axisY, DROP * 0.5f, axisZ, WID_H,
                        5.0f, 0.90f, damp);
    // Thin center mullion divider across acrylic lens
    mesh.addOrientedBox(center - axisY * 0.008f,
                        axisX, 0.014f, axisY, 0.008f, axisZ, WID_H,
                        5.0f, 0.85f, damp);

    // Emissive acrylic diffuser plate facing downward (lf.normal)
    glm::vec3 p0 = center - axisX * LEN_H - axisZ * WID_H - axisY * 0.005f;
    glm::vec3 p1 = center + axisX * LEN_H - axisZ * WID_H - axisY * 0.005f;
    glm::vec3 p2 = center + axisX * LEN_H + axisZ * WID_H - axisY * 0.005f;
    glm::vec3 p3 = center - axisX * LEN_H + axisZ * WID_H - axisY * 0.005f;

    float matId = lightStyleToMatId(lf.style);
    mesh.addQuad(
        p0, p1, p2, p3, lf.normal,
        {0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f},
        matId, 1.0f, 1.0f, 1.0f, 1.0f, damp, damp, damp, damp, lf.phase);
}

// Compute wall basis (center on wall surface at floor height, tangentRight along wall, inwardNormal into room)
void getWallBasis(int gx, int gz, int wallDir, float floorY,
                  glm::vec3& wallBaseCenter, glm::vec3& rightAxis, glm::vec3& inwardNormal)
{
    float x0 = gx * CELL_SIZE, x1 = (gx + 1) * CELL_SIZE;
    float z0 = gz * CELL_SIZE, z1 = (gz + 1) * CELL_SIZE;
    float cx = 0.5f * (x0 + x1);
    float cz = 0.5f * (z0 + z1);

    switch (wallDir) {
        case 0: // +X wall (normal points -X)
            wallBaseCenter = {x1, floorY, cz};
            inwardNormal   = {-1.0f, 0.0f, 0.0f};
            rightAxis      = {0.0f, 0.0f, -1.0f};
            break;
        case 1: // -X wall (normal points +X)
            wallBaseCenter = {x0, floorY, cz};
            inwardNormal   = {1.0f, 0.0f, 0.0f};
            rightAxis      = {0.0f, 0.0f, 1.0f};
            break;
        case 2: // +Z wall (normal points -Z)
            wallBaseCenter = {cx, floorY, z1};
            inwardNormal   = {0.0f, 0.0f, -1.0f};
            rightAxis      = {1.0f, 0.0f, 0.0f};
            break;
        default: // 3: -Z wall (normal points +Z)
            wallBaseCenter = {cx, floorY, z0};
            inwardNormal   = {0.0f, 0.0f, 1.0f};
            rightAxis      = {-1.0f, 0.0f, 0.0f};
            break;
    }
}

// Low-horror Prop 1: Sealed false door (no doorknob, recessed dark wood panel)
void emitSealedDoor(MeshEmitter& mesh, int gx, int gz, int dir, float floorY, float damp) {
    glm::vec3 base, right, normal;
    getWallBasis(gx, gz, dir, floorY, base, right, normal);
    glm::vec3 up(0.0f, 1.0f, 0.0f);

    constexpr float DOOR_W = 1.06f;
    constexpr float DOOR_H = 2.18f;
    constexpr float JAMB_W = 0.09f;
    constexpr float JAMB_D = 0.075f;

    // Left & right jambs + top header frame
    mesh.addOrientedBox(base + right * (-(DOOR_W * 0.5f + JAMB_W * 0.5f)) + up * (DOOR_H * 0.5f) + normal * (JAMB_D * 0.5f),
                        right, JAMB_W * 0.5f, up, DOOR_H * 0.5f, normal, JAMB_D * 0.5f, 3.0f, 0.78f, damp, 0.0f, true);
    mesh.addOrientedBox(base + right * (DOOR_W * 0.5f + JAMB_W * 0.5f) + up * (DOOR_H * 0.5f) + normal * (JAMB_D * 0.5f),
                        right, JAMB_W * 0.5f, up, DOOR_H * 0.5f, normal, JAMB_D * 0.5f, 3.0f, 0.78f, damp, 0.0f, true);
    mesh.addOrientedBox(base + up * (DOOR_H + JAMB_W * 0.5f) + normal * (JAMB_D * 0.5f),
                        right, DOOR_W * 0.5f + JAMB_W, up, JAMB_W * 0.5f, normal, JAMB_D * 0.5f, 3.0f, 0.80f, damp, 0.0f, true);

    // Recessed door leaf (no handle — uncanny sealed passage)
    mesh.addOrientedBox(base + up * (DOOR_H * 0.5f) + normal * 0.024f,
                        right, DOOR_W * 0.5f, up, DOOR_H * 0.5f, normal, 0.024f, 6.0f, 0.74f, damp, 0.0f, true);

    // Subtle upper & lower recessed trim molding on the door leaf
    mesh.addOrientedBox(base + up * 1.56f + normal * 0.052f,
                        right, 0.34f, up, 0.36f, normal, 0.010f, 6.0f, 0.66f, damp, 0.0f, true);
    mesh.addOrientedBox(base + up * 0.62f + normal * 0.052f,
                        right, 0.34f, up, 0.34f, normal, 0.010f, 6.0f, 0.62f, damp, 0.0f, true);
}

// Prop 2: Wall-mounted industrial breaker box + twin vertical conduit pipes to ceiling
void emitBreakerBox(MeshEmitter& mesh, int gx, int gz, int dir, float floorY, float ceilY, float damp) {
    glm::vec3 base, right, normal;
    getWallBasis(gx, gz, dir, floorY, base, right, normal);
    glm::vec3 up(0.0f, 1.0f, 0.0f);

    float boxY = 1.48f;
    glm::vec3 boxCenter = base + right * 0.45f + up * boxY + normal * 0.055f;
    mesh.addOrientedBox(boxCenter, right, 0.22f, up, 0.30f, normal, 0.055f, 5.0f, 0.78f, damp, 0.0f, true);
    // Small front latch plate
    mesh.addOrientedBox(boxCenter + right * 0.14f + normal * 0.058f,
                        right, 0.022f, up, 0.055f, normal, 0.012f, 3.0f, 0.72f, damp, 0.0f, true);

    // Twin conduit pipes running from top of box up to ceiling
    float pipeBot = boxY + 0.30f;
    float pipeTop = ceilY - floorY;
    float pipeH = std::max(0.2f, pipeTop - pipeBot);
    for (float ox : {-0.08f, 0.08f}) {
        mesh.addOrientedBox(base + right * (0.45f + ox) + up * (pipeBot + pipeH * 0.5f) + normal * 0.025f,
                            right, 0.018f, up, pipeH * 0.5f, normal, 0.018f, 5.0f, 0.75f, damp, 0.0f, true);
    }
}

// Low-horror Prop 3: Uncanny wall observation vent slit looking into inaccessible dim shaft
void emitObservationVent(MeshEmitter& mesh, int gx, int gz, int dir, float floorY, float damp) {
    glm::vec3 base, right, normal;
    getWallBasis(gx, gz, dir, floorY, base, right, normal);
    glm::vec3 up(0.0f, 1.0f, 0.0f);

    constexpr float W = 1.10f;
    constexpr float H = 0.62f;
    constexpr float FRAME = 0.045f;
    float centerY = 1.68f;
    glm::vec3 c = base + up * centerY;

    // Dark recessed interior backdrop (material 9 = eerie dark shaft with faint unreachable slit glow)
    glm::vec3 p0 = c - right * (W * 0.5f) - up * (H * 0.5f) + normal * 0.012f;
    glm::vec3 p1 = c + right * (W * 0.5f) - up * (H * 0.5f) + normal * 0.012f;
    glm::vec3 p2 = c + right * (W * 0.5f) + up * (H * 0.5f) + normal * 0.012f;
    glm::vec3 p3 = c - right * (W * 0.5f) + up * (H * 0.5f) + normal * 0.012f;
    mesh.addQuad(p0, p1, p2, p3, normal,
                 {0, 0}, {1, 0}, {1, 1}, {0, 1},
                 9.0f, 0.9f, 0.9f, 0.9f, 0.9f, damp, damp, damp, damp, float(gx * 31 + gz));

    // Perimeter metal frame
    mesh.addOrientedBox(c + up * (H * 0.5f + FRAME * 0.5f) + normal * 0.030f,
                        right, W * 0.5f + FRAME, up, FRAME * 0.5f, normal, 0.030f, 7.0f, 0.75f, damp, 0.0f, true);
    mesh.addOrientedBox(c - up * (H * 0.5f + FRAME * 0.5f) + normal * 0.030f,
                        right, W * 0.5f + FRAME, up, FRAME * 0.5f, normal, 0.030f, 7.0f, 0.75f, damp, 0.0f, true);
    mesh.addOrientedBox(c - right * (W * 0.5f + FRAME * 0.5f) + normal * 0.030f,
                        right, FRAME * 0.5f, up, H * 0.5f, normal, 0.030f, 7.0f, 0.75f, damp, 0.0f, true);
    mesh.addOrientedBox(c + right * (W * 0.5f + FRAME * 0.5f) + normal * 0.030f,
                        right, FRAME * 0.5f, up, H * 0.5f, normal, 0.030f, 7.0f, 0.75f, damp, 0.0f, true);

    // 6 horizontal louver slats across the observation slit
    for (int i = 0; i < 6; ++i) {
        float fy = -H * 0.42f + (H * 0.84f) * (float(i) / 5.0f);
        mesh.addOrientedBox(c + up * fy + normal * 0.038f,
                            right, W * 0.49f, up, 0.015f, normal, 0.022f, 7.0f, 0.70f, damp, 0.0f, true);
    }
    // Center vertical mullion bar
    mesh.addOrientedBox(c + normal * 0.042f,
                        right, 0.018f, up, H * 0.5f, normal, 0.020f, 7.0f, 0.72f, damp, 0.0f, true);
}

// Prop 4: Hanging backlit corridor sign box above ramp entrance
void emitOverheadSign(MeshEmitter& mesh, int gx, int gz, int rampDir, int signType, float ceilY, float damp) {
    glm::vec2 centerXZ = MazeLayout::cellCenterXZ(gx, gz);
    glm::vec3 fwd(static_cast<float>(DX[rampDir]), 0.0f, static_cast<float>(DZ[rampDir]));
    glm::vec3 right(-fwd.z, 0.0f, fwd.x);
    glm::vec3 up(0.0f, 1.0f, 0.0f);

    // Position near the edge leading into the ramp, suspended 0.24m below ceiling
    glm::vec3 signPos(centerXZ.x + fwd.x * (CELL_SIZE * 0.36f),
                      ceilY - 0.24f,
                      centerXZ.y + fwd.z * (CELL_SIZE * 0.36f));

    constexpr float HALF_W = 0.42f;
    constexpr float HALF_H = 0.12f;
    constexpr float HALF_D = 0.045f;

    // Two thin ceiling suspension rods
    for (float sx : {-0.28f, 0.28f}) {
        mesh.addOrientedBox(signPos + right * sx + up * (HALF_H + 0.06f),
                            right, 0.010f, up, 0.06f, fwd, 0.010f, 5.0f, 0.80f, damp);
    }
    // Aluminum sign housing
    mesh.addOrientedBox(signPos, right, HALF_W, up, HALF_H, fwd, HALF_D, 5.0f, 0.85f, damp);

    // Backlit glowing face facing BACK toward approaching player (-fwd)
    glm::vec3 faceC = signPos - fwd * (HALF_D + 0.004f);
    glm::vec3 p0 = faceC - right * (HALF_W - 0.025f) - up * (HALF_H - 0.022f);
    glm::vec3 p1 = faceC + right * (HALF_W - 0.025f) - up * (HALF_H - 0.022f);
    glm::vec3 p2 = faceC + right * (HALF_W - 0.025f) + up * (HALF_H - 0.022f);
    glm::vec3 p3 = faceC - right * (HALF_W - 0.025f) + up * (HALF_H - 0.022f);
    mesh.addQuad(p0, p1, p2, p3, -fwd,
                 {0, 0}, {1, 0}, {1, 1}, {0, 1},
                 8.0f, 1.0f, 1.0f, 1.0f, 1.0f, damp, damp, damp, damp, float(signType));
}

} // namespace

std::vector<SceneVertex> SceneBuilder::buildVertices(const MazeLayout& layout) {
    MeshEmitter mesh;
    mesh.verts.reserve(65536);

    for (int gz = 0; gz < GRID_H; ++gz) {
        for (int gx = 0; gx < GRID_W; ++gx) {
            const Cell& c = layout.at(gx, gz);
            if (c.kind == CellKind::Solid) continue;

            float x0 = gx * CELL_SIZE;
            float x1 = (gx + 1) * CELL_SIZE;
            float z0 = gz * CELL_SIZE;
            float z1 = (gz + 1) * CELL_SIZE;
            float xm = 0.5f * (x0 + x1);
            float zm = 0.5f * (z0 + z1);
            float damp = zoneBaseDampness(c.zone);

            // Corner heights (exact continuous values on both Flat and Ramp cells!)
            float fy00 = layout.cornerFloorY(gx, gz, 0, 0);
            float fy10 = layout.cornerFloorY(gx, gz, 1, 0);
            float fy11 = layout.cornerFloorY(gx, gz, 1, 1);
            float fy01 = layout.cornerFloorY(gx, gz, 0, 1);
            float fyM  = 0.25f * (fy00 + fy10 + fy11 + fy01);

            float cy00 = layout.cornerCeilY(gx, gz, 0, 0);
            float cy10 = layout.cornerCeilY(gx, gz, 1, 0);
            float cy11 = layout.cornerCeilY(gx, gz, 1, 1);
            float cy01 = layout.cornerCeilY(gx, gz, 0, 1);
            float cyM  = 0.25f * (cy00 + cy10 + cy11 + cy01);

            // Check which edges are walled for soft corner AO
            bool wallPX = !layout.canTraverseEdge(gx, gz, gx + 1, gz);
            bool wallNX = !layout.canTraverseEdge(gx, gz, gx - 1, gz);
            bool wallPZ = !layout.canTraverseEdge(gx, gz, gx, gz + 1);
            bool wallNZ = !layout.canTraverseEdge(gx, gz, gx, gz - 1);

            auto cornerAO = [](bool wA, bool wB, float edgeAO, float cornerVal) {
                if (wA && wB) return cornerVal;
                if (wA || wB) return edgeAO;
                return 0.98f;
            };

            // 1. FLOOR (subdivided 2x2 around cell center for crisp wall contact AO)
            {
                float ao00 = cornerAO(wallNX, wallNZ, 0.72f, 0.56f);
                float ao10 = cornerAO(wallPX, wallNZ, 0.72f, 0.56f);
                float ao11 = cornerAO(wallPX, wallPZ, 0.72f, 0.56f);
                float ao01 = cornerAO(wallNX, wallPZ, 0.72f, 0.56f);

                float aoL  = wallNX ? 0.68f : 1.0f;
                float aoR  = wallPX ? 0.68f : 1.0f;
                float aoB  = wallNZ ? 0.68f : 1.0f;
                float aoT  = wallPZ ? 0.68f : 1.0f;
                float aoC  = c.hasPillar ? 0.65f : 1.0f;

                glm::vec3 f00(x0, fy00, z0), f10(x1, fy10, z0), f11(x1, fy11, z1), f01(x0, fy01, z1);
                glm::vec3 fM0(xm, 0.5f * (fy00 + fy10), z0);
                glm::vec3 f1M(x1, 0.5f * (fy10 + fy11), zm);
                glm::vec3 fM1(xm, 0.5f * (fy01 + fy11), z1);
                glm::vec3 f0M(x0, 0.5f * (fy00 + fy01), zm);
                glm::vec3 fC(xm, fyM, zm);

                glm::vec3 upHint(0.0f, 1.0f, 0.0f);
                float uvScale = 0.5f; // 1 UV unit per 2m
                auto fuv = [&](const glm::vec3& p) { return glm::vec2(p.x * uvScale, p.z * uvScale); };

                // 4 sub-quads
                mesh.addQuad(f00, fM0, fC, f0M, upHint, fuv(f00), fuv(fM0), fuv(fC), fuv(f0M),
                             1.0f, ao00, aoB, aoC, aoL, damp, damp, damp, damp);
                mesh.addQuad(fM0, f10, f1M, fC, upHint, fuv(fM0), fuv(f10), fuv(f1M), fuv(fC),
                             1.0f, aoB, ao10, aoR, aoC, damp, damp, damp, damp);
                mesh.addQuad(fC, f1M, f11, fM1, upHint, fuv(fC), fuv(f1M), fuv(f11), fuv(fM1),
                             1.0f, aoC, aoR, ao11, aoT, damp, damp, damp, damp);
                mesh.addQuad(f0M, fC, fM1, f01, upHint, fuv(f0M), fuv(fC), fuv(fM1), fuv(f01),
                             1.0f, aoL, aoC, aoT, ao01, damp, damp, damp, damp);
            }

            // 2. CEILING (subdivided 2x2 for soft corner AO)
            {
                float ao00 = cornerAO(wallNX, wallNZ, 0.76f, 0.62f);
                float ao10 = cornerAO(wallPX, wallNZ, 0.76f, 0.62f);
                float ao11 = cornerAO(wallPX, wallPZ, 0.76f, 0.62f);
                float ao01 = cornerAO(wallNX, wallPZ, 0.76f, 0.62f);

                float aoL  = wallNX ? 0.74f : 1.0f;
                float aoR  = wallPX ? 0.74f : 1.0f;
                float aoB  = wallNZ ? 0.74f : 1.0f;
                float aoT  = wallPZ ? 0.74f : 1.0f;
                float aoC  = 1.0f;

                glm::vec3 c00(x0, cy00, z0), c10(x1, cy10, z0), c11(x1, cy11, z1), c01(x0, cy01, z1);
                glm::vec3 cM0(xm, 0.5f * (cy00 + cy10), z0);
                glm::vec3 c1M(x1, 0.5f * (cy10 + cy11), zm);
                glm::vec3 cM1(xm, 0.5f * (cy01 + cy11), z1);
                glm::vec3 c0M(x0, 0.5f * (cy00 + cy01), zm);
                glm::vec3 cC(xm, cyM, zm);

                glm::vec3 dnHint(0.0f, -1.0f, 0.0f);
                // Ceiling tile grid: 1 tile = 0.60m -> 6 tiles per 3.6m cell
                float tileScale = 1.0f / 0.60f;
                auto cuv = [&](const glm::vec3& p) { return glm::vec2(p.x * tileScale, p.z * tileScale); };

                mesh.addQuad(c00, c0M, cC, cM0, dnHint, cuv(c00), cuv(c0M), cuv(cC), cuv(cM0),
                             2.0f, ao00, aoL, aoC, aoB, damp, damp, damp, damp);
                mesh.addQuad(cM0, cC, c1M, c10, dnHint, cuv(cM0), cuv(cC), cuv(c1M), cuv(c10),
                             2.0f, aoB, aoC, aoR, ao10, damp, damp, damp, damp);
                mesh.addQuad(cC, cM1, c11, c1M, dnHint, cuv(cC), cuv(cM1), cuv(c11), cuv(c1M),
                             2.0f, aoC, aoT, ao11, aoR, damp, damp, damp, damp);
                mesh.addQuad(c0M, c01, cM1, cC, dnHint, cuv(c0M), cuv(c01), cuv(cM1), cuv(cC),
                             2.0f, aoL, ao01, aoT, aoC, damp, damp, damp, damp);
            }

            // 3. WALLS & CEILING HEIGHT TRANSITION LINTELS
            struct EdgeInfo {
                int nx, nz;
                glm::vec3 botA, botB, topA, topB;
                glm::vec3 inwardNormal;
                bool cornerL, cornerR;
            };
            EdgeInfo edges[4] = {
                // 0: +X edge (z0 -> z1, normal -X)
                { gx + 1, gz, {x1, fy10, z0}, {x1, fy11, z1}, {x1, cy10, z0}, {x1, cy11, z1},
                  {-1, 0, 0}, wallNZ, wallPZ },
                // 1: -X edge (z1 -> z0, normal +X)
                { gx - 1, gz, {x0, fy01, z1}, {x0, fy00, z0}, {x0, cy01, z1}, {x0, cy00, z0},
                  { 1, 0, 0}, wallPZ, wallNZ },
                // 2: +Z edge (x1 -> x0, normal -Z)
                { gx, gz + 1, {x1, fy11, z1}, {x0, fy01, z1}, {x1, cy11, z1}, {x0, cy01, z1},
                  { 0, 0, -1}, wallPX, wallNX },
                // 3: -Z edge (x0 -> x1, normal +Z)
                { gx, gz - 1, {x0, fy00, z0}, {x1, fy10, z0}, {x0, cy00, z0}, {x1, cy10, z0},
                  { 0, 0, 1}, wallNX, wallPX }
            };

            for (int d = 0; d < 4; ++d) {
                const auto& e = edges[d];
                if (!layout.canTraverseEdge(gx, gz, e.nx, e.nz)) {
                    // Full solid floor-to-ceiling wall with baseboard & ceiling trim
                    emitDetailedWall(mesh, e.botA, e.botB, e.topA, e.topB,
                                     e.inwardNormal, damp, e.cornerL, e.cornerR, true);
                } else {
                    // Check if neighbor ceiling is lower -> emit vertical lintel header so there's ZERO gap!
                    int dx = e.nx - gx, dz = e.nz - gz;
                    float myCeil = layout.edgeCeilY(gx, gz, dx, dz);
                    float nbCeil = layout.edgeCeilY(e.nx, e.nz, -dx, -dz);
                    if (myCeil > nbCeil + 0.01f) {
                        glm::vec3 lBotA = e.topA; lBotA.y = nbCeil;
                        glm::vec3 lBotB = e.topB; lBotB.y = nbCeil;
                        emitDetailedWall(mesh, lBotA, lBotB, e.topA, e.topB,
                                         e.inwardNormal, damp * 0.5f, false, false, false);
                    }
                }
            }

            // 4. INTERIOR ARCHITECTURAL PILLAR (matches Physics AABB half-width 0.36m!)
            if (c.hasPillar) {
                constexpr float PH = 0.36f;
                float px0 = xm - PH, px1 = xm + PH;
                float pz0 = zm - PH, pz1 = zm + PH;
                float fy = c.floorY0;
                float cy = c.ceilY0;

                // 4 outward-facing wallpaper faces of the square column with wraparound baseboards
                emitDetailedWall(mesh, {px1, fy, pz1}, {px1, fy, pz0}, {px1, cy, pz1}, {px1, cy, pz0},
                                 { 1, 0, 0}, damp, true, true, true);
                emitDetailedWall(mesh, {px0, fy, pz0}, {px0, fy, pz1}, {px0, cy, pz0}, {px0, cy, pz1},
                                 {-1, 0, 0}, damp, true, true, true);
                emitDetailedWall(mesh, {px0, fy, pz1}, {px1, fy, pz1}, {px0, cy, pz1}, {px1, cy, pz1},
                                 { 0, 0, 1}, damp, true, true, true);
                emitDetailedWall(mesh, {px1, fy, pz0}, {px0, fy, pz0}, {px1, cy, pz0}, {px0, cy, pz0},
                                 { 0, 0,-1}, damp, true, true, true);
            }

            // 5. WALL-MOUNTED LOW-HORROR & ENVIRONMENTAL PROPS
            if (c.sealedDoorDir >= 0) {
                emitSealedDoor(mesh, gx, gz, c.sealedDoorDir, c.floorY0, damp);
            }
            if (c.breakerDir >= 0) {
                emitBreakerBox(mesh, gx, gz, c.breakerDir, c.floorY0, c.ceilY0, damp);
            }
            if (c.ventSlitDir >= 0) {
                emitObservationVent(mesh, gx, gz, c.ventSlitDir, c.floorY0, damp);
            }
            if (c.signDir >= 0) {
                emitOverheadSign(mesh, gx, gz, c.signDir, c.signType, c.ceilY0, damp);
            }
        }
    }

    // 6. CEILING FLUORESCENT LIGHT TROFFERS (matching 1-to-1 with layout.lights!)
    for (const auto& lf : layout.lights) {
        emitFluorescentTroffer(mesh, layout, lf);
    }

    return mesh.verts;
}

SceneMesh SceneBuilder::uploadMesh(const std::vector<SceneVertex>& verts) {
    SceneMesh sm;
    sm.vertexCount = static_cast<GLsizei>(verts.size());
    glGenVertexArrays(1, &sm.vao);
    glGenBuffers(1, &sm.vbo);

    glBindVertexArray(sm.vao);
    glBindBuffer(GL_ARRAY_BUFFER, sm.vbo);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(verts.size() * sizeof(SceneVertex)),
                 verts.data(), GL_STATIC_DRAW);

    constexpr GLsizei stride = sizeof(SceneVertex);
    // location 0: pos (vec3)
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)offsetof(SceneVertex, pos));
    // location 1: normal (vec3)
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)offsetof(SceneVertex, normal));
    // location 2: uv (vec2)
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void*)offsetof(SceneVertex, uv));
    // location 3: attributes (vec4: materialId, ao, dampness, extra)
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, stride, (void*)offsetof(SceneVertex, materialId));

    glBindVertexArray(0);
    return sm;
}

} // namespace Backrooms
