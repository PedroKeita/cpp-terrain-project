/**
 * @file TerrainMesh.cpp
 * @brief Heightmap -> indexed triangle mesh (see TerrainMesh.h).
 */

#include "terrain-generator/output/TerrainMesh.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace terrain {

TerrainMesh buildTerrainMesh(const Eigen::MatrixXd& heights, double worldSize, double verticalExaggeration) {
    const int h = static_cast<int>(heights.rows());
    const int w = static_cast<int>(heights.cols());
    if (h < 2 || w < 2) throw std::invalid_argument("buildTerrainMesh: heightmap must be at least 2x2");
    if (worldSize <= 0.0 || verticalExaggeration <= 0.0)
        throw std::invalid_argument("buildTerrainMesh: sizes must be positive");

    const double cell = worldSize / std::max(w - 1, h - 1);
    const double zScale = cell * verticalExaggeration;
    auto z = [&](int y, int x) { return heights(std::clamp(y, 0, h - 1), std::clamp(x, 0, w - 1)) * zScale; };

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
            double ny = (z(y + 1, x) - z(y - 1, x)) / spanY;
            double nz = 1.0;
            const double len = std::sqrt(nx * nx + ny * ny + nz * nz);
            nx /= len;
            ny /= len;
            nz /= len;

            const float v[TerrainMesh::kFloatsPerVertex] = {static_cast<float>((x - (w - 1) / 2.0) * cell),
                                                            static_cast<float>(((h - 1) / 2.0 - y) * cell),
                                                            static_cast<float>(z(y, x)),
                                                            static_cast<float>(nx),
                                                            static_cast<float>(ny),
                                                            static_cast<float>(nz)};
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

std::vector<float> buildTerrainSkirt(const TerrainMesh& mesh, int cols, int rows, float baseZ, float minTop) {
    if (cols < 2 || rows < 2 || mesh.vertexCount() != static_cast<std::size_t>(cols) * rows)
        throw std::invalid_argument("buildTerrainSkirt: mesh does not match the grid size");

    std::vector<float> out;
    auto vertex = [&](std::size_t index, bool bottom, float nx, float ny) {
        const float* v = &mesh.vertices[index * TerrainMesh::kFloatsPerVertex];
        out.insert(out.end(), {v[0], v[1], bottom ? baseZ : std::max(v[2], minTop), nx, ny, 0.0f});
    };
    auto wall = [&](auto indexAt, int count, float nx, float ny) {
        for (int i = 0; i + 1 < count; ++i) {
            const std::size_t a = indexAt(i), b = indexAt(i + 1);
            vertex(a, false, nx, ny);
            vertex(b, false, nx, ny);
            vertex(b, true, nx, ny);
            vertex(a, false, nx, ny);
            vertex(b, true, nx, ny);
            vertex(a, true, nx, ny);
        }
    };
    const auto c = static_cast<std::size_t>(cols);
    wall([&](int x) { return static_cast<std::size_t>(x); }, cols, 0.0f, 1.0f); // top row: +Y
    wall([&](int x) { return (rows - 1) * c + x; }, cols, 0.0f, -1.0f);         // bottom row: -Y
    wall([&](int y) { return y * c; }, rows, -1.0f, 0.0f);                      // left: -X
    wall([&](int y) { return y * c + (cols - 1); }, rows, 1.0f, 0.0f);          // right: +X
    return out;
}

} // namespace terrain
