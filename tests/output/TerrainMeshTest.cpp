#include "terrain-generator/output/TerrainMesh.h"

#include <gtest/gtest.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>

using namespace terrain;

namespace {

Eigen::Vector3d normalAt(const TerrainMesh& m, std::size_t vertex) {
    const float* v = &m.vertices[vertex * TerrainMesh::kFloatsPerVertex];
    return {v[3], v[4], v[5]};
}

} // namespace

TEST(TerrainMesh, HasExpectedCounts) {
    const TerrainMesh m = buildTerrainMesh(Eigen::MatrixXd::Zero(4, 5));
    EXPECT_EQ(m.vertexCount(), 20u);
    EXPECT_EQ(m.indices.size(), 3u * 4u * 6u);
    for (auto idx : m.indices) EXPECT_LT(idx, 20u);
}

TEST(TerrainMesh, IsCentredAndSpansWorldSize) {
    const TerrainMesh m = buildTerrainMesh(Eigen::MatrixXd::Zero(11, 11), 2.0);
    const float* first = &m.vertices[0];
    const float* last = &m.vertices[(m.vertexCount() - 1) * TerrainMesh::kFloatsPerVertex];
    EXPECT_FLOAT_EQ(first[0], -1.0f);
    EXPECT_FLOAT_EQ(first[1], 1.0f);  // top row of the sketch is the far (+Y) edge
    EXPECT_FLOAT_EQ(last[0], 1.0f);
    EXPECT_FLOAT_EQ(last[1], -1.0f);
}

TEST(TerrainMesh, FlatTerrainNormalsPointUp) {
    const TerrainMesh m = buildTerrainMesh(Eigen::MatrixXd::Constant(6, 6, 3.0));
    for (std::size_t i = 0; i < m.vertexCount(); ++i)
        EXPECT_NEAR((normalAt(m, i) - Eigen::Vector3d(0, 0, 1)).norm(), 0.0, 1e-6);
}

TEST(TerrainMesh, SlopeTiltsNormalDownhill) {
    Eigen::MatrixXd ramp(5, 5);
    for (int y = 0; y < 5; ++y)
        for (int x = 0; x < 5; ++x) ramp(y, x) = x * 10.0;  // rises toward +x
    const TerrainMesh m = buildTerrainMesh(ramp);
    const Eigen::Vector3d n = normalAt(m, 2 * 5 + 2);
    EXPECT_LT(n.x(), 0.0);
    EXPECT_NEAR(n.y(), 0.0, 1e-6);
    EXPECT_NEAR(n.norm(), 1.0, 1e-6);
}

TEST(TerrainMesh, TracksHeightRange) {
    Eigen::MatrixXd hm = Eigen::MatrixXd::Zero(3, 3);
    hm(1, 1) = 50.0;
    const TerrainMesh m = buildTerrainMesh(hm);
    EXPECT_FLOAT_EQ(m.minZ, 0.0f);
    EXPECT_FLOAT_EQ(m.maxZ, 50.0f * m.heightScale);
}

TEST(TerrainMesh, RejectsInvalidInput) {
    EXPECT_THROW(buildTerrainMesh(Eigen::MatrixXd::Zero(1, 5)), std::invalid_argument);
    EXPECT_THROW(buildTerrainMesh(Eigen::MatrixXd::Zero(3, 3), 0.0), std::invalid_argument);
}

TEST(TerrainMesh, NormalFacesAwayFromHigherRows) {
    // Heights rise toward the bottom of the sketch (higher row index = -Y in world)
    Eigen::MatrixXd ramp(5, 5);
    for (int y = 0; y < 5; ++y)
        for (int x = 0; x < 5; ++x) ramp(y, x) = y * 10.0;
    const TerrainMesh m = buildTerrainMesh(ramp);
    const Eigen::Vector3d n = normalAt(m, 2 * 5 + 2);
    EXPECT_GT(n.y(), 0.0);  // surface rises toward -Y, so it faces +Y
    EXPECT_NEAR(n.x(), 0.0, 1e-6);
}

TEST(TerrainSkirt, WrapsTheBorderDownToTheBase) {
    const TerrainMesh m = buildTerrainMesh(Eigen::MatrixXd::Constant(4, 5, 3.0));
    const std::vector<float> skirt = buildTerrainSkirt(m, 5, 4, -1.0f);
    // 2 * (4 + 3) border segments, 2 triangles each, 6 floats per vertex
    EXPECT_EQ(skirt.size(), 2u * (4 + 3) * 6 * TerrainMesh::kFloatsPerVertex);
    float minZ = 1e9f, maxZ = -1e9f;
    for (std::size_t i = 0; i < skirt.size(); i += TerrainMesh::kFloatsPerVertex) {
        minZ = std::min(minZ, skirt[i + 2]);
        maxZ = std::max(maxZ, skirt[i + 2]);
        EXPECT_FLOAT_EQ(skirt[i + 5], 0.0f);  // walls face sideways
        EXPECT_NEAR(std::hypot(skirt[i + 3], skirt[i + 4]), 1.0f, 1e-6);
    }
    EXPECT_FLOAT_EQ(minZ, -1.0f);
    EXPECT_FLOAT_EQ(maxZ, m.maxZ);
}

TEST(TerrainSkirt, RejectsMismatchedGrid) {
    const TerrainMesh m = buildTerrainMesh(Eigen::MatrixXd::Zero(4, 5));
    EXPECT_THROW(buildTerrainSkirt(m, 4, 4, -1.0f), std::invalid_argument);
}

TEST(TerrainSkirt, RisesToTheWaterSurface) {
    const TerrainMesh m = buildTerrainMesh(Eigen::MatrixXd::Constant(3, 3, -2.0));
    const std::vector<float> skirt = buildTerrainSkirt(m, 3, 3, -1.0f, 0.25f);
    float maxZ = -1e9f;
    for (std::size_t i = 0; i < skirt.size(); i += TerrainMesh::kFloatsPerVertex) maxZ = std::max(maxZ, skirt[i + 2]);
    EXPECT_FLOAT_EQ(maxZ, 0.25f);
}
