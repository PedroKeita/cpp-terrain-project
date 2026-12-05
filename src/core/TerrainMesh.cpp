/**
 * @file TerrainMesh.cpp
 * @brief Heightmap -> indexed triangle mesh (see TerrainMesh.h).
 */

#include "../../include/terrain-generator/TerrainMesh.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace terrain {

TerrainMesh buildTerrainMesh(const Eigen::MatrixXd& heights, double worldSize,
                             double verticalExaggeration) {
    const int h = static_cast<int>(heights.rows());
    const int w = static_cast<int>(heights.cols());
    if (h < 2 || w < 2)
        throw std::invalid_argument("buildTerrainMesh: heightmap must be at least 2x2");
    if (worldSize <= 0.0 || verticalExaggeration <= 0.0)
        throw std::invalid_argument("buildTerrainMesh: sizes must be positive");

    const double cell = worldSize / std::max(w - 1, h - 1);
    const double zScale = cell * verticalExaggeration;
    auto z = [&](int y, int x) {
        return heights(std::clamp(y, 0, h - 1), std::clamp(x, 0, w - 1)) * zScale;
    };

    TerrainMesh mesh;
    mesh.heightScale = static_cast<float>(zScale);
    mesh.minZ = static_cast<float>(heights.minCoeff() * zScale);
    mesh.maxZ = static_cast<float>(heights.maxCoeff() * zScale);
    mesh.vertices.reserve(static_cast<std::size_t>(w) * h * TerrainMesh::kFloatsPerVertex);

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            // Normal of the surface z(x, y): (-dz/dx, -dz/dy, 1), using one-sided steps at borders
            const double spanX = (std::min(x + 1, w - 1) - std::max(x - 1, 0)) * cell;
            const double spanY = (std::min(y + 1, h - 1) - std::max(y - 1, 0)) * cell;
            double nx = -(z(y, x + 1) - z(y, x - 1)) / spanX;
            double ny = -(z(y + 1, x) - z(y - 1, x)) / spanY;
            double nz = 1.0;
            const double len = std::sqrt(nx * nx + ny * ny + nz * nz);
            nx /= len; ny /= len; nz /= len;

            const float v[TerrainMesh::kFloatsPerVertex] = {
                static_cast<float>((x - (w - 1) / 2.0) * cell),
                static_cast<float>((y - (h - 1) / 2.0) * cell),
                static_cast<float>(z(y, x)),
                static_cast<float>(nx), static_cast<float>(ny), static_cast<float>(nz)};
            mesh.vertices.insert(mesh.vertices.end(), v, v + TerrainMesh::kFloatsPerVertex);
        }
    }

    mesh.indices.reserve(static_cast<std::size_t>(w - 1) * (h - 1) * 6);
    for (int y = 0; y < h - 1; ++y) {
        for (int x = 0; x < w - 1; ++x) {
            const auto i = static_cast<std::uint32_t>(y * w + x);
            const auto right = i + 1, down = i + static_cast<std::uint32_t>(w), diag = down + 1;
            mesh.indices.insert(mesh.indices.end(), {i, right, down, right, diag, down});
        }
    }
    return mesh;
}

} // namespace terrain
