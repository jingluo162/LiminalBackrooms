#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "Camera.h"
#include "Shader.h"

namespace {

constexpr int MAZE_WIDTH = 21;
constexpr int MAZE_HEIGHT = 21;
constexpr float CELL_SIZE = 3.15f;
constexpr float CEILING_HEIGHT = 3.05f;
constexpr float EYE_HEIGHT = 1.62f;
constexpr float PLAYER_RADIUS = 0.30f;
constexpr int MAX_LIGHTS = 12;

struct Vertex {
    glm::vec3 position;
    glm::vec3 normal;
    glm::vec2 uv;
    float material;
};

struct MiniVertex {
    glm::vec2 position;
    glm::vec3 color;
};

struct CaptureView {
    glm::ivec2 cameraCell;
    glm::ivec2 targetCell;
    float pitch;
};

void pushVertex(std::vector<Vertex>& output, const glm::vec3& position,
                const glm::vec3& normal, const glm::vec2& uv, float material) {
    output.push_back({position, normal, uv, material});
}

void addQuad(std::vector<Vertex>& output,
             const glm::vec3& a, const glm::vec3& b,
             const glm::vec3& c, const glm::vec3& d,
             const glm::vec3& normal, float material,
             const glm::vec2& uvScale = glm::vec2(1.0f)) {
    pushVertex(output, a, normal, glm::vec2(0.0f, 0.0f), material);
    pushVertex(output, b, normal, glm::vec2(uvScale.x, 0.0f), material);
    pushVertex(output, c, normal, uvScale, material);
    pushVertex(output, a, normal, glm::vec2(0.0f, 0.0f), material);
    pushVertex(output, c, normal, uvScale, material);
    pushVertex(output, d, normal, glm::vec2(0.0f, uvScale.y), material);
}

void addMiniQuad(std::vector<MiniVertex>& output, float left, float bottom,
                 float right, float top, const glm::vec3& color) {
    output.push_back({glm::vec2(left, bottom), color});
    output.push_back({glm::vec2(right, bottom), color});
    output.push_back({glm::vec2(right, top), color});
    output.push_back({glm::vec2(left, bottom), color});
    output.push_back({glm::vec2(right, top), color});
    output.push_back({glm::vec2(left, top), color});
}

class Maze {
public:
    explicit Maze(std::uint32_t seed) : seed_(seed), cells_(MAZE_WIDTH * MAZE_HEIGHT, 0) {
        generate();
        chooseLights();
        buildGeometry();
    }

    bool isOpen(int x, int z) const {
        return x >= 0 && x < MAZE_WIDTH && z >= 0 && z < MAZE_HEIGHT
               && cells_[index(x, z)] != 0;
    }

    int degree(int x, int z) const {
        int result = 0;
        result += isOpen(x + 1, z) ? 1 : 0;
        result += isOpen(x - 1, z) ? 1 : 0;
        result += isOpen(x, z + 1) ? 1 : 0;
        result += isOpen(x, z - 1) ? 1 : 0;
        return result;
    }

    glm::vec3 cellCenter(const glm::ivec2& cell) const {
        const float halfWidth = MAZE_WIDTH * CELL_SIZE * 0.5f;
        const float halfHeight = MAZE_HEIGHT * CELL_SIZE * 0.5f;
        const float x = (static_cast<float>(cell.x) + 0.5f) * CELL_SIZE - halfWidth;
        const float z = (static_cast<float>(cell.y) + 0.5f) * CELL_SIZE - halfHeight;
        return glm::vec3(x, floorHeight(x, z), z);
    }

    glm::ivec2 worldToCell(float x, float z) const {
        const float halfWidth = MAZE_WIDTH * CELL_SIZE * 0.5f;
        const float halfHeight = MAZE_HEIGHT * CELL_SIZE * 0.5f;
        return glm::ivec2(static_cast<int>(std::floor((x + halfWidth) / CELL_SIZE)),
                          static_cast<int>(std::floor((z + halfHeight) / CELL_SIZE)));
    }

    float floorHeight(float /*x*/, float z) const {
        const float span = MAZE_HEIGHT * CELL_SIZE;
        const float t = glm::clamp((z + span * 0.5f) / span, 0.0f, 1.0f);
        if (t < 0.20f) {
            return 0.0f;
        }
        if (t < 0.38f) {
            const float ramp = (t - 0.20f) / 0.18f;
            return 1.12f * ramp;
        }
        if (t < 0.60f) {
            return 1.12f;
        }
        if (t < 0.80f) {
            const float ramp = (t - 0.60f) / 0.20f;
            return glm::mix(1.12f, 0.18f, ramp);
        }
        return 0.18f;
    }

