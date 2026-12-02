#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "Camera.h"
#include "Shader.h"
#include "MazeGenerator.h"
#include "Physics.h"
#include "SceneBuilder.h"
#include "ProceduralTextures.h"
#include "Minimap.h"
#include "HudRenderer.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace Backrooms;

namespace {

constexpr int DEFAULT_W = 1280;
constexpr int DEFAULT_H = 720;
constexpr int MAX_LIGHTS = 16;

struct AppState {
    Camera camera{glm::vec3(0.0f, 1.68f, 0.0f)};
    int fbWidth = DEFAULT_W;
    int fbHeight = DEFAULT_H;

    bool firstMouse = true;
    double lastMouseX = DEFAULT_W * 0.5;
    double lastMouseY = DEFAULT_H * 0.5;
    bool cursorCaptured = true;

    bool flashlightOn = false;
    bool vhsEnabled = true;
    bool regenerateRequested = false;
    bool screenshotRequested = false;
    int manualShotIndex = 1;

    float bobPhase = 0.0f;
    float bobAmount = 0.0f;
};

AppState gApp;

struct SceneFBO {
    GLuint fbo = 0;
    GLuint colorTex = 0;
    GLuint depthRbo = 0;
    int width = 0;
    int height = 0;

    void create(int w, int h) {
        if (w <= 0 || h <= 0) return;
        if (fbo && width == w && height == h) return;
        destroy();
        width = w;
        height = h;

        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);

        glGenTextures(1, &colorTex);
        glBindTexture(GL_TEXTURE_2D, colorTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, colorTex, 0);

        glGenRenderbuffers(1, &depthRbo);
        glBindRenderbuffer(GL_RENDERBUFFER, depthRbo);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, w, h);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, depthRbo);

        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            std::cerr << "ERROR: Scene FBO is incomplete!\n";
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void destroy() {
        if (depthRbo) { glDeleteRenderbuffers(1, &depthRbo); depthRbo = 0; }
        if (colorTex) { glDeleteTextures(1, &colorTex); colorTex = 0; }
        if (fbo)      { glDeleteFramebuffers(1, &fbo); fbo = 0; }
        width = height = 0;
    }
};

bool fileExists(const std::string& path) {
    std::ifstream f(path);
    return f.good();
}

std::string resolveShaderDir(const char* argv0) {
    std::vector<std::string> candidates = {
        "shaders",
        "./shaders",
        "../shaders"
    };
    if (argv0) {
        std::string exePath(argv0);
        size_t pos = exePath.find_last_of("/\\");
        if (pos != std::string::npos) {
            std::string dir = exePath.substr(0, pos);
            candidates.push_back(dir + "/shaders");
            candidates.push_back(dir + "/../shaders");
        }
    }
    for (const auto& dir : candidates) {
        if (fileExists(dir + "/scene.vert") && fileExists(dir + "/scene.frag")) {
            return dir;
        }
    }
    return "shaders";
}

