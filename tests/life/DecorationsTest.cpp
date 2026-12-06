#include "terrain-generator/life/Decorations.h"

#include <gtest/gtest.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>

using namespace terrain;

namespace {

constexpr int kSize = 64;

std::size_t countKind(const std::vector<DecorInstance>& d, DecorKind kind) {
    return static_cast<std::size_t>(std::count_if(d.begin(), d.end(),
                                                  [kind](const DecorInstance& i) { return i.kind == kind; }));
}

} // namespace

TEST(Decorations, NoRequestPlacesNothing) {
    const auto d = placeDecorations(Eigen::MatrixXd::Constant(kSize, kSize, 10.0), 0.0, {}, 1);
    EXPECT_TRUE(d.empty());
}

TEST(Decorations, FlowersOnlyGrowWherePainted) {
    DecorRequest req;
    req.flowerDensity = Eigen::MatrixXd::Zero(kSize, kSize);
    req.flowerDensity.leftCols(kSize / 2).setOnes();  // left half -> negative X
    const auto d = placeDecorations(Eigen::MatrixXd::Constant(kSize, kSize, 10.0), 0.0, req, 7);
    ASSERT_GT(countKind(d, DecorKind::Flower), 100u);
    for (const auto& f : d) EXPECT_LT(f.x, 0.05f);
}

TEST(Decorations, NothingGrowsUnderwater) {
    DecorRequest req;
    req.flowerDensity = Eigen::MatrixXd::Ones(kSize, kSize);
    req.animals = {{DecorKind::Sheep, 0.5, 0.5}};
    const auto d = placeDecorations(Eigen::MatrixXd::Constant(kSize, kSize, -5.0), 0.0, req, 3);
    EXPECT_TRUE(d.empty());
}

TEST(Decorations, FlowersAvoidCliffs) {
    Eigen::MatrixXd steep(kSize, kSize);
    for (int y = 0; y < kSize; ++y)
        for (int x = 0; x < kSize; ++x) steep(y, x) = 5.0 + x * 4.0;
    DecorRequest req;
    req.flowerDensity = Eigen::MatrixXd::Ones(kSize, kSize);
    EXPECT_EQ(countKind(placeDecorations(steep, 0.0, req, 3), DecorKind::Flower), 0u);
}

TEST(Decorations, AnimalSitsOnTerrainAtItsStamp) {
    DecorRequest req;
    req.animals = {{DecorKind::Deer, 0.0, 0.0}};  // top-left of the sketch
    const auto d = placeDecorations(Eigen::MatrixXd::Constant(kSize, kSize, 10.0), 0.0, req, 3);
    ASSERT_EQ(d.size(), 1u);
    EXPECT_EQ(d[0].kind, DecorKind::Deer);
    EXPECT_NEAR(d[0].x, -1.0f, 1e-4);
    EXPECT_NEAR(d[0].y, 1.0f, 1e-4);   // top row is +Y, like the terrain mesh
    const double cell = 2.0 / (kSize - 1);
    EXPECT_NEAR(d[0].z, 10.0 * cell * 0.5, 1e-4);
}

TEST(Decorations, IsDeterministicPerSeed) {
    DecorRequest req;
    req.flowerDensity = Eigen::MatrixXd::Constant(kSize, kSize, 0.5);
    const Eigen::MatrixXd h = Eigen::MatrixXd::Constant(kSize, kSize, 10.0);
    const auto a = placeDecorations(h, 0.0, req, 11), b = placeDecorations(h, 0.0, req, 11);
    const auto c = placeDecorations(h, 0.0, req, 12);
    ASSERT_EQ(a.size(), b.size());
    for (std::size_t i = 0; i < a.size(); ++i) EXPECT_EQ(a[i].x, b[i].x);
    EXPECT_FALSE(a.size() == c.size() && a[0].x == c[0].x);
}

TEST(Decorations, RespectsFlowerCap) {
    DecorRequest req;
    req.flowerDensity = Eigen::MatrixXd::Ones(kSize, kSize);
    DecorWorld world;
    world.maxFlowers = 50;
    const auto d = placeDecorations(Eigen::MatrixXd::Constant(kSize, kSize, 10.0), 0.0, req, 1, world);
    EXPECT_LE(d.size(), 50u);
}

TEST(Decorations, RejectsTinyHeightmap) {
    EXPECT_THROW(placeDecorations(Eigen::MatrixXd::Zero(1, 1), 0.0, {}, 1), std::invalid_argument);
}

TEST(DecorShape, EveryKindIsAWellFormedTriangleList) {
    for (DecorKind k : {DecorKind::Flower, DecorKind::Sheep, DecorKind::Deer}) {
        const DecorShape s = buildDecorShape(k);
        ASSERT_GT(s.vertexCount(), 0u);
        EXPECT_EQ(s.vertexCount() % 3, 0u);
        float minZ = 1e9f;
        for (std::size_t v = 0; v < s.vertexCount(); ++v) {
            const float* p = &s.vertices[v * DecorShape::kFloatsPerVertex];
            minZ = std::min(minZ, p[2]);
            EXPECT_NEAR(std::sqrt(p[3] * p[3] + p[4] * p[4] + p[5] * p[5]), 1.0f, 1e-4);
        }
        EXPECT_NEAR(minZ, 0.0f, 1e-6);  // stands on the ground
    }
}