    bool collides(float x, float z, float radius) const {
        constexpr int SAMPLE_COUNT = 12;
        for (int i = 0; i < SAMPLE_COUNT; ++i) {
            const float angle = glm::two_pi<float>() * static_cast<float>(i)
                                / static_cast<float>(SAMPLE_COUNT);
            const float sampleX = x + std::cos(angle) * radius;
            const float sampleZ = z + std::sin(angle) * radius;
            const glm::ivec2 cell = worldToCell(sampleX, sampleZ);
            if (!isOpen(cell.x, cell.y)) {
                return true;
            }
        }
        return false;
    }

    glm::ivec2 spawnCell() const { return glm::ivec2(1, 1); }

    std::vector<glm::ivec2> openNeighbors(const glm::ivec2& cell) const {
        static const std::array<glm::ivec2, 4> directions = {
            glm::ivec2(1, 0), glm::ivec2(-1, 0),
            glm::ivec2(0, 1), glm::ivec2(0, -1)
        };
        std::vector<glm::ivec2> result;
        for (const glm::ivec2& direction : directions) {
            const glm::ivec2 next = cell + direction;
            if (isOpen(next.x, next.y)) {
                result.push_back(next);
            }
        }
        return result;
    }

    const std::vector<Vertex>& vertices() const { return vertices_; }
    const std::vector<glm::vec3>& lightPositions() const { return lightPositions_; }
    const std::vector<glm::vec3>& lightColors() const { return lightColors_; }
    const std::vector<glm::ivec2>& openCells() const { return openCells_; }
    int branchCount() const { return branchCount_; }
    int deadEndCount() const { return deadEndCount_; }
    std::uint32_t seed() const { return seed_; }

    std::vector<CaptureView> captureViews() const {
        static const std::array<glm::ivec2, 4> directions = {
            glm::ivec2(1, 0), glm::ivec2(-1, 0),
            glm::ivec2(0, 1), glm::ivec2(0, -1)
        };

        auto bestTarget = [&](const glm::ivec2& cell, bool preferPositiveZ) {
            glm::ivec2 best = cell;
            int bestScore = -1;
            for (const glm::ivec2& direction : directions) {
                int run = 0;
                glm::ivec2 cursor = cell + direction;
                while (isOpen(cursor.x, cursor.y)) {
                    ++run;
                    cursor += direction;
                }
                int score = run * 10;
                if (preferPositiveZ && direction.y > 0) {
                    score += 8;
                }
                if (score > bestScore && isOpen(cell.x + direction.x, cell.y + direction.y)) {
                    bestScore = score;
                    best = cell + direction;
                }
            }
            return best;
        };

        std::vector<glm::ivec2> used;
        auto selectRow = [&](float targetRow, bool branch, bool preferVertical) {
            glm::ivec2 best = openCells_.front();
            float bestScore = std::numeric_limits<float>::max();
            for (const glm::ivec2& cell : openCells_) {
                if (branch && degree(cell.x, cell.y) < 3) {
                    continue;
                }
                if (std::find(used.begin(), used.end(), cell) != used.end()) {
                    continue;
                }
                const float row = (static_cast<float>(cell.y) + 0.5f) / MAZE_HEIGHT;
                float score = std::abs(row - targetRow);
                if (preferVertical && (isOpen(cell.x, cell.y + 1) || isOpen(cell.x, cell.y - 1))) {
                    score -= 0.09f;
                }
                if (degree(cell.x, cell.y) >= 3) {
                    score -= branch ? 0.18f : 0.025f;
                }
                if (score < bestScore) {
                    bestScore = score;
                    best = cell;
                }
            }
            used.push_back(best);
            return best;
        };

        std::vector<CaptureView> result;
        const glm::ivec2 entry = spawnCell();
        used.push_back(entry);
        result.push_back({entry, bestTarget(entry, false), -4.0f});

        const glm::ivec2 rising = selectRow(0.30f, false, true);
        result.push_back({rising, bestTarget(rising, true), -10.0f});

        const glm::ivec2 branch = selectRow(0.48f, true, false);
        result.push_back({branch, bestTarget(branch, false), -5.0f});

        const glm::ivec2 upper = selectRow(0.54f, false, false);
        result.push_back({upper, bestTarget(upper, false), -4.0f});

        const glm::ivec2 descending = selectRow(0.70f, false, true);
        result.push_back({descending, bestTarget(descending, true), -10.0f});

        if (!falseDoorCells_.empty()) {
            const glm::ivec2 door = falseDoorCells_.back();
            const std::vector<glm::ivec2> neighbors = openNeighbors(door);
            const glm::ivec2 camera = neighbors.empty() ? door : neighbors.front();
            result.push_back({camera, door, -4.0f});
        } else {
            const glm::ivec2 deep = selectRow(0.90f, false, false);
            result.push_back({deep, bestTarget(deep, false), -4.0f});
        }
        return result;
    }

private:
    std::uint32_t seed_;
    std::vector<int> cells_;
    std::vector<glm::ivec2> openCells_;
    std::vector<Vertex> vertices_;
    std::vector<glm::vec3> lightPositions_;
    std::vector<glm::vec3> lightColors_;
    std::vector<glm::ivec2> falseDoorCells_;
    int branchCount_ = 0;
    int deadEndCount_ = 0;