// Save current default framebuffer as lossless 24-bit BMP (zero external image libraries!)
bool saveFramebufferBMP(const std::string& path, int w, int h) {
    if (w <= 0 || h <= 0) return false;
    std::vector<uint8_t> rgb(static_cast<size_t>(w) * h * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());

    int rowStride = (w * 3 + 3) & ~3;
    uint32_t imageSize = static_cast<uint32_t>(rowStride) * static_cast<uint32_t>(h);
    uint32_t fileSize  = 54u + imageSize;

    uint8_t header[54] = {};
    header[0] = 'B'; header[1] = 'M';
    std::memcpy(&header[2],  &fileSize, 4);
    uint32_t offset = 54;
    std::memcpy(&header[10], &offset, 4);
    uint32_t infoSize = 40;
    std::memcpy(&header[14], &infoSize, 4);
    int32_t bw = w, bh = h;
    std::memcpy(&header[18], &bw, 4);
    std::memcpy(&header[22], &bh, 4);
    uint16_t planes = 1, bpp = 24;
    std::memcpy(&header[26], &planes, 2);
    std::memcpy(&header[28], &bpp, 2);
    std::memcpy(&header[34], &imageSize, 4);

    std::ofstream out(path, std::ios::binary);
    if (!out) {
        std::cerr << "Failed to write screenshot: " << path << "\n";
        return false;
    }
    out.write(reinterpret_cast<const char*>(header), 54);

    std::vector<uint8_t> rowBuf(static_cast<size_t>(rowStride), 0);
    for (int y = 0; y < h; ++y) {
        // BMP rows are bottom-to-top, matching glReadPixels order! Convert RGB -> BGR.
        const uint8_t* src = &rgb[static_cast<size_t>(y) * w * 3];
        for (int x = 0; x < w; ++x) {
            rowBuf[x * 3 + 0] = src[x * 3 + 2];
            rowBuf[x * 3 + 1] = src[x * 3 + 1];
            rowBuf[x * 3 + 2] = src[x * 3 + 0];
        }
        out.write(reinterpret_cast<const char*>(rowBuf.data()), rowStride);
    }
    return out.good();
}

void framebufferSizeCallback(GLFWwindow*, int width, int height) {
    gApp.fbWidth = width;
    gApp.fbHeight = height;
    glViewport(0, 0, width, height);
}

void mouseCallback(GLFWwindow*, double xpos, double ypos) {
    if (!gApp.cursorCaptured) return;
    if (gApp.firstMouse) {
        gApp.lastMouseX = xpos;
        gApp.lastMouseY = ypos;
        gApp.firstMouse = false;
    }
    float xoffset = static_cast<float>(xpos - gApp.lastMouseX);
    float yoffset = static_cast<float>(gApp.lastMouseY - ypos);
    gApp.lastMouseX = xpos;
    gApp.lastMouseY = ypos;
    gApp.camera.ProcessMouseMovement(xoffset, yoffset);
}

void scrollCallback(GLFWwindow*, double, double yoffset) {
    gApp.camera.ProcessMouseScroll(static_cast<float>(yoffset));
}

