/**
 * @file TerrainMesh.h
 * @brief Converts a heightmap into a GPU-ready indexed triangle mesh.
 */

#ifndef TERRAINMESH_H
#define TERRAINMESH_H

#include <Eigen/Core>
#include <cstdint>
#include <vector>

namespace terrain {

/**
 * @brief Interleaved vertex data (px, py, pz, nx, ny, nz) plus triangle indices.
 *
 * The grid lies on the XY plane centred at the origin, Z is up.
 */
struct TerrainMesh {
    static constexpr int kFloatsPerVertex = 6;

    std::vector<float> vertices;
    std::vector<std::uint32_t> indices;
    float heightScale = 1.0f;  ///< World units per heightmap unit (Z = height * heightScale)
    float minZ = 0.0f;
    float maxZ = 0.0f;

    std::size_t vertexCount() const { return vertices.size() / kFloatsPerVertex; }
};

/**
 * @brief Builds a mesh with smooth per-vertex normals (central differences).
 * @param heights Heightmap (rows = y).
 * @param worldSize Length of the longest side in world units.
 * @param verticalExaggeration Height multiplier relative to horizontal cell size.
 * @throws std::invalid_argument for maps smaller than 2x2 or non-positive sizes.
 */
TerrainMesh buildTerrainMesh(const Eigen::MatrixXd& heights,
                             double worldSize = 2.0,
                             double verticalExaggeration = 0.5);

} // namespace terrain

#endif // TERRAINMESH_H