    static int index(int x, int z) { return z * MAZE_WIDTH + x; }

    void generate() {
        std::mt19937 random(seed_);
        std::vector<glm::ivec2> stack;
        cells_[index(1, 1)] = 1;
        stack.push_back(glm::ivec2(1, 1));

        const std::array<glm::ivec2, 4> baseDirections = {
            glm::ivec2(2, 0), glm::ivec2(-2, 0),
            glm::ivec2(0, 2), glm::ivec2(0, -2)
        };

        while (!stack.empty()) {
            const glm::ivec2 current = stack.back();
            std::array<glm::ivec2, 4> directions = baseDirections;
            std::shuffle(directions.begin(), directions.end(), random);
            bool carved = false;

            for (const glm::ivec2& direction : directions) {
                const glm::ivec2 next = current + direction;
                if (next.x <= 0 || next.x >= MAZE_WIDTH - 1
                    || next.y <= 0 || next.y >= MAZE_HEIGHT - 1
                    || cells_[index(next.x, next.y)] != 0) {
                    continue;
                }
                const glm::ivec2 between = current + direction / 2;
                cells_[index(between.x, between.y)] = 1;
                cells_[index(next.x, next.y)] = 1;
                stack.push_back(next);
                carved = true;
                break;
            }

            if (!carved) {
                stack.pop_back();
            }
        }

        // A few deterministic random loops make the space less maze-like and more liminal.
        std::uniform_int_distribution<int> xDistribution(1, MAZE_WIDTH - 2);
        std::uniform_int_distribution<int> zDistribution(1, MAZE_HEIGHT - 2);
        int loopsAdded = 0;
        for (int attempt = 0; attempt < 400 && loopsAdded < 18; ++attempt) {
            const int x = xDistribution(random);
            const int z = zDistribution(random);
            if (isOpen(x, z)) {
                continue;
            }
            const bool horizontal = isOpen(x - 1, z) && isOpen(x + 1, z);
            const bool vertical = isOpen(x, z - 1) && isOpen(x, z + 1);
            if (horizontal != vertical) {
                cells_[index(x, z)] = 1;
                ++loopsAdded;
            }
        }

        for (int z = 1; z < MAZE_HEIGHT - 1; ++z) {
            for (int x = 1; x < MAZE_WIDTH - 1; ++x) {
                if (isOpen(x, z)) {
                    openCells_.push_back(glm::ivec2(x, z));
                    const int connections = degree(x, z);
                    branchCount_ += connections >= 3 ? 1 : 0;
                    deadEndCount_ += connections == 1 ? 1 : 0;
                }
            }
        }
    }

    void chooseLights() {
        std::vector<glm::ivec2> candidates = openCells_;
        std::mt19937 random(seed_ ^ 0x9e3779b9U);
        std::shuffle(candidates.begin(), candidates.end(), random);

        std::vector<glm::ivec2> chosen;
        for (const glm::ivec2& candidate : candidates) {
            if (degree(candidate.x, candidate.y) < 2) {
                continue;
            }
            bool separated = true;
            for (const glm::ivec2& existing : chosen) {
                const int distance = std::abs(existing.x - candidate.x)
                                     + std::abs(existing.y - candidate.y);
                if (distance < 5) {
                    separated = false;
                    break;
                }
            }
            if (separated) {
                chosen.push_back(candidate);
            }
            if (chosen.size() >= MAX_LIGHTS) {
                break;
            }
        }

        for (const glm::ivec2& candidate : candidates) {
            if (chosen.size() >= 8) {
                break;
            }
            if (std::find(chosen.begin(), chosen.end(), candidate) == chosen.end()) {
                chosen.push_back(candidate);
            }
        }

        for (std::size_t i = 0; i < chosen.size() && i < MAX_LIGHTS; ++i) {
            glm::vec3 position = cellCenter(chosen[i]);
            position.y += CEILING_HEIGHT - 0.20f;
            lightPositions_.push_back(position);
            const float warmth = 0.88f + 0.08f * static_cast<float>(i % 3);
            lightColors_.push_back(glm::vec3(1.0f, 0.91f * warmth, 0.64f * warmth));
        }
    }

