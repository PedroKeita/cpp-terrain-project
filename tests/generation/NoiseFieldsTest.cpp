#include "terrain-generator/generation/NoiseFields.h"
#include "terrain-generator/generation/PerlinNoise.h"

#include <gtest/gtest.h>

using namespace terrain;

TEST(NoiseFields, RidgedFbmStaysInUnitRange) {
    PerlinNoise n(5);
    for (int i = 0; i < 300; ++i) {
        const double v = ridgedFbm(n, i * 0.173, i * 0.091, 5);
        EXPECT_GE(v, 0.0);
        EXPECT_LE(v, 1.0);
    }
}

TEST(NoiseFields, FbmIsBounded) {
    PerlinNoise n(5);
    for (int i = 0; i < 300; ++i) {
        const double v = fbm(n, i * 0.173, i * 0.091, 4);
        EXPECT_GE(v, -1.5);
        EXPECT_LE(v, 1.5);
    }
}

TEST(NoiseFields, BilinearInterpolatesAndClamps) {
    Eigen::MatrixXd g(2, 2);
    g << 0, 10,
         20, 30;
    EXPECT_DOUBLE_EQ(sampleBilinear(g, 0.5, 0.0), 5.0);
    EXPECT_DOUBLE_EQ(sampleBilinear(g, 0.5, 0.5), 15.0);
    EXPECT_DOUBLE_EQ(sampleBilinear(g, -3.0, 9.0), 20.0);
}

TEST(NoiseFields, WarpOfConstantGridIsConstant) {
    PerlinNoise n(1);
    const Eigen::MatrixXd g = Eigen::MatrixXd::Constant(16, 16, 4.0);
    EXPECT_TRUE(domainWarp(g, n, 6.0, 0.05).isApprox(g));
}

TEST(NoiseFields, ZeroAmplitudeWarpIsIdentity) {
    PerlinNoise n(1);
    const Eigen::MatrixXd g = Eigen::MatrixXd::Random(10, 13);
    EXPECT_TRUE(domainWarp(g, n, 0.0, 0.05).isApprox(g));
}

TEST(NoiseFields, ResampleKeepsCornersAndIdentity) {
    Eigen::MatrixXd g(2, 2);
    g << 0, 10,
         20, 30;
    const Eigen::MatrixXd up = resampleBilinear(g, 5, 5);
    EXPECT_DOUBLE_EQ(up(0, 0), 0.0);
    EXPECT_DOUBLE_EQ(up(0, 4), 10.0);
    EXPECT_DOUBLE_EQ(up(4, 0), 20.0);
    EXPECT_DOUBLE_EQ(up(4, 4), 30.0);
    EXPECT_DOUBLE_EQ(up(2, 2), 15.0);
    EXPECT_TRUE(resampleBilinear(g, 2, 2).isApprox(g));
}