void keyCallback(GLFWwindow* window, int key, int, int action, int) {
    if (action != GLFW_PRESS) return;
    if (key == GLFW_KEY_ESCAPE) {
        glfwSetWindowShouldClose(window, true);
    } else if (key == GLFW_KEY_F) {
        gApp.flashlightOn = !gApp.flashlightOn;
    } else if (key == GLFW_KEY_V) {
        gApp.vhsEnabled = !gApp.vhsEnabled;
    } else if (key == GLFW_KEY_R) {
        gApp.regenerateRequested = true;
    } else if (key == GLFW_KEY_P || key == GLFW_KEY_F12) {
        gApp.screenshotRequested = true;
    } else if (key == GLFW_KEY_TAB) {
        gApp.cursorCaptured = !gApp.cursorCaptured;
        gApp.firstMouse = true;
        glfwSetInputMode(window, GLFW_CURSOR,
                         gApp.cursorCaptured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
    }
}

// Automated non-interactive topology + collision physics verification across N random seeds
int runVerificationSuite(int numSeeds) {
    std::cout << "=== Running Automated Topology & Physics Verification (" << numSeeds << " seeds) ===\n";
    int passed = 0;
    for (int i = 0; i < numSeeds; ++i) {
        uint32_t seed = 10000u + static_cast<uint32_t>(i) * 9973u;
        MazeLayout layout = MazeGenerator::generate(seed);
        const LayoutStats& st = layout.stats;

        bool physOk = Physics::isPositionValid(layout.spawnPos.x, layout.spawnPos.z, layout);

        // Stress-test collision: try ramming into all 4 cardinal directions from every walkable cell
        for (int z = 1; z < GRID_H - 1 && physOk; ++z) {
            for (int x = 1; x < GRID_W - 1 && physOk; ++x) {
                if (!layout.isWalkable(x, z) || layout.at(x, z).hasPillar) continue;
                glm::vec2 c = MazeLayout::cellCenterXZ(x, z);
                glm::vec3 start(c.x, layout.getFloorHeight(c.x, c.y) + Physics::EYE_HEIGHT, c.y);

                const glm::vec2 pushes[4] = {{3.0f, 0.0f}, {-3.0f, 0.0f}, {0.0f, 3.0f}, {0.0f, -3.0f}};
                for (const auto& d : pushes) {
                    glm::vec3 res = Physics::movePlayer(start, d, layout);
                    if (!Physics::isPositionValid(res.x, res.z, layout)) {
                        std::cerr << "FAIL physics boundary at cell (" << x << "," << z << ") seed=" << st.seed << "\n";
                        physOk = false;
                        break;
                    }
                    float floorY = layout.getFloorHeight(res.x, res.z);
                    float ceilY  = layout.getCeilingHeight(res.x, res.z);
                    if (res.y < floorY + 0.5f || res.y > ceilY - 0.25f) {
                        std::cerr << "FAIL vertical clearance at seed=" << st.seed << "\n";
                        physOk = false;
                        break;
                    }
                }
            }
        }

        bool allOk = st.valid && physOk && layout.viewpoints.size() >= 6;
        if (allOk) ++passed;

        if (i < 8 || !allOk) {
            std::cout << "  Seed " << std::setw(6) << st.seed
                      << " | cells=" << st.walkableCells
                      << " | flat=" << st.flatCells
                      << " | down=" << st.rampDownCells
                      << " | up=" << st.rampUpCells
                      << " | corr=" << st.corridorCount
                      << " | turns=" << st.turnCount
                      << " | branches=" << st.branchCount
                      << " | lights=" << st.activeLightCount << "/" << st.lightCount
                      << " | conn=" << (st.fullyConnected ? "OK" : "NO")
                      << " | phys=" << (physOk ? "OK" : "NO")
                      << " | views=" << layout.viewpoints.size()
                      << " => " << (allOk ? "PASS" : "FAIL") << "\n";
        }
    }
    std::cout << "Verification Summary: " << passed << "/" << numSeeds << " PASSED.\n";
    return (passed == numSeeds) ? 0 : 1;
}

void renderFrame(
    const MazeLayout& layout,
    const SceneMesh& sceneMesh,
    const ProceduralTextureSet& textures,
    const Shader& sceneShader,
    const Shader& postShader,
    const Shader& minimapShader,
    const Shader& hudShader,
    SceneFBO& fbo,
    GLuint quadVao,
    Minimap& minimap,
    HudRenderer& hud,
    const Camera& cam,
    float headBobY,
    float timeSec,
    float displayedFps,
    bool flashlightOn,
    bool vhsEnabled,
    int fbWidth,
    int fbHeight)
{
    if (fbWidth <= 0 || fbHeight <= 0) return;

    fbo.create(fbWidth, fbHeight);

    // 1. PASS 1: 3D Backrooms Scene -> HDR FBO
    glBindFramebuffer(GL_FRAMEBUFFER, fbo.fbo);
    glViewport(0, 0, fbWidth, fbHeight);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);

    // Zone-modulated exponential-squared fog (warmer ochre on Level 0/+1, cooler murky slate-olive on Level -1)
    float lowerBlend = std::max(0.0f, std::min(1.0f, (-0.15f - cam.Position.y + Physics::EYE_HEIGHT) / 1.45f));
    glm::vec3 fogColor   = glm::mix(glm::vec3(0.118f, 0.110f, 0.072f),
                                    glm::vec3(0.062f, 0.086f, 0.074f), lowerBlend);
    float fogDensity     = glm::mix(0.068f, 0.086f, lowerBlend);

    glClearColor(fogColor.r, fogColor.g, fogColor.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glm::vec3 renderEye = cam.Position + glm::vec3(0.0f, headBobY, 0.0f);
    glm::mat4 view = glm::lookAt(renderEye, renderEye + cam.Front, cam.Up);
    glm::mat4 proj = glm::perspective(glm::radians(cam.Zoom),
                                      static_cast<float>(fbWidth) / static_cast<float>(fbHeight),
                                      0.08f, 90.0f);
    glm::mat4 model(1.0f);

    sceneShader.use();
    sceneShader.setMat4("uModel", model);
    sceneShader.setMat4("uView", view);
    sceneShader.setMat4("uProjection", proj);
    sceneShader.setVec3("uViewPos", renderEye);
    sceneShader.setVec3("uCamFront", cam.Front);
    sceneShader.setVec3("uCamRight", cam.Right);
    sceneShader.setFloat("uTime", timeSec);
    sceneShader.setInt("uFlashlightOn", flashlightOn ? 1 : 0);
    sceneShader.setVec3("uFogColor", fogColor);
    sceneShader.setFloat("uFogDensity", fogDensity);

    // Bind procedural textures
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, textures.wallpaperTex);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, textures.carpetTex);
    glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, textures.ceilingTex);
    glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, textures.noiseTex);
    sceneShader.setInt("uWallpaperTex", 0);
    sceneShader.setInt("uCarpetTex", 1);
    sceneShader.setInt("uCeilingTex", 2);
    sceneShader.setInt("uNoiseTex", 3);

    // Select up to 16 closest active fluorescent light fixtures
    struct ScoredLight { int idx; float distSq; };
    std::vector<ScoredLight> active;
    active.reserve(layout.lights.size());
    for (int i = 0; i < static_cast<int>(layout.lights.size()); ++i) {
        const auto& lf = layout.lights[i];
        if (lf.style == LightStyle::DeadFixture || lf.baseIntensity <= 0.001f) continue;
        glm::vec3 d = lf.position - renderEye;
        // Slightly weight vertical separation so lights on different floor levels prioritize properly
        float distSq = d.x * d.x + d.z * d.z + (d.y * d.y) * 2.5f;
        active.push_back({i, distSq});
    }
    std::sort(active.begin(), active.end(), [](const ScoredLight& a, const ScoredLight& b) {
        return a.distSq < b.distSq;
    });

    int uploadCount = std::min(MAX_LIGHTS, static_cast<int>(active.size()));
    sceneShader.setInt("uLightCount", uploadCount);
    for (int i = 0; i < uploadCount; ++i) {
        const auto& lf = layout.lights[active[i].idx];
        float intensity = lf.baseIntensity;
        if (lf.style == LightStyle::SubtleFlicker) {
            intensity *= SceneBuilder::computeFlicker(timeSec, lf.phase);
        } else if (lf.style == LightStyle::AnomalousBeacon) {
            intensity *= (0.86f + 0.14f * std::sin(timeSec * 1.4f + lf.phase));
        }

        std::string idxStr = std::to_string(i);
        sceneShader.setVec3("uLightPos[" + idxStr + "]", lf.position);
        sceneShader.setVec3("uLightColor[" + idxStr + "]", lf.baseColor * intensity);
        sceneShader.setVec3("uLightNormal[" + idxStr + "]", lf.normal);
    }

    glBindVertexArray(sceneMesh.vao);
    glDrawArrays(GL_TRIANGLES, 0, sceneMesh.vertexCount);
    glBindVertexArray(0);

    // 2. PASS 2: Fullscreen Tone Mapping + Subtle VHS Camcorder Post-Process
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, fbWidth, fbHeight);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);

    postShader.use();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, fbo.colorTex);
    postShader.setInt("uSceneTex", 0);
    postShader.setFloat("uTime", timeSec);
    postShader.setInt("uVhsEnabled", vhsEnabled ? 1 : 0);
    postShader.setVec2("uResolution", float(fbWidth), float(fbHeight));

    glBindVertexArray(quadVao);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);

    // 3. PASS 3: Top-Right Top-Down Minimap
    minimap.render(minimapShader, fbWidth, fbHeight, cam.Position, cam.Yaw, layout);

    // 4. PASS 4: Top-Left Procedural Camcorder HUD (Live FPS, Camera (x,y,z), Zone, REC Timer)
    hud.begin(fbWidth, fbHeight);

    // Translucent dark backing plate for top-left telemetry (generous width for full seed & area label)
    hud.drawRect(16.0f, 16.0f, 430.0f, 108.0f, {0.03f, 0.035f, 0.03f, 0.66f});
    hud.drawRect(16.0f, 16.0f, 430.0f, 2.0f, {0.72f, 0.66f, 0.38f, 0.72f});

    // Blinking REC dot + elapsed tape time
    int totalSec = static_cast<int>(timeSec);
    int hh = (totalSec / 3600) % 100;
    int mm = (totalSec / 60) % 60;
    int ss = totalSec % 60;
    char recBuf[64];
    std::snprintf(recBuf, sizeof(recBuf), "REC  %02d:%02d:%02d   SEED:%u", hh, mm, ss, layout.stats.seed);
    bool blinkOn = (std::fmod(timeSec, 1.2f) < 0.75f);
    if (blinkOn) {
        hud.drawText(26.0f, 26.0f, 2.0f, "*", {0.96f, 0.22f, 0.18f, 0.96f});
    }
    hud.drawText(44.0f, 26.0f, 2.0f, recBuf, {0.94f, 0.92f, 0.80f, 0.92f});

    char fpsBuf[64];
    std::snprintf(fpsBuf, sizeof(fpsBuf), "FPS: %5.1f  |  LIGHTS:%d", displayedFps, uploadCount);
    hud.drawText(26.0f, 50.0f, 2.0f, fpsBuf, {0.88f, 0.95f, 0.74f, 0.92f});

    char posBuf[96];
    std::snprintf(posBuf, sizeof(posBuf), "POS: (%.2f, %.2f, %.2f)",
                  cam.Position.x, cam.Position.y, cam.Position.z);
    hud.drawText(26.0f, 74.0f, 2.0f, posBuf, {0.95f, 0.90f, 0.68f, 0.95f});

    std::string zoneLine = std::string("AREA: ") + layout.getZoneNameAt(cam.Position.x, cam.Position.z);
    hud.drawText(26.0f, 98.0f, 2.0f, zoneLine, {0.74f, 0.86f, 0.78f, 0.90f});

    // Subtle minimap caption directly underneath top-right minimap
    int mapSize = std::max(170, std::min(248, std::min(fbWidth, fbHeight) / 3));
    float mmLabelX = float(fbWidth - mapSize - 18);
    float mmLabelY = float(mapSize + 24);
    hud.drawRect(mmLabelX, mmLabelY - 2.0f, float(mapSize), 20.0f, {0.03f, 0.035f, 0.03f, 0.58f});
    hud.drawText(mmLabelX + 8.0f, mmLabelY + 3.0f, 1.6f, "MINIMAP  -1|0|+1  RAMPS", {0.84f, 0.80f, 0.60f, 0.88f});

    // Bottom-left compact control bar
    char ctrlBuf[128];
    std::snprintf(ctrlBuf, sizeof(ctrlBuf),
                  "WASD:MOVE  MOUSE:LOOK  F:TORCH[%s]  V:VHS[%s]  R:NEW MAP  P:SHOT  ESC:QUIT",
                  flashlightOn ? "ON" : "OFF", vhsEnabled ? "ON" : "OFF");
    hud.drawRect(16.0f, float(fbHeight) - 34.0f, 728.0f, 22.0f, {0.03f, 0.035f, 0.03f, 0.52f});
    hud.drawText(24.0f, float(fbHeight) - 29.0f, 1.5f, ctrlBuf, {0.82f, 0.80f, 0.68f, 0.82f});

    hud.flush(hudShader);
}

} // namespace