    void addFloorAndCeiling(int x, int z) {
        const float halfWidth = MAZE_WIDTH * CELL_SIZE * 0.5f;
        const float halfHeight = MAZE_HEIGHT * CELL_SIZE * 0.5f;
        const float x0 = static_cast<float>(x) * CELL_SIZE - halfWidth;
        const float x1 = x0 + CELL_SIZE;
        const float z0 = static_cast<float>(z) * CELL_SIZE - halfHeight;
        const float z1 = z0 + CELL_SIZE;

        const glm::vec3 p00(x0, floorHeight(x0, z0), z0);
        const glm::vec3 p10(x1, floorHeight(x1, z0), z0);
        const glm::vec3 p11(x1, floorHeight(x1, z1), z1);
        const glm::vec3 p01(x0, floorHeight(x0, z1), z1);
        const glm::vec3 floorNormal = glm::normalize(glm::cross(p01 - p00, p11 - p00));
        addQuad(vertices_, p00, p01, p11, p10, floorNormal, 0.0f,
                glm::vec2(CELL_SIZE * 0.65f));

        const glm::vec3 c00 = p00 + glm::vec3(0.0f, CEILING_HEIGHT, 0.0f);
        const glm::vec3 c10 = p10 + glm::vec3(0.0f, CEILING_HEIGHT, 0.0f);
        const glm::vec3 c11 = p11 + glm::vec3(0.0f, CEILING_HEIGHT, 0.0f);
        const glm::vec3 c01 = p01 + glm::vec3(0.0f, CEILING_HEIGHT, 0.0f);
        addQuad(vertices_, c00, c10, c11, c01, -floorNormal, 2.0f,
                glm::vec2(CELL_SIZE * 0.55f));
    }

    void addWall(int x, int z, const glm::ivec2& direction) {
        const float halfWidth = MAZE_WIDTH * CELL_SIZE * 0.5f;
        const float halfHeight = MAZE_HEIGHT * CELL_SIZE * 0.5f;
        const float x0 = static_cast<float>(x) * CELL_SIZE - halfWidth;
        const float x1 = x0 + CELL_SIZE;
        const float z0 = static_cast<float>(z) * CELL_SIZE - halfHeight;
        const float z1 = z0 + CELL_SIZE;

        glm::vec3 a;
        glm::vec3 b;
        if (direction.x < 0) {
            a = glm::vec3(x0, floorHeight(x0, z0), z0);
            b = glm::vec3(x0, floorHeight(x0, z1), z1);
        } else if (direction.x > 0) {
            a = glm::vec3(x1, floorHeight(x1, z1), z1);
            b = glm::vec3(x1, floorHeight(x1, z0), z0);
        } else if (direction.y < 0) {
            a = glm::vec3(x1, floorHeight(x1, z0), z0);
            b = glm::vec3(x0, floorHeight(x0, z0), z0);
        } else {
            a = glm::vec3(x0, floorHeight(x0, z1), z1);
            b = glm::vec3(x1, floorHeight(x1, z1), z1);
        }

        const glm::vec3 topA = a + glm::vec3(0.0f, CEILING_HEIGHT, 0.0f);
        const glm::vec3 topB = b + glm::vec3(0.0f, CEILING_HEIGHT, 0.0f);
        const glm::vec3 normal(-static_cast<float>(direction.x), 0.0f,
                               -static_cast<float>(direction.y));
        addQuad(vertices_, a, b, topB, topA, normal, 1.0f,
                glm::vec2(CELL_SIZE * 0.52f, CEILING_HEIGHT * 0.78f));
    }

    void addLightPanels() {
        for (std::size_t i = 0; i < lightPositions_.size(); ++i) {
            const glm::vec3 center = lightPositions_[i] + glm::vec3(0.0f, 0.035f, 0.0f);
            const bool alongX = (i % 2) == 0;
            const float halfX = alongX ? 0.88f : 0.28f;
            const float halfZ = alongX ? 0.28f : 0.88f;
            const glm::vec3 a(center.x - halfX, center.y, center.z - halfZ);
            const glm::vec3 b(center.x + halfX, center.y, center.z - halfZ);
            const glm::vec3 c(center.x + halfX, center.y, center.z + halfZ);
            const glm::vec3 d(center.x - halfX, center.y, center.z + halfZ);
            addQuad(vertices_, a, b, c, d, glm::vec3(0.0f, -1.0f, 0.0f), 3.0f);
        }
    }

    void addFalseDoors() {
        int doors = 0;
        for (const glm::ivec2& cell : openCells_) {
            if (degree(cell.x, cell.y) != 1 || cell == spawnCell()) {
                continue;
            }
            const std::vector<glm::ivec2> neighbors = openNeighbors(cell);
            if (neighbors.empty()) {
                continue;
            }
            const glm::ivec2 openDirection = neighbors.front() - cell;
            const glm::ivec2 wallDirection = -openDirection;
            const glm::vec3 center = cellCenter(cell);
            const float half = CELL_SIZE * 0.29f;
            const float bottom = center.y + 0.04f;
            const float top = center.y + 2.42f;
            glm::vec3 a;
            glm::vec3 b;
            if (wallDirection.x != 0) {
                const float boundaryX = center.x + wallDirection.x * CELL_SIZE * 0.498f;
                a = glm::vec3(boundaryX, bottom, center.z - half);
                b = glm::vec3(boundaryX, bottom, center.z + half);
            } else {
                const float boundaryZ = center.z + wallDirection.y * CELL_SIZE * 0.498f;
                a = glm::vec3(center.x + half, bottom, boundaryZ);
                b = glm::vec3(center.x - half, bottom, boundaryZ);
            }
            const glm::vec3 normal(-static_cast<float>(wallDirection.x), 0.0f,
                                   -static_cast<float>(wallDirection.y));
            addQuad(vertices_, a, b, glm::vec3(b.x, top, b.z),
                    glm::vec3(a.x, top, a.z), normal, 4.0f, glm::vec2(1.0f, 1.0f));
            falseDoorCells_.push_back(cell);
            ++doors;
            if (doors >= 4) {
                break;
            }
        }
    }

