/**
 * @file Decorations.h
 * @brief Places flowers and animals on a generated terrain, plus their low-poly shapes.
 */

#ifndef DECORATIONS_H
#define DECORATIONS_H

#include <Eigen/Core>
#include <array>
#include <vector>

namespace terrain {

enum class DecorKind { Flower, Sheep, Deer };

/// An animal stamped on the sketch; u, v in [0, 1] (v = 0 is the top row).
struct AnimalStamp {
    DecorKind kind = DecorKind::Sheep;
    double u = 0.0;
    double v = 0.0;
};

/// What the user asked for: a flower density mask and individual animals.
struct DecorRequest {
    Eigen::MatrixXd flowerDensity;   ///< Values in [0, 1]; any size (sampled by position)
    std::vector<AnimalStamp> animals;
};

/// One placed object in world space (same frame as buildTerrainMesh).
struct DecorInstance {
    DecorKind kind = DecorKind::Flower;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float yaw = 0.0f;                 ///< Rotation around Z in radians
    float scale = 1.0f;
    std::array<float, 3> color{1.0f, 1.0f, 1.0f};  ///< Linear RGB tint
};

/// World-space mapping, must match the parameters given to buildTerrainMesh.
struct DecorWorld {
    double worldSize = 2.0;
    double verticalExaggeration = 0.5;
    double flowersPerCell = 0.5;      ///< Expected flowers per cell at full density
    double maxFlowerSlope = 0.9;      ///< Height change per cell above which no flowers grow
    std::size_t maxFlowers = 60000;
};

/**
 * @brief Scatters flowers by density and drops animals onto the terrain.
 *
 * Nothing is placed at or below sea level; flowers also avoid steep slopes.
 * Deterministic for a given seed.
 * @throws std::invalid_argument for heightmaps smaller than 2x2.
 */
std::vector<DecorInstance> placeDecorations(const Eigen::MatrixXd& heights, double seaLevel,
                                            const DecorRequest& request, unsigned int seed,
                                            const DecorWorld& world = {});

/**
 * @brief Low-poly model as a flat triangle list: (px, py, pz, nx, ny, nz, r, g, b, tint).
 *
 * Model units are world units at scale 1, origin at the ground, facing +X.
 * `tint` = 1 means the vertex takes the per-instance colour instead of (r, g, b).
 */
struct DecorShape {
    static constexpr int kFloatsPerVertex = 10;
    std::vector<float> vertices;
    std::size_t vertexCount() const { return vertices.size() / kFloatsPerVertex; }
};

DecorShape buildDecorShape(DecorKind kind);

} // namespace terrain

#endif // DECORATIONS_H