int main(int argc, char** argv) {
    bool verifyMode = false;
    int verifyCount = 30;
    bool captureMode = false;
    std::string captureDir;
    uint32_t forcedSeed = 0;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--verify") {
            verifyMode = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                verifyCount = std::max(1, std::atoi(argv[++i]));
            }
        } else if (arg == "--seed" && i + 1 < argc) {
            forcedSeed = static_cast<uint32_t>(std::strtoul(argv[++i], nullptr, 10));
        } else if (arg == "--capture" && i + 1 < argc) {
            captureMode = true;
            captureDir = argv[++i];
        }
    }

    if (verifyMode) {
        return runVerificationSuite(verifyCount);
    }

    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW\n";
        return -1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    if (captureMode) {
        glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    }

    GLFWwindow* window = glfwCreateWindow(DEFAULT_W, DEFAULT_H, "Backrooms Liminal | Initializing...", nullptr, nullptr);
    if (!window) {
        std::cerr << "Failed to create GLFW window\n";
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(captureMode ? 0 : 1);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "Failed to initialize GLAD\n";
        glfwTerminate();
        return -1;
    }

    glfwGetFramebufferSize(window, &gApp.fbWidth, &gApp.fbHeight);
    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);
    glfwSetCursorPosCallback(window, mouseCallback);
    glfwSetScrollCallback(window, scrollCallback);
    glfwSetKeyCallback(window, keyCallback);

    if (!captureMode) {
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    }

    // Load all standalone .vert/.frag shaders from disk (strictly zero inline GLSL!)
    std::string shaderDir = resolveShaderDir(argc > 0 ? argv[0] : nullptr);
    Shader sceneShader((shaderDir + "/scene.vert").c_str(),     (shaderDir + "/scene.frag").c_str());
    Shader postShader((shaderDir + "/post.vert").c_str(),       (shaderDir + "/post.frag").c_str());
    Shader minimapShader((shaderDir + "/minimap.vert").c_str(), (shaderDir + "/minimap.frag").c_str());
    Shader hudShader((shaderDir + "/hud.vert").c_str(),         (shaderDir + "/hud.frag").c_str());

    if (!sceneShader.valid || !postShader.valid || !minimapShader.valid || !hudShader.valid) {
        std::cerr << "Fatal: Failed to compile one or more external GLSL shaders from: " << shaderDir << "\n";
        glfwTerminate();
        return -1;
    }

    // Fullscreen quad for post-process FBO
    const float quadVerts[] = {
        -1.0f, -1.0f, 0.0f, 0.0f,
         1.0f, -1.0f, 1.0f, 0.0f,
         1.0f,  1.0f, 1.0f, 1.0f,
        -1.0f, -1.0f, 0.0f, 0.0f,
         1.0f,  1.0f, 1.0f, 1.0f,
        -1.0f,  1.0f, 0.0f, 1.0f
    };
    GLuint quadVao = 0, quadVbo = 0;
    glGenVertexArrays(1, &quadVao);
    glGenBuffers(1, &quadVbo);
    glBindVertexArray(quadVao);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quadVerts), quadVerts, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
    glBindVertexArray(0);

    // Generate pure runtime procedural textures (zero external image files!)
    ProceduralTextureSet textures;
    textures.generateAll();

    Minimap minimap;
    minimap.init();

    HudRenderer hud;
    hud.init();

    SceneFBO sceneFbo;
    SceneMesh sceneMesh;
    MazeLayout layout;

    auto rebuildWorld = [&](uint32_t seed) {
        layout = MazeGenerator::generate(seed);
        sceneMesh.destroy();
        auto verts = SceneBuilder::buildVertices(layout);
        sceneMesh = SceneBuilder::uploadMesh(verts);
        minimap.rebuildStatic(layout);

        gApp.camera.Position = layout.spawnPos;
        gApp.camera.SetOrientation(layout.spawnYaw, -2.0f);
        minimap.markExplored(gApp.camera.Position.x, gApp.camera.Position.z);

        std::cout << "[Backrooms] Generated seed=" << layout.stats.seed
                  << " | walkable=" << layout.stats.walkableCells
                  << " | corridors=" << layout.stats.corridorCount
                  << " | turns=" << layout.stats.turnCount
                  << " | branches=" << layout.stats.branchCount
                  << " | ramps(down/up)=" << layout.stats.rampDownCells << "/" << layout.stats.rampUpCells
                  << " | lights(active/total)=" << layout.stats.activeLightCount << "/" << layout.stats.lightCount
                  << " | verts=" << sceneMesh.vertexCount << "\n";
    };

    rebuildWorld(forcedSeed);

    // Automated high-res screenshot capture mode for project documentation
    if (captureMode) {
        std::cout << "[Capture] Rendering " << layout.viewpoints.size()
                  << " showcase viewpoints into: " << captureDir << "\n";
        // Pre-mark traversed corridors around viewpoints so minimap looks lived-in
        for (const auto& vp : layout.viewpoints) {
            minimap.markExplored(vp.position.x, vp.position.z);
        }

        double tBase = glfwGetTime();
        for (size_t i = 0; i < layout.viewpoints.size(); ++i) {
            const auto& vp = layout.viewpoints[i];
            gApp.camera.Position = vp.position;
            gApp.camera.SetOrientation(vp.yaw, vp.pitch);
            minimap.markExplored(vp.position.x, vp.position.z);

            // Render 6 warm-up frames and measure genuine GPU FPS
            double t0 = glfwGetTime();
            float fakeTapeTime = 14.0f + float(i) * 23.5f;
            for (int f = 0; f < 6; ++f) {
                renderFrame(layout, sceneMesh, textures,
                            sceneShader, postShader, minimapShader, hudShader,
                            sceneFbo, quadVao, minimap, hud,
                            gApp.camera, 0.0f, fakeTapeTime + float(f) * 0.016f,
                            120.0f, vp.flashlightOn, vp.vhsOn, gApp.fbWidth, gApp.fbHeight);
                glFinish();
                glfwSwapBuffers(window);
            }
            double t1 = glfwGetTime();
            float measuredFps = static_cast<float>(6.0 / std::max(0.001, t1 - t0));

            // Final frame stamped with genuine measured FPS
            renderFrame(layout, sceneMesh, textures,
                        sceneShader, postShader, minimapShader, hudShader,
                        sceneFbo, quadVao, minimap, hud,
                        gApp.camera, 0.0f, fakeTapeTime + 0.1f,
                        measuredFps, vp.flashlightOn, vp.vhsOn, gApp.fbWidth, gApp.fbHeight);
            glFinish();

            std::string bmpName = vp.filename;
            size_t dot = bmpName.find_last_of('.');
            if (dot != std::string::npos) bmpName = bmpName.substr(0, dot) + ".bmp";
            std::string fullPath = captureDir + "/" + bmpName;

            if (saveFramebufferBMP(fullPath, gApp.fbWidth, gApp.fbHeight)) {
                std::cout << "  [" << (i + 1) << "/" << layout.viewpoints.size() << "] Saved "
                          << fullPath << " (" << vp.name << ", FPS=" << std::fixed << std::setprecision(1)
                          << measuredFps << ", pos=(" << vp.position.x << "," << vp.position.y
                          << "," << vp.position.z << "))\n";
            }
            glfwSwapBuffers(window);
        }
        (void)tBase;
        sceneMesh.destroy();
        sceneFbo.destroy();
        textures.destroyAll();
        minimap.destroy();
        hud.destroy();
        glDeleteBuffers(1, &quadVbo);
        glDeleteVertexArrays(1, &quadVao);
        glfwTerminate();
        return 0;
    }

    // Main interactive first-person game loop
    double lastTime = glfwGetTime();
    double fpsTimer = lastTime;
    int fpsFrames = 0;
    float displayedFps = 60.0f;

    while (!glfwWindowShouldClose(window)) {
        double now = glfwGetTime();
        float dt = static_cast<float>(now - lastTime);
        lastTime = now;
        dt = std::max(0.0001f, std::min(dt, 0.05f)); // Clamp dt to avoid physics jumps

        if (gApp.regenerateRequested) {
            gApp.regenerateRequested = false;
            rebuildWorld(0);
        }

        // First-person WASD movement projected strictly on XZ plane with collision & ramp grounding
        glm::vec3 flatF = gApp.camera.GetFlatForward();
        glm::vec3 flatR = gApp.camera.GetFlatRight();
        glm::vec2 moveDir(0.0f);
        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) moveDir += glm::vec2(flatF.x, flatF.z);
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) moveDir -= glm::vec2(flatF.x, flatF.z);
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) moveDir -= glm::vec2(flatR.x, flatR.z);
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) moveDir += glm::vec2(flatR.x, flatR.z);

        bool moving = false;
        float speed = (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) ? 4.6f : 3.0f;
        float len = glm::length(moveDir);
        if (len > 1e-4f) {
            moveDir /= len;
            moving = true;
            gApp.camera.Position = Physics::movePlayer(gApp.camera.Position, moveDir * (speed * dt), layout);
            minimap.markExplored(gApp.camera.Position.x, gApp.camera.Position.z);
        }

        // Subtle, non-nauseating walking head-bob + quiet idle breathing
        if (moving) {
            float freq = (speed > 3.8f) ? 10.5f : 7.6f;
            gApp.bobPhase += dt * freq;
            gApp.bobAmount = std::min(1.0f, gApp.bobAmount + dt * 5.0f);
        } else {
            gApp.bobAmount = std::max(0.0f, gApp.bobAmount - dt * 5.0f);
        }
        float walkBob = std::sin(gApp.bobPhase) * 0.028f * gApp.bobAmount;
        float idleBreath = std::sin(static_cast<float>(now) * 1.5f) * 0.008f * (1.0f - gApp.bobAmount);
        float headBobY = walkBob + idleBreath;

        // Periodic FPS & window titlebar update (every 0.25s)
        ++fpsFrames;
        if (now - fpsTimer >= 0.25) {
            displayedFps = static_cast<float>(fpsFrames / (now - fpsTimer));
            fpsFrames = 0;
            fpsTimer = now;

            char title[256];
            std::snprintf(title, sizeof(title),
                          "Backrooms Liminal | FPS: %.1f | Pos: (%.2f, %.2f, %.2f) | %s | Seed: %u",
                          displayedFps,
                          gApp.camera.Position.x, gApp.camera.Position.y, gApp.camera.Position.z,
                          layout.getZoneNameAt(gApp.camera.Position.x, gApp.camera.Position.z),
                          layout.stats.seed);
            glfwSetWindowTitle(window, title);
        }

        renderFrame(layout, sceneMesh, textures,
                    sceneShader, postShader, minimapShader, hudShader,
                    sceneFbo, quadVao, minimap, hud,
                    gApp.camera, headBobY, static_cast<float>(now),
                    displayedFps, gApp.flashlightOn, gApp.vhsEnabled,
                    gApp.fbWidth, gApp.fbHeight);

        if (gApp.screenshotRequested) {
            gApp.screenshotRequested = false;
            char shotName[64];
            std::snprintf(shotName, sizeof(shotName), "screenshot_%02d.bmp", gApp.manualShotIndex++);
            if (saveFramebufferBMP(shotName, gApp.fbWidth, gApp.fbHeight)) {
                std::cout << "[Backrooms] Saved screenshot: " << shotName << "\n";
            }
        }

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    sceneMesh.destroy();
    sceneFbo.destroy();
    textures.destroyAll();
    minimap.destroy();
    hud.destroy();
    glDeleteBuffers(1, &quadVbo);
    glDeleteVertexArrays(1, &quadVao);
    glfwTerminate();
    return 0;
}