    void buildGeometry() {
        static const std::array<glm::ivec2, 4> directions = {
            glm::ivec2(-1, 0), glm::ivec2(1, 0),
            glm::ivec2(0, -1), glm::ivec2(0, 1)
        };

        for (const glm::ivec2& cell : openCells_) {
            addFloorAndCeiling(cell.x, cell.y);
            for (const glm::ivec2& direction : directions) {
                if (!isOpen(cell.x + direction.x, cell.y + direction.y)) {
                    addWall(cell.x, cell.y, direction);
                }
            }
        }
        addLightPanels();
        addFalseDoors();
    }
};

class Renderer {
public:
    Renderer(const Maze& maze)
        : maze_(maze), sceneShader_("shaders/scene.vert", "shaders/scene.frag"),
          mapShader_("shaders/minimap.vert", "shaders/minimap.frag") {
        glGenVertexArrays(1, &sceneVao_);
        glGenBuffers(1, &sceneVbo_);
        glBindVertexArray(sceneVao_);
        glBindBuffer(GL_ARRAY_BUFFER, sceneVbo_);
        glBufferData(GL_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(maze.vertices().size() * sizeof(Vertex)),
                     maze.vertices().data(), GL_STATIC_DRAW);

        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                              reinterpret_cast<void*>(offsetof(Vertex, position)));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                              reinterpret_cast<void*>(offsetof(Vertex, normal)));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                              reinterpret_cast<void*>(offsetof(Vertex, uv)));
        glEnableVertexAttribArray(3);
        glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                              reinterpret_cast<void*>(offsetof(Vertex, material)));

        glGenVertexArrays(1, &mapVao_);
        glGenBuffers(1, &mapVbo_);
        glBindVertexArray(mapVao_);
        glBindBuffer(GL_ARRAY_BUFFER, mapVbo_);
        glBufferData(GL_ARRAY_BUFFER, 0, nullptr, GL_DYNAMIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(MiniVertex),
                              reinterpret_cast<void*>(offsetof(MiniVertex, position)));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(MiniVertex),
                              reinterpret_cast<void*>(offsetof(MiniVertex, color)));
        glBindVertexArray(0);
    }

    ~Renderer() {
        glDeleteBuffers(1, &mapVbo_);
        glDeleteVertexArrays(1, &mapVao_);
        glDeleteBuffers(1, &sceneVbo_);
        glDeleteVertexArrays(1, &sceneVao_);
    }

    void render(const Camera& camera, int width, int height, float time, bool showMap) {
        glViewport(0, 0, width, height);
        glEnable(GL_DEPTH_TEST);
        glClearColor(0.055f, 0.052f, 0.040f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        sceneShader_.use();
        const glm::mat4 model(1.0f);
        const glm::mat4 projection = glm::perspective(glm::radians(camera.zoom),
                                                       static_cast<float>(width)
                                                       / static_cast<float>(std::max(1, height)),
                                                       0.08f, 115.0f);
        sceneShader_.setMat4("uModel", model);
        sceneShader_.setMat4("uView", camera.viewMatrix());
        sceneShader_.setMat4("uProjection", projection);
        sceneShader_.setVec3("uViewPosition", camera.position);
        sceneShader_.setVec3("uFogColor", glm::vec3(0.085f, 0.080f, 0.058f));
        sceneShader_.setFloat("uTime", time);
        sceneShader_.setInt("uLightCount", static_cast<int>(maze_.lightPositions().size()));

        for (std::size_t i = 0; i < maze_.lightPositions().size(); ++i) {
            sceneShader_.setVec3("uLightPositions[" + std::to_string(i) + "]",
                                 maze_.lightPositions()[i]);
            sceneShader_.setVec3("uLightColors[" + std::to_string(i) + "]",
                                 maze_.lightColors()[i]);
        }

        glBindVertexArray(sceneVao_);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(maze_.vertices().size()));
        glBindVertexArray(0);

        if (showMap) {
            renderMap(camera, width, height);
        }
    }

