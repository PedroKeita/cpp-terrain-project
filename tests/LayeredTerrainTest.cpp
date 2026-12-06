#include "terrain-generator/LayeredTerrain.h"

#include <gtest/gtest.h>
#include <cmath>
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

TEST(LayeredTerrain, WaterHasASeabedBelowSeaLevel) {
    SketchLayers l = SketchLayers::empty(kSize, kSize);
    l.water.block(0, 0, kSize, 16).setOnes();
    LayeredParams p;
    p.warpAmplitude = 0.0;
    const Eigen::MatrixXd hm = generateLayeredTerrain(l, p);
    const Eigen::MatrixXd sea = hm.block(10, 2, 40, 6);
    EXPECT_LT(sea.maxCoeff(), p.seaLevel);                     // all of it is under water
    EXPECT_LT(sea.minCoeff(), p.seaLevel + p.waterDepth / 2);  // with real depth, not a flat sheet
    EXPECT_GT(hm.block(10, 40, 40, 20).minCoeff(), p.seaLevel); // land away from it stays dry
}

TEST(LayeredTerrain, PlateauIsFlatterThanRidge) {
    SketchLayers plateau = SketchLayers::empty(kSize, kSize);
    plateau.plateau.block(16, 16, 32, 32).setOnes();
    LayeredParams p;
    p.warpAmplitude = 0.0;
    p.erosionDensity = 0.0;  // erosion roughness is platform-sensitive and tested separately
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

namespace {

/// Same sketch (ridge + plateau + coast) rasterised at any resolution.
SketchLayers sketchAt(int n) {
    SketchLayers l = SketchLayers::empty(n, n);
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            const double u = (x + 0.5) / n, v = (y + 0.5) / n;
            if (std::abs(u - 0.3) < 0.012 && v > 0.15 && v < 0.85) l.ridge(y, x) = 1.0;
            if (std::hypot(u - 0.65, v - 0.3) < 0.1) l.plateau(y, x) = 1.0;
            if (u > 0.85) l.water(y, x) = 1.0;
        }
    }
    return l;
}

Eigen::MatrixXd downsample2x(const Eigen::MatrixXd& m) {
    Eigen::MatrixXd out(m.rows() / 2, m.cols() / 2);
    for (int y = 0; y < out.rows(); ++y)
        for (int x = 0; x < out.cols(); ++x)
            out(y, x) = m.block(2 * y, 2 * x, 2, 2).mean();
    return out;
}

} // namespace

TEST(LayeredTerrain, ShapeIsIndependentOfResolution) {
    LayeredParams p;
    p.erosionDensity = 0.0;   // erosion detail is inherently resolution dependent
    p.detailAmplitude = 0.0;  // compare the large-scale shape only
    p.plainsAmplitude = 0.0;
    const Eigen::MatrixXd low = generateLayeredTerrain(sketchAt(128), p);
    const Eigen::MatrixXd high = downsample2x(generateLayeredTerrain(sketchAt(256), p));
    const double rms = std::sqrt((low - high).array().square().mean());
    EXPECT_LT(rms, 0.05 * p.peakHeight) << "RMS difference " << rms;
}

TEST(LayeredTerrain, LargeMapsErodeOnCappedGrid) {
    LayeredParams capped;
    capped.maxErosionSize = 32;  // force the downsample -> erode -> upsample path
    const Eigen::MatrixXd hm = generateLayeredTerrain(sketchAt(96), capped);
    EXPECT_TRUE(hm.allFinite());

    LayeredParams none = capped;
    none.erosionDensity = 0.0;
    EXPECT_FALSE(hm.isApprox(generateLayeredTerrain(sketchAt(96), none)));
}
