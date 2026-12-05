#include "terrain-generator/LayeredTerrain.h"

#include <gtest/gtest.h>
#include <stdexcept>

using namespace terrain;

namespace {

constexpr int kSize = 64;

SketchLayers withVerticalStroke(Eigen::MatrixXd SketchLayers::*layer, int column) {
    SketchLayers l = SketchLayers::empty(kSize, kSize);
    for (int y = kSize / 4; y < 3 * kSize / 4; ++y) (l.*layer)(y, column) = 1.0;
    return l;
}

} // namespace

TEST(LayeredTerrain, RejectsInconsistentLayers) {
    SketchLayers l = SketchLayers::empty(10, 10);
    l.water = Eigen::MatrixXd::Zero(5, 5);
    EXPECT_THROW(generateLayeredTerrain(l), std::invalid_argument);
    EXPECT_THROW(generateLayeredTerrain(SketchLayers::empty(2, 2)), std::invalid_argument);
}

TEST(LayeredTerrain, EmptySketchIsGentlePlains) {
    const Eigen::MatrixXd hm = generateLayeredTerrain(SketchLayers::empty(kSize, kSize));
    EXPECT_TRUE(hm.allFinite());
    EXPECT_LT(hm.maxCoeff() - hm.minCoeff(), 15.0);
}

TEST(LayeredTerrain, RidgeRisesAboveSurroundings) {
    LayeredParams p;
    p.mountainSpread = 10.0;  // scaled to the small test grid
    const Eigen::MatrixXd hm = generateLayeredTerrain(withVerticalStroke(&SketchLayers::ridge, 32), p);
    const double crest = hm.block(kSize / 3, 28, kSize / 3, 9).maxCoeff();
    EXPECT_GT(crest, 50.0);  // erosion lowers crests a little
    EXPECT_GT(crest, hm(kSize / 2, 2) + 40.0);
}

TEST(LayeredTerrain, WaterIsFlatAtSeaLevel) {
    SketchLayers l = SketchLayers::empty(kSize, kSize);
    l.water.block(0, 0, kSize, 16).setOnes();
    LayeredParams p;
    p.warpAmplitude = 0.0;
    const Eigen::MatrixXd hm = generateLayeredTerrain(l, p);
    EXPECT_DOUBLE_EQ(hm.block(10, 2, 40, 6).maxCoeff(), p.seaLevel);
    EXPECT_GE(hm.minCoeff(), p.seaLevel);
}

TEST(LayeredTerrain, PlateauIsFlatterThanRidge) {
    SketchLayers plateau = SketchLayers::empty(kSize, kSize);
    plateau.plateau.block(16, 16, 32, 32).setOnes();
    LayeredParams p;
    p.warpAmplitude = 0.0;
    const Eigen::MatrixXd hm = generateLayeredTerrain(plateau, p);
    const Eigen::MatrixXd top = hm.block(24, 24, 16, 16);
    EXPECT_NEAR(top.mean(), p.plateauHeight, 8.0);
    EXPECT_LT(top.maxCoeff() - top.minCoeff(), 12.0);
}

TEST(LayeredTerrain, ValleyCutsThroughRidge) {
    SketchLayers l = withVerticalStroke(&SketchLayers::ridge, 32);
    for (int x = 20; x < 45; ++x) l.valley(kSize / 2, x) = 1.0;
    LayeredParams p;
    p.warpAmplitude = 0.0;
    const Eigen::MatrixXd hm = generateLayeredTerrain(l, p);
    EXPECT_LT(hm(kSize / 2, 32), hm(kSize / 2 - 10, 32) - 30.0);
}

TEST(LayeredTerrain, SeedControlsVariation) {
    const SketchLayers l = withVerticalStroke(&SketchLayers::ridge, 32);
    LayeredParams a, b;
    b.seed = 777;
    EXPECT_TRUE(generateLayeredTerrain(l, a).isApprox(generateLayeredTerrain(l, a)));
    EXPECT_FALSE(generateLayeredTerrain(l, a).isApprox(generateLayeredTerrain(l, b)));
}

TEST(LayeredTerrain, ErosionKeepsDrawnRiverCarved) {
    SketchLayers l = withVerticalStroke(&SketchLayers::ridge, 32);
    for (int x = 20; x < 45; ++x) l.valley(kSize / 2, x) = 1.0;
    LayeredParams p;
    p.erosionDensity = 5.0;
    const Eigen::MatrixXd hm = generateLayeredTerrain(l, p);
    for (int x = 25; x < 40; ++x) EXPECT_LE(hm(kSize / 2, x), std::max(p.valleyHeight, p.seaLevel));
}