private:
    const Maze& maze_;
    Shader sceneShader_;
    Shader mapShader_;
    unsigned int sceneVao_ = 0;
    unsigned int sceneVbo_ = 0;
    unsigned int mapVao_ = 0;
    unsigned int mapVbo_ = 0;

    static glm::vec2 mapPoint(const glm::ivec2& cell) {
        const float x = -0.90f + (static_cast<float>(cell.x) + 0.5f)
                                      / MAZE_WIDTH * 1.80f;
        const float y = 0.90f - (static_cast<float>(cell.y) + 0.5f)
                                     / MAZE_HEIGHT * 1.80f;
        return glm::vec2(x, y);
    }

    void renderMap(const Camera& camera, int width, int height) {
        std::vector<MiniVertex> mapVertices;
        mapVertices.reserve(maze_.openCells().size() * 6 + 96);
        const float cellX = 1.80f / MAZE_WIDTH;
        const float cellY = 1.80f / MAZE_HEIGHT;

        for (const glm::ivec2& cell : maze_.openCells()) {
            const glm::vec2 center = mapPoint(cell);
            const float row = static_cast<float>(cell.y) / MAZE_HEIGHT;
            const glm::vec3 color = glm::mix(glm::vec3(0.26f, 0.245f, 0.14f),
                                              glm::vec3(0.45f, 0.40f, 0.19f), row);
            addMiniQuad(mapVertices,
                        center.x - cellX * 0.47f, center.y - cellY * 0.47f,
                        center.x + cellX * 0.47f, center.y + cellY * 0.47f, color);
        }

        for (const glm::vec3& light : maze_.lightPositions()) {
            const glm::ivec2 cell = maze_.worldToCell(light.x, light.z);
            const glm::vec2 center = mapPoint(cell);
            addMiniQuad(mapVertices,
                        center.x - cellX * 0.20f, center.y - cellY * 0.20f,
                        center.x + cellX * 0.20f, center.y + cellY * 0.20f,
                        glm::vec3(1.0f, 0.84f, 0.32f));
        }

        const glm::ivec2 playerCell = maze_.worldToCell(camera.position.x, camera.position.z);
        const glm::vec2 player = mapPoint(playerCell);
        const glm::vec3 direction3 = camera.flatFront();
        const glm::vec2 direction(direction3.x, -direction3.z);
        const glm::vec2 side(-direction.y, direction.x);
        const float arrow = cellX * 0.82f;
        const glm::vec3 playerColor(0.93f, 0.16f, 0.10f);
        mapVertices.push_back({player + direction * arrow, playerColor});
        mapVertices.push_back({player - direction * arrow * 0.45f + side * arrow * 0.48f,
                               playerColor});
        mapVertices.push_back({player - direction * arrow * 0.45f - side * arrow * 0.48f,
                               playerColor});

        const int mapSize = std::max(170, static_cast<int>(std::min(width, height) * 0.29f));
        const int margin = 18;
        const int left = width - mapSize - margin;
        const int bottom = height - mapSize - margin;

        glEnable(GL_SCISSOR_TEST);
        glScissor(left, bottom, mapSize, mapSize);
        glViewport(left, bottom, mapSize, mapSize);
        glClearColor(0.018f, 0.018f, 0.014f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glDisable(GL_DEPTH_TEST);

        mapShader_.use();
        glBindVertexArray(mapVao_);
        glBindBuffer(GL_ARRAY_BUFFER, mapVbo_);
        glBufferData(GL_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(mapVertices.size() * sizeof(MiniVertex)),
                     mapVertices.data(), GL_DYNAMIC_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(mapVertices.size()));
        glBindVertexArray(0);

        glDisable(GL_SCISSOR_TEST);
        glViewport(0, 0, width, height);
        glEnable(GL_DEPTH_TEST);
    }
};

Camera gCamera;
Maze* gMaze = nullptr;
int gFramebufferWidth = 1280;
int gFramebufferHeight = 720;
bool gFirstMouse = true;
double gLastMouseX = 640.0;
double gLastMouseY = 360.0;
bool gShowMap = true;

void framebufferCallback(GLFWwindow* /*window*/, int width, int height) {
    gFramebufferWidth = std::max(width, 1);
    gFramebufferHeight = std::max(height, 1);
    glViewport(0, 0, gFramebufferWidth, gFramebufferHeight);
}

void mouseCallback(GLFWwindow* /*window*/, double xPosition, double yPosition) {
    if (gFirstMouse) {
        gLastMouseX = xPosition;
        gLastMouseY = yPosition;
        gFirstMouse = false;
    }
    const float xOffset = static_cast<float>(xPosition - gLastMouseX);
    const float yOffset = static_cast<float>(gLastMouseY - yPosition);
    gLastMouseX = xPosition;
    gLastMouseY = yPosition;
    gCamera.rotate(xOffset, yOffset);
}

void moveWithCollision(const glm::vec3& delta) {
    if (gMaze == nullptr) {
        return;
    }
    const float candidateX = gCamera.position.x + delta.x;
    if (!gMaze->collides(candidateX, gCamera.position.z, PLAYER_RADIUS)) {
        gCamera.position.x = candidateX;
    }
    const float candidateZ = gCamera.position.z + delta.z;
    if (!gMaze->collides(gCamera.position.x, candidateZ, PLAYER_RADIUS)) {
        gCamera.position.z = candidateZ;
    }
    gCamera.position.y = gMaze->floorHeight(gCamera.position.x, gCamera.position.z) + EYE_HEIGHT;
}

