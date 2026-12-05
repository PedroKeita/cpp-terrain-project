#include "terrain-generator/TerrainPipeline.h"

#include <gtest/gtest.h>
#include <stdexcept>

using namespace terrain;

namespace {

Eigen::MatrixXd sketchWithVerticalLine(int size, int column) {
    Eigen::MatrixXd d = Eigen::MatrixXd::Zero(size, size);
    for (int y = size / 4; y < 3 * size / 4; ++y) d(y, column) = 1.0;
    return d;
}

} // namespace

TEST(TerrainPipeline, RejectsTinyInput) {
    EXPECT_THROW(generateHeightmap(Eigen::MatrixXd::Zero(2, 2)), std::invalid_argument);
}

TEST(TerrainPipeline, OutputMatchesInputSize) {
    const Eigen::MatrixXd hm = generateHeightmap(sketchWithVerticalLine(48, 10));
    EXPECT_EQ(hm.rows(), 48);
    EXPECT_EQ(hm.cols(), 48);
    EXPECT_TRUE(hm.allFinite());
}

TEST(TerrainPipeline, InkBecomesHigherThanFarAwayLand) {
    const int size = 64;
    const Eigen::MatrixXd hm = generateHeightmap(sketchWithVerticalLine(size, 10));
    EXPECT_GT(hm(size / 2, 10), hm(size / 2, size - 3) + 30.0);
}

TEST(TerrainPipeline, SameSeedIsDeterministic) {
    const Eigen::MatrixXd sketch = sketchWithVerticalLine(40, 20);
    EXPECT_TRUE(generateHeightmap(sketch).isApprox(generateHeightmap(sketch)));
}

TEST(TerrainPipeline, DifferentSeedChangesResult) {
    const Eigen::MatrixXd sketch = sketchWithVerticalLine(40, 20);
    PipelineParams other;
    other.seed = 999;
    EXPECT_FALSE(generateHeightmap(sketch).isApprox(generateHeightmap(sketch, other)));
}

TEST(TerrainPipeline, BlankSketchIsFlat) {
    const Eigen::MatrixXd hm = generateHeightmap(Eigen::MatrixXd::Zero(16, 16));
    EXPECT_DOUBLE_EQ(hm.maxCoeff(), 0.0);
}

TEST(Sobel, DetectsHorizontalRamp) {
    Eigen::MatrixXd img(5, 5);
    for (int y = 0; y < 5; ++y)
        for (int x = 0; x < 5; ++x) img(y, x) = x;
    const Gradient g = sobel(img);
    EXPECT_DOUBLE_EQ(g.gx(2, 2), 8.0);
    EXPECT_DOUBLE_EQ(g.gy(2, 2), 0.0);
}

TEST(Erosion, FlatTerrainStaysFlat) {
    const Eigen::MatrixXd flat = Eigen::MatrixXd::Constant(10, 10, 5.0);
    EXPECT_TRUE(applySoftErosion(flat, 3).isApprox(flat));
    EXPECT_TRUE(adaptiveSmooth(flat, 3).isApprox(flat));
}

TEST(Erosion, LowersIsolatedSpikeAndConservesMass) {
    Eigen::MatrixXd hm = Eigen::MatrixXd::Zero(9, 9);
    hm(4, 4) = 100.0;
    const Eigen::MatrixXd eroded = applySoftErosion(hm, 1);
    EXPECT_LT(eroded(4, 4), 100.0);
    EXPECT_NEAR(eroded.sum(), hm.sum(), 1e-9);
}