void processInput(GLFWwindow* window, float deltaTime) {
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
        glfwSetWindowShouldClose(window, GLFW_TRUE);
    }

    glm::vec3 movement(0.0f);
    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) {
        movement += gCamera.flatFront();
    }
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) {
        movement -= gCamera.flatFront();
    }
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) {
        movement += gCamera.flatRight();
    }
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) {
        movement -= gCamera.flatRight();
    }
    if (glm::length(movement) > 0.001f) {
        movement = glm::normalize(movement);
        const float speed = glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ? 5.0f : 3.25f;
        moveWithCollision(movement * speed * deltaTime);
    }

    static bool previousM = false;
    const bool currentM = glfwGetKey(window, GLFW_KEY_M) == GLFW_PRESS;
    if (currentM && !previousM) {
        gShowMap = !gShowMap;
    }
    previousM = currentM;
}

void writeLittleEndian(std::array<unsigned char, 54>& header, int offset,
                       std::uint32_t value, int bytes) {
    for (int i = 0; i < bytes; ++i) {
        header[static_cast<std::size_t>(offset + i)] =
            static_cast<unsigned char>((value >> (i * 8)) & 0xffU);
    }
}

bool saveFramebufferBmp(const std::string& path, int width, int height) {
    const int sourceStride = width * 3;
    const int outputStride = (sourceStride + 3) & ~3;
    std::vector<unsigned char> rgb(static_cast<std::size_t>(sourceStride * height));
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());

    std::ofstream output(path, std::ios::binary);
    if (!output) {
        return false;
    }

    std::array<unsigned char, 54> header{};
    header[0] = 'B';
    header[1] = 'M';
    writeLittleEndian(header, 2, static_cast<std::uint32_t>(54 + outputStride * height), 4);
    writeLittleEndian(header, 10, 54, 4);
    writeLittleEndian(header, 14, 40, 4);
    writeLittleEndian(header, 18, static_cast<std::uint32_t>(width), 4);
    writeLittleEndian(header, 22, static_cast<std::uint32_t>(height), 4);
    writeLittleEndian(header, 26, 1, 2);
    writeLittleEndian(header, 28, 24, 2);
    writeLittleEndian(header, 34, static_cast<std::uint32_t>(outputStride * height), 4);
    output.write(reinterpret_cast<const char*>(header.data()),
                 static_cast<std::streamsize>(header.size()));

    const std::array<unsigned char, 3> padding{};
    for (int y = 0; y < height; ++y) {
        const unsigned char* row = rgb.data() + static_cast<std::size_t>(y * sourceStride);
        for (int x = 0; x < width; ++x) {
            const unsigned char bgr[3] = {
                row[x * 3 + 2], row[x * 3 + 1], row[x * 3]
            };
            output.write(reinterpret_cast<const char*>(bgr), 3);
        }
        output.write(reinterpret_cast<const char*>(padding.data()), outputStride - sourceStride);
    }
    return output.good();
}

std::uint32_t defaultSeed() {
    return static_cast<std::uint32_t>(
        std::chrono::high_resolution_clock::now().time_since_epoch().count());
}

struct Options {
    bool capture = false;
    std::uint32_t seed = defaultSeed();
};

Options parseOptions(int argc, char** argv) {
    Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string argument(argv[i]);
        if (argument == "--capture") {
            options.capture = true;
        } else if (argument == "--seed" && i + 1 < argc) {
            options.seed = static_cast<std::uint32_t>(std::stoul(argv[++i]));
        } else if (argument == "--help") {
            std::cout << "Usage: LiminalBackrooms [--capture] [--seed number]\n";
            std::cout << "  --capture  render six assignment screenshots and exit\n";
            std::cout << "  --seed N   reproduce a particular procedural layout\n";
            std::exit(0);
        } else {
            throw std::runtime_error("Unknown command line option: " + argument);
        }
    }
    return options;
}

void setCameraAtCell(const Maze& maze, const glm::ivec2& cell) {
    const glm::vec3 center = maze.cellCenter(cell);
    gCamera.position = center + glm::vec3(0.0f, EYE_HEIGHT, 0.0f);
    const std::vector<glm::ivec2> neighbors = maze.openNeighbors(cell);
    if (!neighbors.empty()) {
        const glm::vec3 target = maze.cellCenter(neighbors.front());
        gCamera.setDirection(target - center, -4.0f);
    }
}

void setCameraView(const Maze& maze, const CaptureView& view) {
    const glm::vec3 center = maze.cellCenter(view.cameraCell);
    const glm::vec3 target = maze.cellCenter(view.targetCell);
    gCamera.position = center + glm::vec3(0.0f, EYE_HEIGHT, 0.0f);
    if (glm::length(target - center) > 0.01f) {
        gCamera.setDirection(target - center, view.pitch);
    }
}

int captureAssignmentImages(GLFWwindow* window, Renderer& renderer, const Maze& maze) {
    const std::array<std::string, 6> names = {
        "scene_01_entry.bmp",
        "scene_02_rising_slope.bmp",
        "scene_03_branch_junction.bmp",
        "scene_04_upper_corridor.bmp",
        "scene_05_descending_slope.bmp",
        "scene_06_false_exit.bmp"
    };
    const std::vector<CaptureView> views = maze.captureViews();
    if (views.size() < names.size()) {
        throw std::runtime_error("Not enough capture viewpoints were generated");
    }

    for (std::size_t i = 0; i < names.size(); ++i) {
        setCameraView(maze, views[i]);
        renderer.render(gCamera, gFramebufferWidth, gFramebufferHeight,
                        static_cast<float>(i) * 0.83f, true);
        glFinish();
        const std::string output = "screenshots/" + names[i];
        if (!saveFramebufferBmp(output, gFramebufferWidth, gFramebufferHeight)) {
            throw std::runtime_error("Failed to save screenshot: " + output);
        }
        std::cout << "Captured " << output << " at cell ("
                  << views[i].cameraCell.x << ", " << views[i].cameraCell.y << ")\n";
        glfwSwapBuffers(window);
        glfwPollEvents();
    }
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    GLFWwindow* window = nullptr;
    try {
        const Options options = parseOptions(argc, argv);
        if (glfwInit() != GLFW_TRUE) {
            throw std::runtime_error("GLFW initialization failed");
        }

        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        glfwWindowHint(GLFW_SAMPLES, 4);
        glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

        window = glfwCreateWindow(1280, 720, "Liminal Backrooms", nullptr, nullptr);
        if (window == nullptr) {
            throw std::runtime_error("OpenGL 3.3 window creation failed");
        }
        glfwMakeContextCurrent(window);
        glfwSwapInterval(options.capture ? 0 : 1);

        if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress))) {
            throw std::runtime_error("GLAD could not load OpenGL functions");
        }

        glfwGetFramebufferSize(window, &gFramebufferWidth, &gFramebufferHeight);
        glfwSetFramebufferSizeCallback(window, framebufferCallback);
        glfwSetCursorPosCallback(window, mouseCallback);
        if (!options.capture) {
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
        }

        glEnable(GL_DEPTH_TEST);
        glEnable(GL_MULTISAMPLE);
        glDisable(GL_CULL_FACE);

        Maze maze(options.seed);
        gMaze = &maze;
        setCameraAtCell(maze, maze.spawnCell());
        Renderer renderer(maze);

        std::cout << "Liminal Backrooms\n";
        std::cout << "Seed: " << maze.seed() << "\n";
        std::cout << "Walkable cells: " << maze.openCells().size() << "\n";
        std::cout << "Branches: " << maze.branchCount() << "\n";
        std::cout << "Dead ends: " << maze.deadEndCount() << "\n";
        std::cout << "Fluorescent lights: " << maze.lightPositions().size() << "\n";
        std::cout << "Controls: WASD move, mouse look, Shift sprint, M minimap, Esc exit\n";

        if (options.capture) {
            const int result = captureAssignmentImages(window, renderer, maze);
            glfwDestroyWindow(window);
            glfwTerminate();
            return result;
        }

        double previousTime = glfwGetTime();
        double titleTime = previousTime;
        int titleFrames = 0;
        while (glfwWindowShouldClose(window) == GLFW_FALSE) {
            const double currentTime = glfwGetTime();
            const float deltaTime = static_cast<float>(currentTime - previousTime);
            previousTime = currentTime;

            processInput(window, std::min(deltaTime, 0.05f));
            renderer.render(gCamera, gFramebufferWidth, gFramebufferHeight,
                            static_cast<float>(currentTime), gShowMap);
            glfwSwapBuffers(window);
            glfwPollEvents();

            ++titleFrames;
            if (currentTime - titleTime >= 0.25) {
                const double fps = titleFrames / (currentTime - titleTime);
                std::ostringstream title;
                title << "Liminal Backrooms | FPS " << std::fixed << std::setprecision(1) << fps
                      << " | Camera (" << std::setprecision(2)
                      << gCamera.position.x << ", " << gCamera.position.y << ", "
                      << gCamera.position.z << ") | Seed " << maze.seed();
                glfwSetWindowTitle(window, title.str().c_str());
                titleFrames = 0;
                titleTime = currentTime;
            }
        }

        glfwDestroyWindow(window);
        glfwTerminate();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Fatal error: " << error.what() << '\n';
        if (window != nullptr) {
            glfwDestroyWindow(window);
        }
        glfwTerminate();
        return 1;
    }
}
